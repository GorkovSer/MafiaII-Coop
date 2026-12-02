#include "mission_enet.h"
#include <string.h>

void CoopMissionEnetInit(CoopMissionEnet *a,CoopMissionReadGate read,void *context) {
    if(!a) return;
    memset(a,0,sizeof(*a)); a->read=read; a->context=context;
}
static int gate(CoopMissionEnet *a,CoopMissionEnetGate *g) {
    memset(g,0,sizeof(*g));
    if(!a->read || a->read(a->context,g)!=1 || g->negotiated_format!=COOP_MISSION_FORMAT ||
        g->physical_world_verified!=1 || g->visual_only || !g->authorization_ticket ||
        !CoopMissionScopeValid(&g->scope) || !g->peer || !g->incoming ||
        (g->local_role!=COOP_MISSION_HOST && g->local_role!=COOP_MISSION_GUEST) ||
        g->incoming->receiver_role!=g->local_role) return 0;
    return g->peer->state==ENET_PEER_STATE_CONNECTED && g->peer->channelCount>COOP_MISSION_CHANNEL;
}
static int allowed(uint32_t sender,uint32_t type) {
    if(sender==COOP_MISSION_HOST) return type==COOP_MISSION_SNAPSHOT || type==COOP_MISSION_DELTA;
    return sender==COOP_MISSION_GUEST && (type==COOP_MISSION_ACK || type==COOP_MISSION_RESYNC);
}
static int send_owner(CoopMissionEnet *a,uint32_t ticket,const unsigned char *bytes,size_t length) {
    CoopMissionEnetGate g; CoopMissionPacket decoded;
    if(!gate(a,&g) || ticket!=g.authorization_ticket ||
        !CoopMissionDecode(bytes,length,&decoded) || !allowed(g.local_role,decoded.type)) {
        ++a->rejected; return 0;
    }
    if(!CoopMissionScopeEqual(&g.scope,CoopMissionPacketScope(&decoded))) {++a->stale; return 0;}
    ENetPacket *packet=enet_packet_create(bytes,length,ENET_PACKET_FLAG_RELIABLE);
    if(!packet) return 0;
    if(enet_peer_send(g.peer,COOP_MISSION_CHANNEL,packet)!=0) {enet_packet_destroy(packet); return 0;}
    ++a->sent; return 1;
}
int CoopMissionEnetSend(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    CoopMissionEnet *a=context;
    if(!a || a->active) return 0;
    a->active=1; int accepted=send_owner(a,ticket,bytes,length); a->active=0; return accepted;
}
static CoopMissionInboxResult receive_owner(CoopMissionEnet *a,const ENetEvent *event) {
    CoopMissionEnetGate g; CoopMissionPacket decoded;
    if(!event || event->type!=ENET_EVENT_TYPE_RECEIVE || !event->packet ||
        !gate(a,&g) || event->peer!=g.peer || event->channelID!=COOP_MISSION_CHANNEL ||
        (event->packet->flags&(ENET_PACKET_FLAG_RELIABLE|ENET_PACKET_FLAG_UNSEQUENCED))!=ENET_PACKET_FLAG_RELIABLE ||
        !CoopMissionDecode(event->packet->data,event->packet->dataLength,&decoded)) {
        ++a->rejected; return COOP_INBOX_INVALID;
    }
    uint32_t sender=g.local_role==COOP_MISSION_HOST ? COOP_MISSION_GUEST : COOP_MISSION_HOST;
    if(!allowed(sender,decoded.type)){++a->rejected; return COOP_INBOX_INVALID;}
    if(!CoopMissionScopeEqual(&g.scope,CoopMissionPacketScope(&decoded))) {++a->stale; return COOP_INBOX_STALE;}
    CoopMissionInboxResult result=CoopMissionInboxPush(g.incoming,sender,g.authorization_ticket,
        event->packet->data,event->packet->dataLength);
    if(result==COOP_INBOX_QUEUED) ++a->received;
    else if(result==COOP_INBOX_FULL) ++a->full;
    else ++a->rejected;
    return result;
}
CoopMissionInboxResult CoopMissionEnetReceive(CoopMissionEnet *a,const ENetEvent *event) {
    if(!a || a->active) return COOP_INBOX_INVALID;
    a->active=1; CoopMissionInboxResult result=receive_owner(a,event); a->active=0; return result;
}
