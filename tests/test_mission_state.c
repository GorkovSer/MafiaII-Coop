/* Pure coordinator scenarios; not engine or multiplayer acceptance. */
#include "../src/coop/mission_state.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static CoopMissionScope scope(void) {
    CoopMissionScope s={0};
    s.session_id=7; s.connection_id=9; s.world_generation=2; s.host_epoch=3;
    s.checkpoint_key[0]=11; return s;
}
int main(void) {
    CoopMissionState host,guest;
    CoopMissionScope world=scope();
    CoopMissionSnapshot baseline,modified;
    CoopMissionDelta first,second,third,changed;
    CoopMissionObjective objective={101,COOP_OBJECTIVE_ACTIVE,0,3};
    CoopMissionInit(&host,COOP_MISSION_HOST); CoopMissionInit(&guest,COOP_MISSION_GUEST);
    assert(!CoopMissionExport(&host,&baseline));
    assert(CoopMissionBind(&host,&world) && CoopMissionBind(&guest,&world));
    assert(CoopMissionSet(&guest,&objective,&first)==COOP_MISSION_INVALID);
    assert(CoopMissionSet(&host,&objective,&first)==COOP_MISSION_APPLIED);
    assert(CoopMissionReceiveDelta(&guest,&first)==COOP_MISSION_NEED_SNAPSHOT);
    assert(CoopMissionExport(&host,&baseline));
    baseline.baseline_id=guest.expected_baseline;
    assert(CoopMissionReceiveSnapshot(&guest,&baseline)==COOP_MISSION_APPLIED);
    assert(CoopMissionReceiveSnapshot(&guest,&baseline)==COOP_MISSION_UNCHANGED);
    modified=baseline; modified.objectives[0].progress=1;
    assert(CoopMissionReceiveSnapshot(&guest,&modified)==COOP_MISSION_CONFLICT);
    assert(guest.state.objectives[0].progress==0);
    assert(!CoopMissionReady(&guest));
    assert(CoopMissionReceiveSnapshot(&guest,&baseline)==COOP_MISSION_STALE);
    baseline.baseline_id=guest.expected_baseline;
    assert(CoopMissionReceiveSnapshot(&guest,&baseline)==COOP_MISSION_UNCHANGED);
    assert(CoopMissionReady(&guest));
    objective.progress=1;
    assert(CoopMissionSet(&host,&objective,&second)==COOP_MISSION_APPLIED);
    assert(CoopMissionReceiveDelta(&guest,&second)==COOP_MISSION_APPLIED);
    assert(CoopMissionReceiveDelta(&guest,&second)==COOP_MISSION_UNCHANGED);
    changed=second; changed.objective.progress=2;
    assert(CoopMissionReceiveDelta(&guest,&changed)==COOP_MISSION_CONFLICT);
    assert(CoopMissionReceiveDelta(&guest,&first)==COOP_MISSION_STALE);
    assert(CoopMissionAcknowledge(&host,&world,second.revision));
    assert(!CoopMissionAcknowledge(&host,&world,first.revision));
    assert(!CoopMissionAcknowledge(&host,&world,second.revision+1));
    assert(host.state.objectives[0].progress==1);
    objective.progress=2;
    assert(CoopMissionSet(&host,&objective,&third)==COOP_MISSION_APPLIED);
    objective.progress=3; objective.status=COOP_OBJECTIVE_DONE;
    assert(CoopMissionSet(&host,&objective,&changed)==COOP_MISSION_APPLIED);
    assert(CoopMissionReceiveDelta(&guest,&changed)==COOP_MISSION_NEED_SNAPSHOT);
    assert(guest.state.revision==second.revision);
    assert(CoopMissionExport(&host,&baseline));
    baseline.baseline_id=guest.expected_baseline;
    assert(CoopMissionReceiveSnapshot(&guest,&baseline)==COOP_MISSION_APPLIED);
    assert(CoopMissionReady(&guest));
    assert(guest.state.objectives[0].status==COOP_OBJECTIVE_DONE);
    objective.status=COOP_OBJECTIVE_ACTIVE; objective.progress=0;
    assert(CoopMissionSet(&host,&objective,&changed)==COOP_MISSION_CONFLICT);
    modified=baseline; ++modified.revision; modified.count=0;
    assert(CoopMissionReceiveSnapshot(&guest,&modified)==COOP_MISSION_INVALID);
    modified=baseline; ++modified.revision;
    modified.objectives[0].status=COOP_OBJECTIVE_ACTIVE; modified.objectives[0].progress=1;
    assert(CoopMissionReceiveSnapshot(&guest,&modified)==COOP_MISSION_CONFLICT);
    modified=baseline; ++modified.revision; modified.count=2;
    modified.objectives[1]=modified.objectives[0];
    assert(CoopMissionReceiveSnapshot(&guest,&modified)==COOP_MISSION_INVALID);
    assert(guest.state.revision==baseline.revision);
    ++world.connection_id;
    assert(CoopMissionBind(&guest,&world));
    assert(!guest.have_baseline && !guest.state.count);
    assert(CoopMissionReceiveSnapshot(&guest,&baseline)==COOP_MISSION_INVALID);
    assert(CoopMissionBind(&host,&world));
    assert(CoopMissionExport(&host,&baseline) && baseline.revision==0 && !baseline.count);
    baseline.baseline_id=guest.expected_baseline;
    assert(CoopMissionReceiveSnapshot(&guest,&baseline)==COOP_MISSION_APPLIED);
    for(uint32_t id=1;id<=COOP_MISSION_OBJECTIVES;++id) {
        objective.id=id; objective.status=COOP_OBJECTIVE_ACTIVE; objective.progress=0;
        assert(CoopMissionSet(&host,&objective,&changed)==COOP_MISSION_APPLIED);
        assert(CoopMissionReceiveDelta(&guest,&changed)==COOP_MISSION_APPLIED);
    }
    objective.id=999;
    assert(CoopMissionSet(&host,&objective,&changed)==COOP_MISSION_FULL);
    objective.id=1; objective.progress=1; host.state.revision=UINT64_MAX;
    assert(CoopMissionSet(&host,&objective,&changed)==COOP_MISSION_EXHAUSTED);
    assert(host.state.objectives[0].progress==0);
    CoopMissionWithdraw(&guest);
    assert(!guest.bound && !guest.have_baseline && !guest.state.count);
    memset(world.checkpoint_key,0,32);
    assert(!CoopMissionBind(&host,&world) && !host.bound);
    puts("PASS host mission journal, baseline/resync, replay, scope, capacity and revision guards");
    return 0;
}
