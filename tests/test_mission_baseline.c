/* Source-only draft scenarios for causal baseline replies; no game/network. */
#include "../src/coop/mission_pump.h"
#include <assert.h>
#include <stdio.h>
static int record(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    assert(ticket==17); return CoopMissionDecode(bytes,length,context);
}
int main(void) {
    CoopMissionScope scope={0}; scope.session_id=1; scope.connection_id=2;
    scope.world_generation=3; scope.host_epoch=4; scope.checkpoint_key[0]=5;
    CoopMissionState host,guest; CoopMissionResponse request,first,second,ack;
    CoopMissionDelta delta; CoopMissionObjective goal={1,COOP_OBJECTIVE_ACTIVE,0,10};
    CoopMissionInit(&host,COOP_MISSION_HOST); CoopMissionInit(&guest,COOP_MISSION_GUEST);
    assert(CoopMissionBind(&host,&scope) && CoopMissionBind(&guest,&scope));
    assert(CoopMissionSet(&host,&goal,&delta)==COOP_MISSION_APPLIED);
    assert(CoopMissionRequestSnapshot(&guest,&request));
    uint64_t id=request.packet.payload.control.baseline_id;
    assert(id && CoopMissionRequestSnapshot(&guest,&ack));
    assert(ack.packet.payload.control.baseline_id==id); /* Retry keeps its request ID. */
    assert(CoopMissionHandle(&host,COOP_MISSION_GUEST,&request.packet,&first)==COOP_MISSION_APPLIED);
    assert(first.packet.payload.snapshot.baseline_id==id);
    assert(CoopMissionRequireSnapshot(&guest) && guest.expected_baseline>id);
    goal.progress=1; assert(CoopMissionSet(&host,&goal,&delta)==COOP_MISSION_APPLIED);
    assert(CoopMissionReceiveSnapshot(&guest,&first.packet.payload.snapshot)==COOP_MISSION_STALE);
    assert(!guest.have_baseline && !CoopMissionReady(&guest));
    assert(CoopMissionRequestSnapshot(&guest,&request));
    assert(CoopMissionHandle(&host,COOP_MISSION_GUEST,&request.packet,&second)==COOP_MISSION_APPLIED);
    assert(CoopMissionReceiveSnapshot(&guest,&second.packet.payload.snapshot)==COOP_MISSION_APPLIED);
    assert(CoopMissionReady(&guest) && guest.state.revision==2 && !guest.state.baseline_id);
    assert(CoopMissionRequireSnapshot(&guest));
    CoopMissionSnapshot unsolicited;
    assert(CoopMissionExport(&host,&unsolicited) && !unsolicited.baseline_id);
    assert(CoopMissionReceiveSnapshot(&guest,&unsolicited)==COOP_MISSION_STALE);
    assert(CoopMissionReceiveSnapshot(&guest,&second.packet.payload.snapshot)==COOP_MISSION_STALE);
    assert(!CoopMissionReady(&guest) && guest.state.revision==2);
    assert(CoopMissionRequestSnapshot(&guest,&request));
    assert(CoopMissionHandle(&host,COOP_MISSION_GUEST,&request.packet,&second)==COOP_MISSION_APPLIED);
    assert(CoopMissionReceiveSnapshot(&guest,&second.packet.payload.snapshot)==COOP_MISSION_UNCHANGED);
    assert(CoopMissionReady(&guest));
    uint64_t serial=guest.baseline_serial;
    CoopMissionWithdraw(&guest); assert(CoopMissionBind(&guest,&scope));
    assert(guest.expected_baseline>serial);
    assert(CoopMissionReceiveSnapshot(&guest,&second.packet.payload.snapshot)==COOP_MISSION_STALE);
    guest.baseline_serial=UINT64_MAX;
    assert(!CoopMissionRequireSnapshot(&guest) && guest.baseline_exhausted);
    assert(!CoopMissionRequestSnapshot(&guest,&request) && !request.present);
    assert(CoopMissionReceiveSnapshot(&guest,&second.packet.payload.snapshot)==COOP_MISSION_EXHAUSTED);
    CoopMissionWithdraw(&guest);
    assert(!CoopMissionBind(&guest,&scope) && !guest.bound);
    /* Refresh/coalescing of a pending host reply must preserve its correlation
       ID even when the local goal advances before the sink accepts it. */
    CoopMissionState h; CoopMissionPump pump; CoopMissionInbox inbox;
    CoopMissionInit(&h,COOP_MISSION_HOST); assert(CoopMissionBind(&h,&scope));
    CoopMissionPumpInit(&pump); CoopMissionInboxInit(&inbox,COOP_MISSION_HOST);
    CoopMissionPacket p={0},sent={0}; p.type=COOP_MISSION_RESYNC;
    p.payload.control.scope=scope; p.payload.control.baseline_id=42;
    unsigned char bytes[COOP_MISSION_WIRE_MAX]; size_t length=CoopMissionEncode(&p,bytes,sizeof(bytes));
    assert(length && CoopMissionInboxPush(&inbox,COOP_MISSION_GUEST,17,bytes,length)==COOP_INBOX_QUEUED);
    CoopMissionPumpReport report=CoopMissionPumpTick(&pump,&inbox,&h,17,&scope,NULL,NULL,1);
    assert(report.status==COOP_PUMP_BACKPRESSURE && !report.responses_queued &&
        report.consumed==1 && pump.pending.packet.payload.snapshot.baseline_id==42);
    assert(CoopMissionPumpSet(&pump,&h,&scope,&goal)==COOP_MISSION_APPLIED);
    report=CoopMissionPumpTick(&pump,&inbox,&h,17,&scope,record,&sent,1);
    assert(report.responses_queued==1 && sent.type==COOP_MISSION_SNAPSHOT);
    assert(sent.payload.snapshot.baseline_id==42 && sent.payload.snapshot.revision==1);
    puts("PASS baseline correlation, old reply refusal, persistent serial/exhaustion and host reply coalescing");
    return 0;
}
