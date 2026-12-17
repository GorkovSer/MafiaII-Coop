/* Portable guest display contract. No game, sockets, HUD or engine writes.
   Every scope and physical grant supplied here is synthetic. */
#include "../src/coop/joe_attempt.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void local_active(CoopRestoreChain *local, uint64_t now) {
    static const unsigned ids[]={251010001,251010037,251010002,251010003,251010032,251010003};
    CoopQuestObservation q={.key=2,.kind=12,.child_count=6};
    for(unsigned i=0;i<6;++i) {
        char name[16]; snprintf(name,sizeof(name),"%010u",ids[i]);
        q.children[i].slot=i; q.children[i].text_id=ids[i]; q.children[i].state=i<5;
        assert(CoopQuestNameFromAscii(name,10,q.children[i].name_words));
    }
    CoopChainRequest(local,1,2,0xa000);
    CoopChainRead(local,1,0); CoopChainOuter(local,1);
    CoopChainEvent(local,32); CoopChainEvent(local,33);
    CoopChainReturn(local,1,1,now-300);
    CoopChainSample(local,now-250,93,2,1,&q);
    CoopChainSample(local,now,93,2,1,&q);
    assert(local->phase==COOP_CHAIN_ACTIVE);
}

static void expect_display(const CoopMissionState *guest,const CoopJoeGrant *grant,
    const CoopRestoreChain *local,uint64_t now,uint32_t display) {
    CoopMissionState saved_guest;
    CoopRestoreChain saved_local;
    memcpy(&saved_guest,guest,sizeof(saved_guest)); memcpy(&saved_local,local,sizeof(saved_local));
    assert(CoopJoeGuestStatus(guest,grant,local,now)==display);
    assert(!memcmp(guest,&saved_guest,sizeof(saved_guest)));
    assert(!memcmp(local,&saved_local,sizeof(saved_local)));
}

static CoopMissionSnapshot export_with_nonce(const CoopMissionState *host,
    const CoopMissionState *guest) {
    CoopMissionSnapshot snapshot;
    assert(guest->expected_baseline && CoopMissionExport(host,&snapshot));
    snapshot.baseline_id=guest->expected_baseline;
    return snapshot;
}

int main(void) {
    CoopMissionScope scope={.session_id=1,.connection_id=2,.world_generation=3,
                           .host_epoch=4,.checkpoint_key={5}};
    CoopMissionState host,guest;
    CoopMissionPump pump;
    CoopMissionInit(&host,COOP_MISSION_HOST); CoopMissionInit(&guest,COOP_MISSION_GUEST);
    CoopMissionPumpInit(&pump);
    assert(CoopMissionBind(&host,&scope) && CoopMissionBind(&guest,&scope));
    CoopRestoreChain local={.generation=30};
    local_active(&local,500);
    CoopJoeGrant grant={scope,local.generation,17};
    CoopMissionObjective joe={17,COOP_OBJECTIVE_ACTIVE,0,1};
    CoopMissionDelta delta;
    assert(CoopMissionSet(&host,&joe,&delta)==COOP_MISSION_APPLIED);
    joe.status=COOP_OBJECTIVE_DONE; joe.progress=1;
    assert(CoopMissionSet(&host,&joe,&delta)==COOP_MISSION_APPLIED);
    CoopMissionSnapshot first=export_with_nonce(&host,&guest);
    expect_display(&guest,&grant,&local,500,0); /* no correlated baseline */
    assert(CoopMissionReceiveSnapshot(&guest,&first)==COOP_MISSION_APPLIED);
    expect_display(&guest,NULL,&local,500,0); /* no independent current grant */
    expect_display(&guest,&grant,&local,500,COOP_OBJECTIVE_DONE);
    assert(local.phase==COOP_CHAIN_ACTIVE); /* display is not engine application */
    expect_display(&guest,&grant,&local,1499,COOP_OBJECTIVE_DONE);
    expect_display(&guest,&grant,&local,1501,0); /* stale physical evidence */

    /* Same-attempt reconnect: retirement hides retained terminal state, and
       neither an old nonce nor an old connection grant can restore it. */
    assert(CoopMissionPumpRetire(&pump,&guest,17));
    assert(guest.state.revision==2 && guest.state.objectives[0].status==COOP_OBJECTIVE_DONE);
    expect_display(&guest,&grant,&local,500,0);
    assert(CoopMissionReceiveSnapshot(&guest,&first)==COOP_MISSION_STALE);
    expect_display(&guest,&grant,&local,500,0);

    CoopMissionScope rejoined=scope; ++rejoined.connection_id; ++rejoined.world_generation;
    assert(CoopMissionHostRebind(&host,&rejoined) && CoopMissionBind(&guest,&rejoined));
    assert(CoopMissionReceiveSnapshot(&guest,&first)==COOP_MISSION_INVALID);
    CoopJoeGrant current={rejoined,local.generation,17};
    expect_display(&guest,&current,&local,500,0);
    CoopMissionSnapshot recovery=export_with_nonce(&host,&guest);
    assert(CoopMissionReceiveSnapshot(&guest,&recovery)==COOP_MISSION_APPLIED);
    expect_display(&guest,&grant,&local,500,0);
    expect_display(&guest,&current,&local,500,COOP_OBJECTIVE_DONE);

    /* Replay has the same checkpoint key and canonical objective ID, but a
       new host epoch. Old terminal evidence must never become the new state. */
    CoopMissionScope replay=rejoined; ++replay.host_epoch; ++replay.world_generation;
    assert(CoopMissionBind(&host,&replay) && CoopMissionBind(&guest,&replay));
    assert(CoopMissionReceiveSnapshot(&guest,&recovery)==COOP_MISSION_INVALID);
    joe.status=COOP_OBJECTIVE_ACTIVE; joe.progress=0;
    assert(CoopMissionSet(&host,&joe,&delta)==COOP_MISSION_APPLIED);
    CoopMissionSnapshot new_baseline=export_with_nonce(&host,&guest);
    CoopJoeGrant replay_grant={replay,local.generation,17};
    expect_display(&guest,&replay_grant,&local,500,0);
    assert(CoopMissionReceiveSnapshot(&guest,&new_baseline)==COOP_MISSION_APPLIED);
    expect_display(&guest,&current,&local,500,0);
    local_active(&local,900);
    expect_display(&guest,&replay_grant,&local,900,0); /* old local generation */
    replay_grant.generation=local.generation;
    expect_display(&guest,&replay_grant,&local,900,COOP_OBJECTIVE_ACTIVE);
    puts("PASS Joe guest display: retired DONE hidden, correlated rejoin, new attempt ACTIVE");
    return 0;
}
