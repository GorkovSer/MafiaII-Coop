#include "mission_outbox.h"
#include <string.h>

void CoopMissionOutboxInit(CoopMissionOutbox *out,uint32_t role) {
    if(!out) return;
    out->local_role=(role==COOP_MISSION_HOST || role==COOP_MISSION_GUEST) ? role : 0;
    uint32_t peer=role==COOP_MISSION_HOST ? COOP_MISSION_GUEST :
        role==COOP_MISSION_GUEST ? COOP_MISSION_HOST : 0;
    CoopMissionInboxInit(&out->queue,peer);
}
void CoopMissionSenderInit(CoopMissionSender *sender) {
    if(sender) memset(sender,0,sizeof(*sender));
}
int CoopMissionOutboxSink(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    CoopMissionOutbox *out=context;
    if(!out || !out->local_role) return 0;
    return CoopMissionInboxPush(&out->queue,out->local_role,ticket,bytes,length)==COOP_INBOX_QUEUED;
}
static void drop_pending(CoopMissionSender *s) {
    s->have_pending=0; memset(&s->pending,0,sizeof(s->pending));
}
static void close_gate(CoopMissionSender *s) {
    drop_pending(s); s->authorization_ticket=0; s->have_scope=0;
    memset(&s->scope,0,sizeof(s->scope));
}
static CoopMissionSendStatus send_owner(CoopMissionSender *s,CoopMissionOutbox *out,
    uint32_t ticket,const CoopMissionScope *scope,CoopMissionReliableSend send,void *context) {
    if(!CoopMissionScopeValid(scope)){close_gate(s); return COOP_SEND_WAIT_SCOPE;}
    if(!ticket){close_gate(s); return COOP_SEND_WAIT_TRANSPORT;}
    if(ticket<s->ticket_floor || (ticket==s->ticket_floor &&
        (!s->have_scope || !CoopMissionScopeEqual(&s->scope,scope)))) {
        close_gate(s); return COOP_SEND_WAIT_TRANSPORT;
    }
    if(ticket>s->ticket_floor) {
        close_gate(s); s->authorization_ticket=ticket; s->scope=*scope; s->have_scope=1;
        s->ticket_floor=ticket;
    }
    if(CoopMissionInboxTakeOverflow(&out->queue)) {
        drop_pending(s); return COOP_SEND_OVERFLOW;
    }
    uint32_t stale=0;
    for(unsigned int skipped=0;!s->have_pending && skipped<COOP_MISSION_INBOX_CAPACITY;++skipped) {
        CoopMissionEnvelope item;
        CoopMissionInboxResult result=CoopMissionInboxPop(&out->queue,ticket,scope,&item);
        if(result==COOP_INBOX_EMPTY) return stale ? COOP_SEND_STALE : COOP_SEND_IDLE;
        if(result==COOP_INBOX_STALE){++stale; continue;}
        if(result==COOP_INBOX_OVERFLOW){drop_pending(s); return COOP_SEND_OVERFLOW;}
        if(result!=COOP_INBOX_PACKET) return COOP_SEND_INVALID;
        s->pending=item; s->have_pending=1;
    }
    if(!s->have_pending) return COOP_SEND_STALE;
    if(s->pending.authorization_ticket!=ticket ||
        !CoopMissionScopeEqual(scope,CoopMissionPacketScope(&s->pending.packet))) {
        drop_pending(s); return COOP_SEND_STALE;
    }
    /* Overflow can be raised while the network thread examines a pending
       item. Prioritize recovery over sending a packet from that lost prefix. */
    if(CoopMissionInboxTakeOverflow(&out->queue)){drop_pending(s); return COOP_SEND_OVERFLOW;}
    unsigned char bytes[COOP_MISSION_WIRE_MAX];
    size_t length=CoopMissionEncode(&s->pending.packet,bytes,sizeof(bytes));
    if(!length){drop_pending(s); return COOP_SEND_INVALID;}
    if(!send || send(context,ticket,bytes,length)!=1) return COOP_SEND_BLOCKED;
    drop_pending(s); return COOP_SEND_QUEUED;
}
CoopMissionSendStatus CoopMissionSenderTick(CoopMissionSender *s,CoopMissionOutbox *out,
    uint32_t ticket,const CoopMissionScope *scope,CoopMissionReliableSend send,void *context) {
    if(!s || !out || !out->local_role) return COOP_SEND_INVALID;
    if(s->active) return COOP_SEND_REENTRANT;
    if(s->owner && s->owner!=out) return COOP_SEND_INVALID;
    s->owner=out;
    s->active=1;
    CoopMissionSendStatus result=send_owner(s,out,ticket,scope,send,context);
    s->active=0; return result;
}
