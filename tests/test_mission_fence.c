/* Pure boundary scenarios. Callback publication simulates a network fault
   during a game tick; it is NOT a two-thread/game acceptance test. */
#include "../src/coop/mission_fence.h"
#include <assert.h>
#include <stdio.h>
typedef struct {
    uint32_t calls, retire_on_copy;
    CoopMissionRetirementFence *fence;
    CoopMissionPacket last;
} Sink;
static int copy(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    Sink *sink=context; ++sink->calls;
    assert(CoopMissionDecode(bytes,length,&sink->last));
    if(sink->retire_on_copy) assert(CoopMissionFencePublish(sink->fence,ticket));
    return 1;
}
static int busy(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    (void)context; (void)ticket; (void)bytes; (void)length; return 0;
}
int main(void) {
    CoopMissionRetirementFence fence; CoopMissionFenceInit(&fence);
    CoopMissionAuthorizationTickets tickets; CoopMissionTicketsInit(&tickets);
    assert(!CoopMissionFenceRead(&fence) && !CoopMissionFencePublish(&fence,0));
    assert(CoopMissionTicketsNext(&tickets,&fence)==1);
    assert(CoopMissionFencePublish(&fence,17) && CoopMissionTicketsNext(&tickets,&fence)==18);
    assert(!CoopMissionFencePublish(&fence,16) && !CoopMissionFencePublish(&fence,17));
    assert(CoopMissionFencePublish(&fence,18) && CoopMissionTicketsNext(&tickets,&fence)==19);
    CoopMissionScope scope={0}; scope.session_id=1; scope.connection_id=2;
    scope.world_generation=3; scope.host_epoch=4; scope.checkpoint_key[0]=5;
    CoopMissionState host,guest; CoopMissionPump hp,gp; CoopMissionInbox hq,gq;
    CoopMissionInit(&host,COOP_MISSION_HOST); CoopMissionInit(&guest,COOP_MISSION_GUEST);
    assert(CoopMissionBind(&host,&scope) && CoopMissionBind(&guest,&scope));
    CoopMissionPumpInit(&hp); CoopMissionPumpInit(&gp);
    CoopMissionInboxInit(&hq,COOP_MISSION_HOST); CoopMissionInboxInit(&gq,COOP_MISSION_GUEST);
    CoopMissionObjective goal={1,COOP_OBJECTIVE_ACTIVE,0,10};
    assert(CoopMissionPumpSet(&hp,&host,&scope,&goal)==COOP_MISSION_APPLIED);
    Sink sink={0}; sink.fence=&fence;
    CoopMissionFencedPumpReport report=CoopMissionPumpTickFenced(&fence,&hp,&hq,&host,
        19,&scope,copy,&sink,2);
    assert(report.work.responses_queued==1 && host.state.revision==1);
    assert(CoopMissionFencePublish(&fence,19)); uint32_t calls=sink.calls;
    report=CoopMissionPumpTickFenced(&fence,&hp,&hq,&host,19,&scope,copy,&sink,2);
    assert(report.retired_ticket==19 && report.work.status==COOP_PUMP_WAIT_TRANSPORT);
    assert(sink.calls==calls && host.state.count==1 && host.state.revision==1);
    report=CoopMissionPumpTickFenced(&fence,&hp,&hq,&host,20,&scope,copy,&sink,2);
    assert(report.work.responses_queued==1 && hp.authorization_ticket==20);
    assert(!CoopMissionFencePublish(&fence,18)); calls=sink.calls;
    report=CoopMissionPumpTickFenced(&fence,&hp,&hq,&host,20,&scope,copy,&sink,2);
    assert(!report.retired_ticket && hp.authorization_ticket==20 && sink.calls==calls);
    report=CoopMissionPumpTickFenced(&fence,&gp,&gq,&guest,21,&scope,copy,&sink,2);
    assert(sink.last.type==COOP_MISSION_RESYNC);
    CoopMissionPacket baseline={0}; baseline.type=COOP_MISSION_SNAPSHOT;
    assert(CoopMissionExport(&host,&baseline.payload.snapshot));
    baseline.payload.snapshot.baseline_id=sink.last.payload.control.baseline_id;
    unsigned char bytes[COOP_MISSION_WIRE_MAX]; size_t length=CoopMissionEncode(&baseline,bytes,sizeof(bytes));
    assert(length && CoopMissionInboxPush(&gq,COOP_MISSION_HOST,21,bytes,length)==COOP_INBOX_QUEUED);
    report=CoopMissionPumpTickFenced(&fence,&gp,&gq,&guest,21,&scope,copy,&sink,2);
    assert(CoopMissionReady(&guest));
    assert(CoopMissionFencePublish(&fence,22));
    report=CoopMissionPumpTickFenced(&fence,&gp,&gq,&guest,21,&scope,copy,&sink,2);
    assert(report.retired_ticket==22 && !CoopMissionReady(&guest));
    uint64_t serial=guest.baseline_serial;
    report=CoopMissionPumpTickFenced(&fence,&gp,&gq,&guest,21,&scope,copy,&sink,2);
    assert(!report.retired_ticket && guest.baseline_serial==serial);
    sink.retire_on_copy=1;
    report=CoopMissionPumpTickFenced(&fence,&gp,&gq,&guest,23,&scope,copy,&sink,2);
    assert(report.retired_ticket==23 && report.work.status==COOP_PUMP_WAIT_TRANSPORT);
    assert(!gp.have_scope && !gp.authorization_ticket && !CoopMissionReady(&guest));
    sink.retire_on_copy=0;
    CoopMissionRetirementFence network; CoopMissionFenceInit(&network);
    CoopMissionSendConfig config={10,20}; CoopMissionSendPolicy policy;
    CoopMissionSender sender; CoopMissionOutbox out;
    assert(CoopMissionSendPolicyInit(&policy,&config));
    CoopMissionSenderInit(&sender); CoopMissionOutboxInit(&out,COOP_MISSION_HOST);
    baseline.payload.snapshot.baseline_id=0;
    length=CoopMissionEncode(&baseline,bytes,sizeof(bytes));
    assert(CoopMissionOutboxSink(&out,31,bytes,length));
    CoopMissionSendDecision decision=CoopMissionSendPolicyTickFenced(&network,&policy,&sender,&out,
        31,&scope,100,busy,NULL);
    assert(decision.sender_status==COOP_SEND_BLOCKED && !CoopMissionFenceRead(&network));
    decision=CoopMissionSendPolicyTickFenced(&network,&policy,&sender,&out,31,&scope,120,busy,NULL);
    assert(decision.status==COOP_SEND_POLICY_STALLED && CoopMissionFenceRead(&network)==31);
    report=CoopMissionPumpTickFenced(&network,&hp,&hq,&host,31,&scope,copy,&sink,2);
    assert(report.work.status==COOP_PUMP_WAIT_TRANSPORT && host.state.revision==1);
    CoopMissionRetirementFence exhausted; CoopMissionFenceInit(&exhausted);
    assert(CoopMissionFencePublish(&exhausted,UINT32_MAX));
    assert(!CoopMissionTicketsNext(&tickets,&exhausted) && tickets.exhausted);
    assert(!CoopMissionTicketsNext(&tickets,&fence)); /* No wrap after exhaustion. */
    puts("PASS retirement fence, idempotent closure, late faults, preserved host ledger and local ticket exhaustion");
    return 0;
}
