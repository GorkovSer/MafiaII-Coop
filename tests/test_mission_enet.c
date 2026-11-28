/* Actual loopback UDP with synthetic authorization and model objectives.
   No Mafia process, mission producer, live protocol or game acceptance. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../src/coop/mission_enet.h"
#include "../src/coop/mission_pump.h"
#include "../src/coop/mission_outbox.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
    ENetHost *host; ENetPeer *peer,*override_peer;
    uint32_t role,ticket,enabled,physical,visual,format,allow_full;
    size_t largest_received;
    CoopMissionScope scope;
    CoopMissionState state; CoopMissionPump pump; CoopMissionInbox inbox;
    CoopMissionOutbox outbox; CoopMissionSender sender; CoopMissionEnet adapter;
} Endpoint;
static int read_gate(void *context,CoopMissionEnetGate *g) {
    Endpoint *e=context;
    g->peer=e->override_peer ? e->override_peer : e->peer; g->incoming=&e->inbox;
    g->local_role=e->role; g->authorization_ticket=e->ticket; g->scope=e->scope;
    g->negotiated_format=e->format; g->physical_world_verified=e->physical; g->visual_only=e->visual;
    return e->enabled;
}
static void init(Endpoint *e,uint32_t role,const CoopMissionScope *scope) {
    memset(e,0,sizeof(*e)); e->role=role; e->ticket=17;
    e->enabled=e->physical=1; e->format=COOP_MISSION_FORMAT; e->scope=*scope;
    CoopMissionInit(&e->state,role); assert(CoopMissionBind(&e->state,scope));
    CoopMissionPumpInit(&e->pump); CoopMissionInboxInit(&e->inbox,role);
    CoopMissionOutboxInit(&e->outbox,role); CoopMissionSenderInit(&e->sender);
    CoopMissionEnetInit(&e->adapter,read_gate,e);
}
static void service(Endpoint *e) {
    ENetEvent event;
    for(unsigned int count=0;count<32 && enet_host_service(e->host,&event,0)>0;++count) {
        if(event.type==ENET_EVENT_TYPE_CONNECT) e->peer=event.peer;
        else if(event.type==ENET_EVENT_TYPE_RECEIVE) {
            if(event.packet->dataLength>e->largest_received) e->largest_received=event.packet->dataLength;
            CoopMissionInboxResult result=CoopMissionEnetReceive(&e->adapter,&event);
            enet_packet_destroy(event.packet);
            assert(result==COOP_INBOX_QUEUED || (e->allow_full && result==COOP_INBOX_FULL));
        } else assert(event.type!=ENET_EVENT_TYPE_DISCONNECT);
    }
}
static void step(Endpoint *e) {
    CoopMissionPumpReport report=CoopMissionPumpTick(&e->pump,&e->inbox,&e->state,e->ticket,
        &e->scope,CoopMissionOutboxSink,&e->outbox,COOP_MISSION_INBOX_CAPACITY);
    assert(report.status==COOP_PUMP_PROGRESS || report.status==COOP_PUMP_IDLE);
    CoopMissionSendStatus sent=CoopMissionSenderTick(&e->sender,&e->outbox,e->ticket,
        &e->scope,CoopMissionEnetSend,&e->adapter);
    assert(sent==COOP_SEND_IDLE || sent==COOP_SEND_QUEUED || sent==COOP_SEND_BLOCKED);
    enet_host_flush(e->host);
}
static void settle(Endpoint *h,Endpoint *g) {
    ULONGLONG deadline=GetTickCount64()+5000;
    do {
        service(h); service(g); step(h); step(g);
        if(CoopMissionReady(&g->state) && g->state.state.revision==h->state.state.revision &&
            h->state.acknowledged_revision==h->state.state.revision) return;
        Sleep(1);
    } while(GetTickCount64()<deadline);
    assert(!"Mission UDP exchange did not converge within 5 seconds");
}
int main(void) {
    assert(!enet_initialize());
    CoopMissionScope scope={0}; scope.session_id=1; scope.connection_id=2;
    scope.world_generation=3; scope.host_epoch=4; scope.checkpoint_key[0]=5;
    Endpoint h,g; init(&h,COOP_MISSION_HOST,&scope); init(&g,COOP_MISSION_GUEST,&scope);
    ENetAddress address={0}; assert(!enet_address_set_host_ip(&address,"127.0.0.1"));
    h.host=enet_host_create(&address,1,3,0,0); assert(h.host && h.host->address.port);
    g.host=enet_host_create(NULL,1,3,0,0); assert(g.host);
    h.host->maximumPacketSize=g.host->maximumPacketSize=COOP_MISSION_WIRE_MAX;
    address.port=h.host->address.port;
    g.peer=enet_host_connect(g.host,&address,3,0); assert(g.peer);
    ULONGLONG deadline=GetTickCount64()+3000;
    while((!h.peer || h.peer->state!=ENET_PEER_STATE_CONNECTED || g.peer->state!=ENET_PEER_STATE_CONNECTED) &&
        GetTickCount64()<deadline) {service(&h); service(&g); Sleep(1);}
    assert(h.peer && h.peer->state==ENET_PEER_STATE_CONNECTED && g.peer->state==ENET_PEER_STATE_CONNECTED);
    CoopMissionPacket p={0}; p.type=COOP_MISSION_SNAPSHOT;
    assert(CoopMissionExport(&h.state,&p.payload.snapshot));
    unsigned char bytes[COOP_MISSION_WIRE_MAX]; size_t length=CoopMissionEncode(&p,bytes,sizeof(bytes));
    CoopMissionEnet closed; CoopMissionEnetInit(&closed,NULL,NULL);
    assert(!CoopMissionEnetSend(&closed,17,bytes,length));
    h.physical=0; assert(!CoopMissionEnetSend(&h.adapter,17,bytes,length)); h.physical=1;
    h.visual=1; assert(!CoopMissionEnetSend(&h.adapter,17,bytes,length)); h.visual=0;
    h.format=1; assert(!CoopMissionEnetSend(&h.adapter,17,bytes,length)); h.format=COOP_MISSION_FORMAT;
    assert(!CoopMissionEnetSend(&h.adapter,18,bytes,length));
    assert(!CoopMissionEnetSend(&g.adapter,17,bytes,length)); /* Guest cannot publish host snapshot. */
    ENetPeer legacy={0}; legacy.state=ENET_PEER_STATE_CONNECTED; legacy.channelCount=2;
    h.override_peer=&legacy; assert(!CoopMissionEnetSend(&h.adapter,17,bytes,length)); h.override_peer=NULL;
    ENetEvent wrong={0}; wrong.type=ENET_EVENT_TYPE_RECEIVE; wrong.peer=g.peer; wrong.channelID=2;
    wrong.packet=enet_packet_create(bytes,length,0); assert(wrong.packet);
    assert(CoopMissionEnetReceive(&g.adapter,&wrong)==COOP_INBOX_INVALID);
    enet_packet_destroy(wrong.packet);
    wrong.packet=enet_packet_create(bytes,length,ENET_PACKET_FLAG_RELIABLE); assert(wrong.packet);
    wrong.channelID=1; assert(CoopMissionEnetReceive(&g.adapter,&wrong)==COOP_INBOX_INVALID);
    wrong.channelID=2; wrong.peer=h.peer;
    assert(CoopMissionEnetReceive(&g.adapter,&wrong)==COOP_INBOX_INVALID); enet_packet_destroy(wrong.packet);
    for(uint32_t id=1;id<=COOP_MISSION_OBJECTIVES;++id) {
        CoopMissionObjective objective={id,COOP_OBJECTIVE_ACTIVE,0,100};
        assert(CoopMissionPumpSet(&h.pump,&h.state,&scope,&objective)==COOP_MISSION_APPLIED);
    }
    settle(&h,&g);
    assert(g.state.state.count==COOP_MISSION_OBJECTIVES && g.largest_received==COOP_MISSION_WIRE_MAX);
    CoopMissionObjective objective={1,COOP_OBJECTIVE_ACTIVE,1,100};
    assert(CoopMissionPumpSet(&h.pump,&h.state,&scope,&objective)==COOP_MISSION_APPLIED);
    settle(&h,&g); assert(g.state.state.objectives[0].progress==1);
    h.physical=0; objective.progress=2;
    assert(CoopMissionPumpSet(&h.pump,&h.state,&scope,&objective)==COOP_MISSION_APPLIED);
    uint64_t sent=h.adapter.sent; step(&h);
    assert(h.sender.have_pending && h.adapter.sent==sent && g.state.state.revision==33);
    h.physical=1; settle(&h,&g); assert(g.state.state.objectives[0].progress==2);
    g.allow_full=1;
    for(uint32_t progress=3;progress<=11;++progress) {
        CoopMissionDelta delta; objective.progress=progress;
        assert(CoopMissionSet(&h.state,&objective,&delta)==COOP_MISSION_APPLIED);
        assert(CoopMissionExport(&h.state,&p.payload.snapshot));
        length=CoopMissionEncode(&p,bytes,sizeof(bytes));
        assert(CoopMissionEnetSend(&h.adapter,17,bytes,length));
    }
    enet_host_flush(h.host); deadline=GetTickCount64()+3000;
    while(!g.adapter.full && GetTickCount64()<deadline) {service(&h); service(&g); Sleep(1);}
    assert(g.adapter.full && atomic_load(&g.inbox.overflow));
    settle(&h,&g); assert(g.state.state.objectives[0].progress==11);
    printf("PASS actual UDP: max_payload=%zu objectives=%u revision=%llu inbound_full=%llu; synthetic scope only\n",
        g.largest_received,g.state.state.count,(unsigned long long)g.state.state.revision,(unsigned long long)g.adapter.full);
    enet_peer_disconnect_now(h.peer,0); enet_peer_disconnect_now(g.peer,0);
    enet_host_destroy(h.host); enet_host_destroy(g.host); enet_deinitialize(); return 0;
}
