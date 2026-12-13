/* Future pure pump scenarios; fixture sink records copies, not ENet sends. */
#include "../src/coop/mission_pump.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
    uint32_t allow, accepted, ticket, reenter;
    int negative;
    CoopMissionPacket last;
    CoopMissionPump *pump; CoopMissionInbox *inbox; CoopMissionState *state;
    CoopMissionScope scope;
} Sink;
static int accept(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    Sink *sink=context;
    if(sink->reenter) {
        CoopMissionPumpReport nested=CoopMissionPumpTick(sink->pump,sink->inbox,sink->state,
            ticket,&sink->scope,NULL,NULL,1);
        assert(nested.status==COOP_PUMP_REENTRANT);
        assert(!CoopMissionPumpWithdraw(sink->pump,sink->state));
    }
    if(sink->negative) return -1;
    if(!sink->allow) return 0;
    assert(CoopMissionDecode(bytes,length,&sink->last));
    sink->ticket=ticket; ++sink->accepted; return 1;
}
static void push(CoopMissionInbox *q,uint32_t ticket,const CoopMissionPacket *p) {
    unsigned char bytes[COOP_MISSION_WIRE_MAX];
    size_t length=CoopMissionEncode(p,bytes,sizeof(bytes));
    assert(length && CoopMissionInboxPush(q,COOP_MISSION_HOST,ticket,bytes,length)==COOP_INBOX_QUEUED);
}
/* Producer fills the inbound ring while the guest tries to queue its ACK. */
static int overflow_on_ack(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    Sink *sink=context;
    CoopMissionPacket ack;
    assert(CoopMissionDecode(bytes,length,&ack) && ack.type==COOP_MISSION_ACK);
    for(unsigned i=0;i<COOP_MISSION_INBOX_CAPACITY;++i) push(sink->inbox,ticket,&sink->last);
    unsigned char wire[COOP_MISSION_WIRE_MAX];
    size_t n=CoopMissionEncode(&sink->last,wire,sizeof(wire));
    assert(CoopMissionInboxPush(sink->inbox,COOP_MISSION_HOST,ticket,wire,n)==COOP_INBOX_FULL);
    return 0;
}
int main(void) {
    CoopMissionScope scope={0}; scope.session_id=1; scope.connection_id=2;
    scope.world_generation=3; scope.host_epoch=4; scope.checkpoint_key[0]=5;
    CoopMissionState host,guest; CoopMissionPump hp,gp; CoopMissionInbox hq,gq;
    CoopMissionInit(&host,COOP_MISSION_HOST); CoopMissionInit(&guest,COOP_MISSION_GUEST);
    assert(CoopMissionBind(&host,&scope) && CoopMissionBind(&guest,&scope));
    CoopMissionPumpInit(&hp); CoopMissionPumpInit(&gp);
    CoopMissionInboxInit(&hq,COOP_MISSION_HOST); CoopMissionInboxInit(&gq,COOP_MISSION_GUEST);
    Sink hs={0},gs={0}; gs.allow=1;
    CoopMissionPumpReport report=CoopMissionPumpTick(&gp,&gq,&guest,17,&scope,accept,&gs,2);
    assert(report.responses_queued==1 && gs.last.type==COOP_MISSION_RESYNC);
    CoopMissionPacket packet={0}; packet.type=COOP_MISSION_SNAPSHOT;
    assert(CoopMissionExport(&host,&packet.payload.snapshot));
    packet.payload.snapshot.baseline_id=gs.last.payload.control.baseline_id;
    push(&gq,17,&packet);
    report=CoopMissionPumpTick(&gp,&gq,&guest,17,&scope,accept,&gs,2);
    assert(report.consumed==1 && report.responses_queued==1 && gs.last.type==COOP_MISSION_ACK);
    assert(CoopMissionReady(&guest));
    report=CoopMissionPumpTick(&hp,&hq,&host,17,&scope,accept,&hs,2);
    assert(report.status==COOP_PUMP_BACKPRESSURE && hp.pending.present && !hs.accepted);
    CoopMissionObjective goal={1,COOP_OBJECTIVE_ACTIVE,0,10};
    assert(CoopMissionPumpSet(&hp,&host,&scope,&goal)==COOP_MISSION_APPLIED);
    goal.progress=1;
    assert(CoopMissionPumpSet(&hp,&host,&scope,&goal)==COOP_MISSION_APPLIED);
    assert(hp.pending.packet.type==COOP_MISSION_SNAPSHOT);
    hs.negative=1;
    report=CoopMissionPumpTick(&hp,&hq,&host,17,&scope,accept,&hs,2);
    assert(report.status==COOP_PUMP_BACKPRESSURE && !hs.accepted && hp.pending.present);
    hs.negative=0;
    hs.allow=1;
    report=CoopMissionPumpTick(&hp,&hq,&host,17,&scope,accept,&hs,2);
    assert(report.responses_queued==1 && hs.accepted==1 && !hp.pending.present);
    assert(hs.last.payload.snapshot.revision==2 && hs.last.payload.snapshot.objectives[0].progress==1);
    assert(host.acknowledged_revision==0); /* Sink acceptance is not peer ACK. */
    gs.allow=0; push(&gq,17,&hs.last);
    report=CoopMissionPumpTick(&gp,&gq,&guest,17,&scope,accept,&gs,2);
    assert(report.status==COOP_PUMP_BACKPRESSURE && gp.pending.packet.type==COOP_MISSION_ACK);
    goal.progress=2; packet.type=COOP_MISSION_DELTA;
    assert(CoopMissionSet(&host,&goal,&packet.payload.delta)==COOP_MISSION_APPLIED);
    push(&gq,17,&packet);
    uint32_t tail=atomic_load(&gq.tail);
    report=CoopMissionPumpTick(&gp,&gq,&guest,17,&scope,accept,&gs,2);
    assert(report.status==COOP_PUMP_BACKPRESSURE && atomic_load(&gq.tail)==tail);
    gs.allow=1;
    report=CoopMissionPumpTick(&gp,&gq,&guest,17,&scope,accept,&gs,3);
    assert(guest.state.revision==3 && gs.last.payload.control.revision==3 && !gp.pending.present);
    /* A retained ACK must turn into resync when inbound overflow is detected. */
    goal.progress=3; assert(CoopMissionSet(&host,&goal,&packet.payload.delta)==COOP_MISSION_APPLIED);
    push(&gq,17,&packet); gs.allow=0;
    report=CoopMissionPumpTick(&gp,&gq,&guest,17,&scope,accept,&gs,2);
    assert(report.status==COOP_PUMP_BACKPRESSURE);
    for(unsigned int i=0;i<COOP_MISSION_INBOX_CAPACITY;++i) push(&gq,17,&packet);
    unsigned char bytes[COOP_MISSION_WIRE_MAX]; size_t size=CoopMissionEncode(&packet,bytes,sizeof(bytes));
    assert(CoopMissionInboxPush(&gq,COOP_MISSION_HOST,17,bytes,size)==COOP_INBOX_FULL);
    report=CoopMissionPumpTick(&gp,&gq,&guest,17,&scope,accept,&gs,2);
    assert(report.overflows==1 && report.status==COOP_PUMP_BACKPRESSURE && !CoopMissionReady(&guest));
    assert(gp.pending.packet.type==COOP_MISSION_RESYNC);
    report=CoopMissionPumpTick(&hp,&hq,&host,0,&scope,accept,&hs,2);
    assert(report.status==COOP_PUMP_WAIT_TRANSPORT && host.state.revision==4 && host.state.count==1);
    uint32_t accepted=hs.accepted;
    report=CoopMissionPumpTick(&hp,&hq,&host,17,&scope,accept,&hs,2);
    assert(report.status==COOP_PUMP_WAIT_TRANSPORT && hs.accepted==accepted);
    uint64_t revision=host.state.revision;
    CoopMissionScope replacement=scope; ++replacement.connection_id;
    assert(CoopMissionHostRebind(&host,&replacement));
    assert(host.state.revision==revision && host.state.objectives[0].progress==3 && !host.acknowledged_revision);
    assert(!CoopMissionHostRebind(&host,&scope)); /* Never return to an old connection. */
    assert(CoopMissionBind(&guest,&replacement)); gs.allow=1;
    push(&gq,17,&packet);
    report=CoopMissionPumpTick(&gp,&gq,&guest,18,&replacement,accept,&gs,2);
    assert(report.stale==1 && gs.ticket==18 && gs.last.type==COOP_MISSION_RESYNC);
    assert(gs.last.payload.control.scope.connection_id==replacement.connection_id);
    gs.reenter=1; gs.pump=&gp; gs.inbox=&gq; gs.state=&guest; gs.scope=replacement;
    assert(CoopMissionPumpRequest(&gp,&guest));
    report=CoopMissionPumpTick(&gp,&gq,&guest,18,&replacement,accept,&gs,2);
    assert(report.responses_queued==1 && !gp.active);
    assert(CoopMissionPumpWithdraw(&gp,&guest) && !guest.bound && !gp.pending.present);
    assert(CoopMissionBind(&guest,&replacement));
    report=CoopMissionPumpTick(&gp,&gq,&guest,18,&replacement,accept,&gs,2);
    assert(report.status==COOP_PUMP_WAIT_TRANSPORT && !CoopMissionReady(&guest));
    report=CoopMissionPumpTick(&gp,&gq,&guest,19,&replacement,accept,&gs,2);
    assert(report.responses_queued==1 && gs.ticket==19);
    /* Rejoin, then lose an update during the first blocked guest ACK. */
    gs.reenter=0;
    gs.last.type=COOP_MISSION_SNAPSHOT;
    uint64_t nonce=guest.expected_baseline;
    assert(CoopMissionExport(&host,&gs.last.payload.snapshot));
    gs.last.payload.snapshot.baseline_id=nonce;
    push(&gq,19,&gs.last);
    report=CoopMissionPumpTick(&gp,&gq,&guest,19,&replacement,overflow_on_ack,&gs,2);
    if(report.overflows!=1 || CoopMissionReady(&guest)) {
        fputs("FAIL guest stayed ready after overflow during blocked ACK\n",stderr);
        return 1;
    }
    assert(report.status==COOP_PUMP_BACKPRESSURE && !report.responses_queued);
    assert(gp.pending.packet.type==COOP_MISSION_RESYNC && guest.expected_baseline>nonce);
    push(&gq,19,&gs.last); /* Delayed pre-loss snapshot must not reopen readiness. */
    report=CoopMissionPumpTick(&gp,&gq,&guest,19,&replacement,accept,&gs,2);
    assert(!CoopMissionReady(&guest) && gs.last.type==COOP_MISSION_RESYNC);
    packet.type=COOP_MISSION_SNAPSHOT;
    goal.progress=4;
    assert(CoopMissionPumpSet(&hp,&host,&replacement,&goal)==COOP_MISSION_APPLIED);
    assert(CoopMissionExport(&host,&packet.payload.snapshot));
    packet.payload.snapshot.baseline_id=gs.last.payload.control.baseline_id;
    push(&gq,19,&packet);
    report=CoopMissionPumpTick(&gp,&gq,&guest,19,&replacement,accept,&gs,2);
    assert(CoopMissionReady(&guest) && guest.state.objectives[0].progress==4);
    assert(gs.last.type==COOP_MISSION_ACK && gs.last.payload.control.revision==host.state.revision);
    CoopMissionState foreign;
    CoopMissionInit(&foreign,COOP_MISSION_HOST); assert(CoopMissionBind(&foreign,&replacement));
    goal.progress=0;
    assert(CoopMissionPumpSet(&hp,&foreign,&replacement,&goal)==COOP_MISSION_INVALID);
    assert(!foreign.state.revision && !foreign.state.count && hp.owner==&host);
    report=CoopMissionPumpTick(&hp,&hq,&foreign,18,&replacement,accept,&hs,2);
    assert(report.status==COOP_PUMP_INVALID && !foreign.state.count);
    puts("PASS mission pump backpressure, coalescing, overflow recovery, reentry and host late-join ledger");
    return 0;
}
