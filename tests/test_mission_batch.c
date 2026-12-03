/* Pure host transaction/codec tests. No physical scope or campaign acceptance. */
#include "../src/coop/mission_pump.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static CoopMissionScope scope(void) {
    CoopMissionScope s={0};
    s.session_id=1; s.connection_id=2; s.world_generation=3;
    s.host_epoch=4; s.checkpoint_key[0]=5;
    return s;
}
static void host_init(CoopMissionState *s) {
    CoopMissionScope w=scope();
    CoopMissionInit(s,COOP_MISSION_HOST); assert(CoopMissionBind(s,&w));
}
static void state_atomic(void) {
    CoopMissionState host,before;
    CoopMissionObjective items[COOP_MISSION_OBJECTIVES];
    for(uint32_t i=0;i<COOP_MISSION_OBJECTIVES;++i)
        items[i]=(CoopMissionObjective){i+1,COOP_OBJECTIVE_ACTIVE,0,10};
    host_init(&host);
    assert(CoopMissionSetBatch(&host,NULL,0)==COOP_MISSION_UNCHANGED);
    assert(CoopMissionSetBatch(&host,items,2)==COOP_MISSION_APPLIED);
    assert(host.state.count==2 && host.state.revision==2 && !host.have_delta);
    CoopMissionDelta zero={0}; assert(!memcmp(&host.last_delta,&zero,sizeof(zero)));
    before=host;
    assert(CoopMissionSetBatch(&host,items,2)==COOP_MISSION_UNCHANGED);
    assert(!memcmp(&host,&before,sizeof(host)));
    items[1].id=items[0].id;
    assert(CoopMissionSetBatch(&host,items,2)==COOP_MISSION_INVALID);
    assert(!memcmp(&host,&before,sizeof(host)));
    assert(CoopMissionSetBatch(&host,NULL,1)==COOP_MISSION_INVALID);
    assert(CoopMissionSetBatch(&host,items,COOP_MISSION_OBJECTIVES+1)==COOP_MISSION_INVALID);
    assert(!memcmp(&host,&before,sizeof(host)));

    /* A terminal conflict at every possible position rolls back valid earlier items. */
    for(uint32_t bad=0;bad<COOP_MISSION_OBJECTIVES;++bad) {
        host_init(&host);
        for(uint32_t i=0;i<COOP_MISSION_OBJECTIVES;++i)
            items[i]=(CoopMissionObjective){i+1,COOP_OBJECTIVE_ACTIVE,0,10};
        CoopMissionObjective done={bad+1,COOP_OBJECTIVE_DONE,10,10}; CoopMissionDelta delta;
        assert(CoopMissionSet(&host,&done,&delta)==COOP_MISSION_APPLIED);
        before=host;
        assert(CoopMissionSetBatch(&host,items,COOP_MISSION_OBJECTIVES)==COOP_MISSION_CONFLICT);
        assert(!memcmp(&host,&before,sizeof(host)));
    }
    host_init(&host);
    assert(CoopMissionSetBatch(&host,items,COOP_MISSION_OBJECTIVES-1)==COOP_MISSION_APPLIED);
    before=host;
    CoopMissionObjective extra[2]={{32,COOP_OBJECTIVE_ACTIVE,0,10},{33,COOP_OBJECTIVE_ACTIVE,0,10}};
    assert(CoopMissionSetBatch(&host,extra,2)==COOP_MISSION_FULL);
    assert(!memcmp(&host,&before,sizeof(host)));

    host_init(&host);
    assert(CoopMissionSetBatch(&host,items,1)==COOP_MISSION_APPLIED);
    host.state.revision=UINT64_MAX-1; before=host;
    items[0].progress=1;
    assert(CoopMissionSetBatch(&host,items,2)==COOP_MISSION_EXHAUSTED);
    assert(!memcmp(&host,&before,sizeof(host)));
    host.role=COOP_MISSION_GUEST; before=host;
    assert(CoopMissionSetBatch(&host,items,2)==COOP_MISSION_INVALID);
    assert(!memcmp(&host,&before,sizeof(host)));
    host_init(&host); CoopMissionWithdraw(&host); before=host;
    assert(CoopMissionSetBatch(&host,items,2)==COOP_MISSION_INVALID);
    assert(!memcmp(&host,&before,sizeof(host)));
}
typedef struct {int allow; uint32_t accepted; CoopMissionPacket packet;} Sink;
static int accept(void *context,uint32_t ticket,const unsigned char *bytes,size_t length) {
    Sink *s=context; assert(ticket==17);
    if(!s->allow) return 0;
    assert(CoopMissionDecode(bytes,length,&s->packet)); ++s->accepted; return 1;
}
static void pump_atomic(void) {
    CoopMissionState host,guest,before,foreign;
    CoopMissionScope w=scope(),wrong=w; ++wrong.host_epoch;
    CoopMissionPump pump,saved;
    CoopMissionObjective items[2]={{1,COOP_OBJECTIVE_ACTIVE,0,10},{2,COOP_OBJECTIVE_ACTIVE,0,10}};
    host_init(&host); CoopMissionPumpInit(&pump); before=host; saved=pump;
    items[1].id=0;
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,items,2)==COOP_MISSION_INVALID);
    assert(!memcmp(&host,&before,sizeof(host)) && !memcmp(&pump,&saved,sizeof(pump)));
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,NULL,0)==COOP_MISSION_UNCHANGED);
    assert(!memcmp(&pump,&saved,sizeof(pump)) && !pump.owner);
    items[1].id=2;
    assert(CoopMissionPumpSetBatch(&pump,&host,&wrong,items,2)==COOP_MISSION_INVALID);
    assert(!memcmp(&host,&before,sizeof(host)) && !memcmp(&pump,&saved,sizeof(pump)));
    pump.active=1; saved=pump;
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,items,2)==COOP_MISSION_INVALID);
    assert(!memcmp(&pump,&saved,sizeof(pump))); pump.active=0;
    host_init(&foreign); pump.owner=&foreign; saved=pump;
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,items,2)==COOP_MISSION_INVALID);
    assert(!memcmp(&host,&before,sizeof(host)) && !memcmp(&pump,&saved,sizeof(pump)));

    CoopMissionPumpInit(&pump);
    CoopMissionInbox inbox; CoopMissionInboxInit(&inbox,COOP_MISSION_HOST); Sink sink={0};
    CoopMissionPumpReport report=CoopMissionPumpTick(&pump,&inbox,&host,17,&w,accept,&sink,1);
    assert(report.status==COOP_PUMP_BACKPRESSURE);
    CoopMissionInit(&guest,COOP_MISSION_GUEST); assert(CoopMissionBind(&guest,&w));
    CoopMissionResponse request,reply;
    assert(CoopMissionRequestSnapshot(&guest,&request));
    assert(CoopMissionHandle(&host,COOP_MISSION_GUEST,&request.packet,&pump.pending)==COOP_MISSION_APPLIED);
    uint64_t nonce=guest.expected_baseline;
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,items,2)==COOP_MISSION_APPLIED);
    assert(pump.pending.packet.type==COOP_MISSION_SNAPSHOT);
    assert(pump.pending.packet.payload.snapshot.baseline_id==nonce);
    assert(pump.pending.packet.payload.snapshot.count==2 && host.state.revision==2);
    before=host; saved=pump; items[0].progress=1; items[1].goal=0;
    assert(CoopMissionPumpSetBatch(&pump,&host,&w,items,2)==COOP_MISSION_INVALID);
    assert(!memcmp(&host,&before,sizeof(host)) && !memcmp(&pump,&saved,sizeof(pump)));
    report=CoopMissionPumpTick(&pump,&inbox,&host,17,&w,accept,&sink,1);
    assert(report.status==COOP_PUMP_BACKPRESSURE && !sink.accepted);
    assert(pump.pending.packet.payload.snapshot.baseline_id==nonce);
    sink.allow=1;
    report=CoopMissionPumpTick(&pump,&inbox,&host,17,&w,accept,&sink,1);
    assert(report.responses_queued==1 && sink.accepted==1 && !pump.pending.present);
    assert(host.acknowledged_revision==0);
    assert(CoopMissionHandle(&guest,COOP_MISSION_HOST,&sink.packet,&reply)==COOP_MISSION_APPLIED);
    assert(CoopMissionReady(&guest) && guest.state.count==2 && guest.state.revision==2);
    assert(CoopMissionHandle(&host,COOP_MISSION_GUEST,&reply.packet,&request)==COOP_MISSION_APPLIED);
    assert(host.acknowledged_revision==2);
}
int main(void) {
    state_atomic(); pump_atomic();
    puts("PASS atomic mission batches, rollback at32 conflict positions, full snapshots, nonce and backpressure");
    return 0;
}
