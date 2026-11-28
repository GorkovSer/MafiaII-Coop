/* Complete pure-code route through both queues/codecs. No game or sockets. */
#include "../src/coop/mission_pump.h"
#include "../src/coop/mission_outbox.h"
#include <assert.h>
#include <stdio.h>
typedef struct {
    CoopMissionState state; CoopMissionPump pump; CoopMissionInbox inbox;
    CoopMissionOutbox outbox; CoopMissionSender sender;
} Endpoint;
typedef struct {
    Endpoint *from,*to;
    uint32_t allow,sender_role,ticket,calls,reenter;
    CoopMissionScope scope;
} Route;
static void init(Endpoint *e,uint32_t role,const CoopMissionScope *scope) {
    CoopMissionInit(&e->state,role); assert(CoopMissionBind(&e->state,scope));
    CoopMissionPumpInit(&e->pump); CoopMissionInboxInit(&e->inbox,role);
    CoopMissionOutboxInit(&e->outbox,role); CoopMissionSenderInit(&e->sender);
}
static int send_packet(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    Route *r=context; ++r->calls; assert(ticket==r->ticket);
    if(r->reenter) assert(CoopMissionSenderTick(&r->from->sender,&r->from->outbox,
        ticket,&r->scope,send_packet,r)==COOP_SEND_REENTRANT);
    if(!r->allow) return 0;
    return CoopMissionInboxPush(&r->to->inbox,r->sender_role,ticket,bytes,length)==COOP_INBOX_QUEUED;
}
static void pump(Endpoint *e,uint32_t ticket,const CoopMissionScope *scope) {
    CoopMissionPumpReport report=CoopMissionPumpTick(&e->pump,&e->inbox,&e->state,
        ticket,scope,CoopMissionOutboxSink,&e->outbox,COOP_MISSION_INBOX_CAPACITY);
    assert(report.status==COOP_PUMP_IDLE || report.status==COOP_PUMP_PROGRESS);
}
static void send_one(Route *r) {
    assert(CoopMissionSenderTick(&r->from->sender,&r->from->outbox,r->ticket,
        &r->scope,send_packet,r)==COOP_SEND_QUEUED);
}
static void settle(Route *a,Route *b) {
    /* Version2 baseline correlation may reject an unsolicited startup snapshot
       and wait for the echoed request. Drain the bounded handshake to idle. */
    for(unsigned int step=0;step<12;++step) {
        pump(a->from,a->ticket,&a->scope); pump(b->from,b->ticket,&b->scope);
        CoopMissionSendStatus x=CoopMissionSenderTick(&a->from->sender,&a->from->outbox,
            a->ticket,&a->scope,send_packet,a);
        CoopMissionSendStatus y=CoopMissionSenderTick(&b->from->sender,&b->from->outbox,
            b->ticket,&b->scope,send_packet,b);
        assert((x==COOP_SEND_QUEUED || x==COOP_SEND_IDLE) && (y==COOP_SEND_QUEUED || y==COOP_SEND_IDLE));
    }
}
int main(void) {
    CoopMissionScope scope={0}; scope.session_id=1; scope.connection_id=2;
    scope.world_generation=3; scope.host_epoch=4; scope.checkpoint_key[0]=5;
    Endpoint h,g; init(&h,COOP_MISSION_HOST,&scope); init(&g,COOP_MISSION_GUEST,&scope);
    Route hg={&h,&g,1,COOP_MISSION_HOST,17,0,0,scope};
    Route gh={&g,&h,1,COOP_MISSION_GUEST,17,0,0,scope};
    CoopMissionObjective objective={1,COOP_OBJECTIVE_ACTIVE,0,10};
    assert(CoopMissionPumpSet(&h.pump,&h.state,&scope,&objective)==COOP_MISSION_APPLIED);
    pump(&h,17,&scope); pump(&g,17,&scope);
    send_one(&hg); send_one(&gh);
    assert(!h.state.acknowledged_revision); /* Queue acceptance cannot invent ACK. */
    settle(&hg,&gh);
    assert(CoopMissionReady(&g.state));
    assert(h.state.acknowledged_revision==1);
    objective.progress=1;
    assert(CoopMissionPumpSet(&h.pump,&h.state,&scope,&objective)==COOP_MISSION_APPLIED);
    pump(&h,17,&scope);
    objective.progress=2;
    assert(CoopMissionPumpSet(&h.pump,&h.state,&scope,&objective)==COOP_MISSION_APPLIED);
    pump(&h,17,&scope);
    hg.allow=0; hg.reenter=1;
    assert(CoopMissionSenderTick(&h.sender,&h.outbox,17,&scope,send_packet,&hg)==COOP_SEND_BLOCKED);
    uint32_t tail=atomic_load(&h.outbox.queue.tail);
    assert(h.sender.have_pending);
    assert(CoopMissionSenderTick(&h.sender,&h.outbox,17,&scope,send_packet,&hg)==COOP_SEND_BLOCKED);
    assert(atomic_load(&h.outbox.queue.tail)==tail); /* No next dequeue while blocked. */
    hg.allow=1; send_one(&hg); send_one(&hg); pump(&g,17,&scope);
    assert(g.state.state.revision==3 && g.state.state.objectives[0].progress==2);
    send_one(&gh); send_one(&gh); pump(&h,17,&scope);
    assert(h.state.acknowledged_revision==3);
    objective.progress=3;
    assert(CoopMissionPumpSet(&h.pump,&h.state,&scope,&objective)==COOP_MISSION_APPLIED);
    pump(&h,17,&scope); hg.allow=0;
    assert(CoopMissionSenderTick(&h.sender,&h.outbox,17,&scope,send_packet,&hg)==COOP_SEND_BLOCKED);
    CoopMissionScope replacement=scope; ++replacement.connection_id;
    assert(CoopMissionHostRebind(&h.state,&replacement) && CoopMissionBind(&g.state,&replacement));
    hg.ticket=gh.ticket=18; hg.scope=gh.scope=replacement; hg.allow=1;
    pump(&h,18,&replacement); send_one(&hg); pump(&g,18,&replacement);
    assert(!CoopMissionReady(&g.state)); /* Proactive snapshot0 is not the new reply. */
    assert(!h.state.acknowledged_revision); /* Rebind reset delivery only. */
    settle(&hg,&gh);
    assert(g.state.state.revision==4 && g.state.state.objectives[0].progress==3);
    assert(h.state.acknowledged_revision==4);
    /* Deliberate game->network overflow: the host must retry a full snapshot,
       not a latest delta whose earlier prefix has just been discarded. */
    CoopMissionOutbox full; CoopMissionSender sender;
    CoopMissionOutboxInit(&full,COOP_MISSION_HOST); CoopMissionSenderInit(&sender);
    CoopMissionPacket packet={0}; packet.type=COOP_MISSION_SNAPSHOT;
    assert(CoopMissionExport(&h.state,&packet.payload.snapshot));
    unsigned char bytes[COOP_MISSION_WIRE_MAX]; size_t size=CoopMissionEncode(&packet,bytes,sizeof(bytes));
    for(unsigned int i=0;i<COOP_MISSION_INBOX_CAPACITY;++i)
        assert(CoopMissionOutboxSink(&full,18,bytes,size));
    objective.progress=4;
    assert(CoopMissionPumpSet(&h.pump,&h.state,&replacement,&objective)==COOP_MISSION_APPLIED);
    CoopMissionPumpReport report=CoopMissionPumpTick(&h.pump,&h.inbox,&h.state,18,&replacement,
        CoopMissionOutboxSink,&full,2);
    assert(report.status==COOP_PUMP_BACKPRESSURE && h.pump.pending.packet.type==COOP_MISSION_SNAPSHOT);
    hg.reenter=0; uint32_t calls=hg.calls;
    assert(CoopMissionSenderTick(&sender,&full,18,&replacement,send_packet,&hg)==COOP_SEND_OVERFLOW);
    assert(hg.calls==calls);
    report=CoopMissionPumpTick(&h.pump,&h.inbox,&h.state,18,&replacement,CoopMissionOutboxSink,&full,2);
    assert(report.responses_queued==1);
    assert(CoopMissionSenderTick(&sender,&full,18,&replacement,send_packet,&hg)==COOP_SEND_QUEUED);
    pump(&g,18,&replacement);
    assert(g.state.state.revision==5 && g.state.state.objectives[0].progress==4);
    assert(CoopMissionSenderTick(&sender,&full,0,&replacement,send_packet,&hg)==COOP_SEND_WAIT_TRANSPORT);
    assert(CoopMissionSenderTick(&sender,&full,18,NULL,send_packet,&hg)==COOP_SEND_WAIT_SCOPE);
    calls=hg.calls;
    assert(CoopMissionSenderTick(&sender,&full,18,&replacement,send_packet,&hg)==COOP_SEND_WAIT_TRANSPORT);
    assert(hg.calls==calls);
    assert(CoopMissionSenderTick(&sender,&full,19,&replacement,send_packet,&hg)==COOP_SEND_IDLE);
    assert(CoopMissionSenderTick(&sender,&h.outbox,19,&replacement,send_packet,&hg)==COOP_SEND_INVALID);
    assert(sender.owner==&full);
    puts("PASS bidirectional mission route, pending retries, real ACK accounting, rebind and overflow baseline repair");
    return 0;
}
