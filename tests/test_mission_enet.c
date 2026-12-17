/* Actual loopback UDP with synthetic authorization and model objectives.
   No Mafia process, mission producer, live protocol or game acceptance. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../src/coop/mission_enet.h"
#include "../src/coop/mission_pump.h"
#include "../src/coop/mission_outbox.h"
#include "../src/coop/mission_fence.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
    ENetHost *host; ENetPeer *peer,*override_peer;
    uint32_t role,ticket,enabled,physical,visual,format,allow_full,allow_stale,stale_received,retiring;
    size_t largest_received;
    uint64_t watch_resync_nonce;
    uint32_t watched_resyncs;
    CoopMissionScope scope;
    CoopMissionState state; CoopMissionPump pump; CoopMissionInbox inbox;
    CoopMissionOutbox outbox; CoopMissionSender sender; CoopMissionEnet adapter;
    CoopMissionRetirementFence fence; CoopMissionAuthorizationTickets tickets;
} Endpoint;
static uint32_t exchange_timeout_ms=5000;
static int port_number(const char *text,uint16_t *out) {
    uint32_t value=0;
    if(!text || !*text) return 0;
    for(;*text;++text) {
        if(*text<'0' || *text>'9' || value>(65535u-(unsigned int)(*text-'0'))/10u) return 0;
        value=value*10u+(unsigned int)(*text-'0');
    }
    if(!value) return 0;
    *out=(uint16_t)value;return 1;
}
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
    CoopMissionFenceInit(&e->fence); CoopMissionTicketsInit(&e->tickets);
    CoopMissionEnetInit(&e->adapter,read_gate,e);
}
static void service(Endpoint *e) {
    ENetEvent event;
    for(unsigned int count=0;count<32 && enet_host_service(e->host,&event,0)>0;++count) {
        if(event.type==ENET_EVENT_TYPE_CONNECT) e->peer=event.peer;
        else if(event.type==ENET_EVENT_TYPE_RECEIVE) {
            if(event.packet->dataLength>e->largest_received) e->largest_received=event.packet->dataLength;
            CoopMissionInboxResult result=CoopMissionEnetReceive(&e->adapter,&event);
            if(result==COOP_INBOX_QUEUED && e->role==COOP_MISSION_HOST) {
                CoopMissionPacket decoded;
                assert(CoopMissionDecode(event.packet->data,event.packet->dataLength,&decoded));
                if(decoded.type==COOP_MISSION_RESYNC &&
                    decoded.payload.control.baseline_id==e->watch_resync_nonce) ++e->watched_resyncs;
            }
            enet_packet_destroy(event.packet);
            if(result==COOP_INBOX_STALE) ++e->stale_received;
            assert(result==COOP_INBOX_QUEUED || (e->allow_full && result==COOP_INBOX_FULL) ||
                (e->allow_stale && result==COOP_INBOX_STALE) ||
                (e->retiring && result==COOP_INBOX_INVALID));
        } else if(event.type==ENET_EVENT_TYPE_DISCONNECT) assert(e->retiring);
    }
}
static void step(Endpoint *e) {
    CoopMissionPumpReport report=CoopMissionPumpTickFenced(&e->fence,&e->pump,&e->inbox,
        &e->state,e->ticket,&e->scope,CoopMissionOutboxSink,&e->outbox,
        COOP_MISSION_INBOX_CAPACITY).work;
    assert(report.status==COOP_PUMP_PROGRESS || report.status==COOP_PUMP_IDLE);
    CoopMissionSendStatus sent=CoopMissionSenderTick(&e->sender,&e->outbox,e->ticket,
        &e->scope,CoopMissionEnetSend,&e->adapter);
    assert(sent==COOP_SEND_IDLE || sent==COOP_SEND_QUEUED || sent==COOP_SEND_BLOCKED);
    enet_host_flush(e->host);
}
static void settle(Endpoint *h,Endpoint *g) {
    ULONGLONG deadline=GetTickCount64()+exchange_timeout_ms;
    do {
        service(h); service(g); step(h); step(g);
        if(CoopMissionReady(&g->state) && g->state.state.revision==h->state.state.revision &&
            h->state.acknowledged_revision==h->state.state.revision) return;
        Sleep(1);
    } while(GetTickCount64()<deadline);
    assert(!"Mission UDP exchange did not converge within the configured test bound");
}
static void retired_batch(Endpoint *h,Endpoint *g,const ENetAddress *address) {
    CoopMissionScope old=h->scope,next=old; ++next.connection_id;
    uint64_t baseline=g->state.accepted_baseline;
    CoopMissionObjective batch[2]={{4,COOP_OBJECTIVE_ACTIVE,1,100},{5,COOP_OBJECTIVE_ACTIVE,1,100}};
    h->enabled=0;
    assert(CoopMissionPumpSetBatch(&h->pump,&h->state,&old,batch,2)==COOP_MISSION_APPLIED);
    step(h);
    assert(h->sender.have_pending && h->state.state.revision==47 && g->state.state.revision==45);
    CoopMissionPacket packet={0}; packet.type=COOP_MISSION_SNAPSHOT;
    assert(CoopMissionExport(&h->state,&packet.payload.snapshot));
    unsigned char bytes[COOP_MISSION_WIRE_MAX];
    size_t length=CoopMissionEncode(&packet,bytes,sizeof(bytes)); assert(length);
    g->enabled=0;
    assert(CoopMissionFencePublish(&h->fence,h->ticket));
    assert(CoopMissionFencePublish(&g->fence,g->ticket));
    CoopMissionFencedPumpReport hf=CoopMissionPumpTickFenced(&h->fence,&h->pump,
        &h->inbox,&h->state,0,&old,NULL,NULL,1);
    CoopMissionFencedPumpReport gf=CoopMissionPumpTickFenced(&g->fence,&g->pump,
        &g->inbox,&g->state,0,&old,NULL,NULL,1);
    assert(hf.retired_ticket==h->ticket && gf.retired_ticket==g->ticket &&
        hf.work.status==COOP_PUMP_WAIT_TRANSPORT && gf.work.status==COOP_PUMP_WAIT_TRANSPORT);
    assert(!h->pump.pending.present && !CoopMissionReady(&g->state));
    assert(h->state.state.revision==47 && h->state.state.objectives[3].progress==1);
    h->retiring=g->retiring=1;
    enet_peer_disconnect_now(h->peer,0); enet_peer_disconnect_now(g->peer,0);
    ULONGLONG deadline=GetTickCount64()+250;
    while(GetTickCount64()<deadline) {service(h); service(g); Sleep(1);}
    h->retiring=g->retiring=0; h->peer=g->peer=NULL;
    assert(CoopMissionHostRebind(&h->state,&next));
    assert(CoopMissionBind(&g->state,&next) && !CoopMissionReady(&g->state));
    assert(g->state.expected_baseline>baseline && !h->state.acknowledged_revision);
    h->scope=g->scope=next;
    uint32_t old_ticket=h->ticket;
    h->ticket=CoopMissionTicketsNext(&h->tickets,&h->fence);
    g->ticket=CoopMissionTicketsNext(&g->tickets,&g->fence);
    assert(h->ticket>old_ticket && g->ticket==h->ticket);
    uint64_t sent=h->adapter.sent;
    /* Fresh-ticket closure drops the sender-held item before queue polling;
       an empty queue reports IDLE, distinct from queued stale envelopes. */
    assert(CoopMissionSenderTick(&h->sender,&h->outbox,h->ticket,&next,
        CoopMissionEnetSend,&h->adapter)==COOP_SEND_IDLE);
    assert(!h->sender.have_pending && h->adapter.sent==sent);
    CoopMissionState unchanged=h->state; CoopMissionPump saved=h->pump;
    assert(CoopMissionPumpSetBatch(&h->pump,&h->state,&old,batch,2)==COOP_MISSION_INVALID);
    assert(!memcmp(&unchanged,&h->state,sizeof(unchanged)) && !memcmp(&saved,&h->pump,sizeof(saved)));
    g->peer=enet_host_connect(g->host,address,3,0); assert(g->peer);
    deadline=GetTickCount64()+exchange_timeout_ms;
    while((!h->peer || h->peer->state!=ENET_PEER_STATE_CONNECTED ||
           g->peer->state!=ENET_PEER_STATE_CONNECTED) && GetTickCount64()<deadline) {
        service(h); service(g); Sleep(1);
    }
    assert(h->peer && h->peer->state==ENET_PEER_STATE_CONNECTED && g->peer->state==ENET_PEER_STATE_CONNECTED);
    h->enabled=g->enabled=1;
    uint32_t stale=g->stale_received;
    ENetPacket *late=enet_packet_create(bytes,length,ENET_PACKET_FLAG_RELIABLE); assert(late);
    assert(!enet_peer_send(h->peer,COOP_MISSION_CHANNEL,late)); enet_host_flush(h->host);
    deadline=GetTickCount64()+exchange_timeout_ms;
    while(g->stale_received==stale && GetTickCount64()<deadline) {service(h);service(g);Sleep(1);}
    assert(g->stale_received>stale && !CoopMissionReady(&g->state) && !h->state.acknowledged_revision);
    settle(h,g);
    assert(g->state.state.revision==47 && h->state.acknowledged_revision==47 &&
        g->state.state.objectives[3].progress==1 && g->state.state.objectives[4].progress==1 &&
        g->state.accepted_baseline>baseline);
    /* Same-scope old logical request in a fresh reliable ENet envelope. It is
       accepted by transport, but must not generate an obsolete new response. */
    assert(g->state.accepted_baseline>1 && h->pump.request_floor==g->state.accepted_baseline);
    h->watch_resync_nonce=g->state.accepted_baseline-1; h->watched_resyncs=0;
    packet.type=COOP_MISSION_RESYNC; packet.payload.control.scope=next;
    packet.payload.control.revision=0; packet.payload.control.baseline_id=h->watch_resync_nonce;
    length=CoopMissionEncode(&packet,bytes,sizeof(bytes)); assert(length);
    sent=h->adapter.sent;
    assert(CoopMissionEnetSend(&g->adapter,g->ticket,bytes,length)); enet_host_flush(g->host);
    deadline=GetTickCount64()+exchange_timeout_ms;
    while(!h->watched_resyncs && GetTickCount64()<deadline) {service(h);service(g);Sleep(1);}
    assert(h->watched_resyncs);step(h);
    assert(h->adapter.sent==sent && !h->pump.pending.present &&
        CoopMissionReady(&g->state) && g->state.state.revision==47);
    /* Deliver a full inbox-sized burst before running the host owner. Only
       the final nonce is useful to the guest; no obsolete replies may remain
       queued in the pump or outbox after the single host send. */
    assert(atomic_load(&h->inbox.head)==atomic_load(&h->inbox.tail));
    for(uint32_t i=0;i<COOP_MISSION_INBOX_CAPACITY;++i) {
        assert(CoopMissionRequireSnapshot(&g->state));
        CoopMissionResponse request;assert(CoopMissionRequestSnapshot(&g->state,&request));
        length=CoopMissionEncode(&request.packet,bytes,sizeof(bytes));assert(length);
        assert(CoopMissionEnetSend(&g->adapter,g->ticket,bytes,length));
    }
    h->watch_resync_nonce=g->state.expected_baseline;h->watched_resyncs=0;
    enet_host_flush(g->host);deadline=GetTickCount64()+exchange_timeout_ms;
    while(!h->watched_resyncs && GetTickCount64()<deadline) {service(h);service(g);Sleep(1);}
    assert(h->watched_resyncs && !CoopMissionReady(&g->state));
    sent=h->adapter.sent;step(h);
    assert(h->adapter.sent==sent+1 && !h->pump.pending.present && !h->sender.have_pending &&
        atomic_load(&h->outbox.queue.head)==atomic_load(&h->outbox.queue.tail));
    settle(h,g);
    assert(g->state.accepted_baseline==h->watch_resync_nonce && g->state.state.revision==47);
}
#include "joe_loopback.h"
#include "joe_pair.h"
int main(int argc,char **argv) {
    if(argc==2 && !strcmp(argv[1],"--joe-host")) return joe_pair(0,0);
    if(argc==3 && (!strcmp(argv[1],"--joe-guest") || !strcmp(argv[1],"--joe-local-frames"))) {
        uint16_t port;
        return port_number(argv[2],&port) && port>=1024 ? joe_pair(port,!strcmp(argv[1],"--joe-local-frames")) : 2;
    }
    int joe=argc==2 && (!strcmp(argv[1],"--joe") || !strcmp(argv[1],"--joe-frames"));
    /* Optional local relay path: bind host to argv1 and connect guest to argv2.
       These are synthetic fixture endpoints, never the installed game's port. */
    uint16_t bind_port=0,relay_port=0;
    if(!joe && argc!=1 && (argc!=3 || !port_number(argv[1],&bind_port) ||
        !port_number(argv[2],&relay_port) || bind_port==relay_port)) return 2;
    if(relay_port) exchange_timeout_ms=15000;
    assert(!enet_initialize());
    CoopMissionScope scope={0}; scope.session_id=1; scope.connection_id=2;
    scope.world_generation=3; scope.host_epoch=4; scope.checkpoint_key[0]=5;
    Endpoint h,g; init(&h,COOP_MISSION_HOST,&scope); init(&g,COOP_MISSION_GUEST,&scope);
    ENetAddress address={0}; assert(!enet_address_set_host_ip(&address,"127.0.0.1"));
    address.port=bind_port;
    h.host=enet_host_create(&address,1,3,0,0); assert(h.host && h.host->address.port);
    g.host=enet_host_create(NULL,1,3,0,0); assert(g.host);
    h.host->maximumPacketSize=g.host->maximumPacketSize=COOP_MISSION_WIRE_MAX;
    address.port=relay_port ? relay_port : h.host->address.port;
    g.peer=enet_host_connect(g.host,&address,3,0); assert(g.peer);
    ULONGLONG deadline=GetTickCount64()+(relay_port ? exchange_timeout_ms : 3000);
    while((!h.peer || h.peer->state!=ENET_PEER_STATE_CONNECTED || g.peer->state!=ENET_PEER_STATE_CONNECTED) &&
        GetTickCount64()<deadline) {service(&h); service(&g); Sleep(1);}
    assert(h.peer && h.peer->state==ENET_PEER_STATE_CONNECTED && g.peer->state==ENET_PEER_STATE_CONNECTED);
    if(joe) {
        joe_loopback(&h,&g,&address,!strcmp(argv[1],"--joe-frames"));
        enet_peer_disconnect_now(h.peer,0); enet_peer_disconnect_now(g.peer,0);
        enet_host_destroy(h.host); enet_host_destroy(g.host); enet_deinitialize(); return 0;
    }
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
    enet_host_flush(h.host); deadline=GetTickCount64()+(relay_port ? exchange_timeout_ms : 3000);
    while(!g.adapter.full && GetTickCount64()<deadline) {service(&h); service(&g); Sleep(1);}
    assert(g.adapter.full && atomic_load(&g.inbox.overflow));
    settle(&h,&g); assert(g.state.state.objectives[0].progress==11);
    /* Real reconnect retains host journal but replaces the approved scope and
       ticket. A guest must cross a fresh correlated-baseline barrier again. */
    uint64_t previous_baseline=g.state.accepted_baseline;
    assert(CoopMissionExport(&h.state,&p.payload.snapshot));
    length=CoopMissionEncode(&p,bytes,sizeof(bytes));assert(length);
    assert(CoopMissionOutboxSink(&h.outbox,h.ticket,bytes,length)==1);
    h.enabled=g.enabled=0;
    assert(CoopMissionPumpRetire(&h.pump,&h.state,h.ticket));
    assert(CoopMissionPumpRetire(&g.pump,&g.state,g.ticket));
    assert(!CoopMissionReady(&g.state));
    h.retiring=g.retiring=1;
    enet_peer_disconnect_now(h.peer,0);enet_peer_disconnect_now(g.peer,0);
    /* Drain retired ENet control traffic before reusing this fixture's peer
       slots. No pump is run while approval is withdrawn. This short fixture
       interval is not a proposed production reconnect policy. */
    deadline=GetTickCount64()+250;
    while(GetTickCount64()<deadline) {service(&h);service(&g);Sleep(1);}
    h.retiring=g.retiring=0;
    h.peer=g.peer=NULL;
    CoopMissionScope fresh=scope;++fresh.connection_id;
    assert(CoopMissionHostRebind(&h.state,&fresh));
    assert(h.state.state.count==COOP_MISSION_OBJECTIVES && h.state.state.revision==43 &&
        h.state.state.objectives[0].progress==11 && !h.state.acknowledged_revision);
    assert(CoopMissionBind(&g.state,&fresh) && !CoopMissionReady(&g.state));
    assert(g.state.expected_baseline>previous_baseline);
    h.scope=g.scope=fresh;++h.ticket;++g.ticket;
    assert(CoopMissionSenderTick(&h.sender,&h.outbox,h.ticket,&fresh,
        CoopMissionEnetSend,&h.adapter)==COOP_SEND_STALE);
    g.peer=enet_host_connect(g.host,&address,3,0);assert(g.peer);
    deadline=GetTickCount64()+(relay_port ? exchange_timeout_ms : 3000);
    while((!h.peer || h.peer->state!=ENET_PEER_STATE_CONNECTED || g.peer->state!=ENET_PEER_STATE_CONNECTED) &&
        GetTickCount64()<deadline) {service(&h);service(&g);Sleep(1);}
    assert(h.peer && h.peer->state==ENET_PEER_STATE_CONNECTED && g.peer->state==ENET_PEER_STATE_CONNECTED);
    h.enabled=g.enabled=1;h.allow_stale=g.allow_stale=1;
    /* Bypass only the fixture's sender to deliver authenticated old-scope
       packets to the real receiver gate. Production send would refuse them. */
    ENetPacket *late=enet_packet_create(bytes,length,ENET_PACKET_FLAG_RELIABLE);assert(late);
    assert(!enet_peer_send(h.peer,COOP_MISSION_CHANNEL,late));
    CoopMissionPacket old_ack={0};old_ack.type=COOP_MISSION_ACK;
    old_ack.payload.control.scope=scope;old_ack.payload.control.revision=43;
    length=CoopMissionEncode(&old_ack,bytes,sizeof(bytes));assert(length);
    late=enet_packet_create(bytes,length,ENET_PACKET_FLAG_RELIABLE);assert(late);
    assert(!enet_peer_send(g.peer,COOP_MISSION_CHANNEL,late));
    enet_host_flush(h.host);enet_host_flush(g.host);
    deadline=GetTickCount64()+exchange_timeout_ms;
    while((!h.stale_received || !g.stale_received) && GetTickCount64()<deadline) {
        service(&h);service(&g);Sleep(1);
    }
    assert(h.stale_received && g.stale_received && !CoopMissionReady(&g.state) &&
        !h.state.acknowledged_revision);
    settle(&h,&g);
    assert(g.state.state.count==COOP_MISSION_OBJECTIVES && g.state.state.revision==43 &&
        g.state.state.objectives[0].progress==11 && g.state.accepted_baseline>previous_baseline);
    /* New host frame: a conflicting second objective must not publish the
       valid first update. A successful retry sends one complete snapshot. */
    CoopMissionState unchanged=h.state; CoopMissionPump unchanged_pump=h.pump;
    CoopMissionObjective batch[2]={{2,COOP_OBJECTIVE_ACTIVE,1,100},{3,COOP_OBJECTIVE_ACTIVE,1,99}};
    assert(CoopMissionPumpSetBatch(&h.pump,&h.state,&fresh,batch,2)==COOP_MISSION_CONFLICT);
    assert(!memcmp(&unchanged,&h.state,sizeof(unchanged)) &&
        !memcmp(&unchanged_pump,&h.pump,sizeof(unchanged_pump)));
    assert(g.state.state.revision==43 && g.state.state.objectives[1].progress==0);
    batch[1].goal=100;
    h.enabled=0; /* Local host ledger remains valid while transport is closed. */
    assert(CoopMissionPumpSetBatch(&h.pump,&h.state,&fresh,batch,2)==COOP_MISSION_APPLIED);
    assert(h.pump.pending.packet.type==COOP_MISSION_SNAPSHOT && h.state.state.revision==45);
    uint64_t batch_sent=h.adapter.sent;
    step(&h);
    assert(h.adapter.sent==batch_sent && h.sender.have_pending &&
        g.state.state.revision==43 && g.state.state.objectives[1].progress==0);
    h.enabled=1;
    settle(&h,&g);
    assert(g.state.state.revision==45 && h.state.acknowledged_revision==45 &&
        g.state.state.objectives[1].progress==1 && g.state.state.objectives[2].progress==1);
    retired_batch(&h,&g,&address);
    /* Resolve two existing goals after real reconnect. A full journal cannot
       accept a successor, so a rejected advance must leave goal 1 active. */
    CoopMissionScope current=h.state.state.scope;
    CoopMissionObjective extra={33,COOP_OBJECTIVE_ACTIVE,0,1};
    assert(CoopMissionPumpResolve(&h.pump,&h.state,&current,47,1,COOP_OBJECTIVE_DONE,&extra)==COOP_MISSION_FULL);
    assert(h.state.state.revision==47 && h.state.state.objectives[0].status==COOP_OBJECTIVE_ACTIVE);
    assert(CoopMissionPumpResolve(&h.pump,&h.state,&current,47,1,COOP_OBJECTIVE_DONE,NULL)==COOP_MISSION_APPLIED);
    assert(CoopMissionPumpResolve(&h.pump,&h.state,&current,47,2,COOP_OBJECTIVE_FAILED,NULL)==COOP_MISSION_STALE);
    assert(CoopMissionPumpResolve(&h.pump,&h.state,&current,48,2,COOP_OBJECTIVE_FAILED,NULL)==COOP_MISSION_APPLIED);
    settle(&h,&g);
    assert(g.state.state.revision==49 && h.state.acknowledged_revision==49);
    assert(g.state.state.objectives[0].status==COOP_OBJECTIVE_DONE && g.state.state.objectives[0].progress==100);
    assert(g.state.state.objectives[1].status==COOP_OBJECTIVE_FAILED && g.state.state.objectives[1].progress==1);
    printf("PASS actual UDP: max_payload=%zu objectives=%u revision=%llu inbound_full=%llu relay_path=%u exchange_bound_ms=%u reconnected=1 stale_scope_refused=%u journal_preserved=1 atomic_batch=1 batch_rollback=1 offline_batch=1 retired_batch=1 fresh_baseline=1 superseded_resync=1 coalesced_burst=1 resolved_after_rejoin=1; synthetic scope only\n",
        g.largest_received,g.state.state.count,(unsigned long long)g.state.state.revision,
        (unsigned long long)g.adapter.full,relay_port!=0,exchange_timeout_ms,h.stale_received+g.stale_received);
    enet_peer_disconnect_now(h.peer,0); enet_peer_disconnect_now(g.peer,0);
    enet_host_destroy(h.host); enet_host_destroy(g.host); enet_deinitialize(); return 0;
}
