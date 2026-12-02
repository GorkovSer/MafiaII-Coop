#include "../src/coop/mission_replica.h"
#include <assert.h>
#include <stdio.h>
/* Model only: every hop uses the real codec, no sockets or engine callbacks. */
static CoopMissionResult deliver(CoopMissionState *to,uint32_t sender,
    const CoopMissionPacket *packet,CoopMissionResponse *response) {
    unsigned char bytes[COOP_MISSION_WIRE_MAX]; CoopMissionPacket received;
    size_t size=CoopMissionEncode(packet,bytes,sizeof(bytes));
    assert(size && CoopMissionDecode(bytes,size,&received));
    return CoopMissionHandle(to,sender,&received,response);
}
int main(void) {
    CoopMissionState host,guest; CoopMissionScope scope={0};
    CoopMissionResponse request,snapshot,ack,reply;
    CoopMissionPacket delta={0};
    CoopMissionObjective goal={1,COOP_OBJECTIVE_ACTIVE,0,10};
    scope.session_id=1; scope.connection_id=2; scope.world_generation=3;
    scope.host_epoch=4; scope.checkpoint_key[0]=5;
    CoopMissionInit(&host,COOP_MISSION_HOST); CoopMissionInit(&guest,COOP_MISSION_GUEST);
    assert(CoopMissionBind(&host,&scope) && CoopMissionBind(&guest,&scope));
    assert(CoopMissionRequestSnapshot(&guest,&request) && request.present);
    assert(deliver(&host,COOP_MISSION_GUEST,&request.packet,&snapshot)==COOP_MISSION_APPLIED);
    assert(snapshot.present && snapshot.packet.type==COOP_MISSION_SNAPSHOT);
    assert(deliver(&guest,COOP_MISSION_HOST,&snapshot.packet,&ack)==COOP_MISSION_APPLIED);
    assert(ack.present && ack.packet.type==COOP_MISSION_ACK);
    assert(deliver(&host,COOP_MISSION_GUEST,&ack.packet,&reply)==COOP_MISSION_UNCHANGED && !reply.present);
    delta.type=COOP_MISSION_DELTA;
    assert(CoopMissionSet(&host,&goal,&delta.payload.delta)==COOP_MISSION_APPLIED);
    assert(deliver(&guest,COOP_MISSION_GUEST,&delta,&reply)==COOP_MISSION_INVALID && !reply.present);
    assert(deliver(&host,COOP_MISSION_GUEST,&delta,&reply)==COOP_MISSION_INVALID && !reply.present);
    assert(deliver(&guest,COOP_MISSION_HOST,&delta,&ack)==COOP_MISSION_APPLIED);
    assert(deliver(&host,COOP_MISSION_GUEST,&ack.packet,&reply)==COOP_MISSION_APPLIED);
    assert(host.acknowledged_revision==1 && !reply.present);
    goal.progress=1;
    assert(CoopMissionSet(&host,&goal,&delta.payload.delta)==COOP_MISSION_APPLIED);
    /* Revision two is dropped; revision three must request a full resync. */
    goal.progress=2;
    assert(CoopMissionSet(&host,&goal,&delta.payload.delta)==COOP_MISSION_APPLIED);
    assert(deliver(&guest,COOP_MISSION_HOST,&delta,&request)==COOP_MISSION_NEED_SNAPSHOT);
    assert(request.present && request.packet.type==COOP_MISSION_RESYNC && guest.state.revision==1);
    assert(!CoopMissionReady(&guest));
    assert(deliver(&host,COOP_MISSION_GUEST,&request.packet,&snapshot)==COOP_MISSION_APPLIED);
    assert(deliver(&guest,COOP_MISSION_HOST,&snapshot.packet,&ack)==COOP_MISSION_APPLIED);
    assert(deliver(&host,COOP_MISSION_GUEST,&ack.packet,&reply)==COOP_MISSION_APPLIED);
    assert(guest.state.revision==3 && guest.state.objectives[0].progress==2);
    assert(CoopMissionReady(&guest));
    assert(deliver(&guest,COOP_MISSION_HOST,&snapshot.packet,&ack)==COOP_MISSION_UNCHANGED);
    ++scope.connection_id;
    assert(CoopMissionBind(&guest,&scope));
    assert(deliver(&guest,COOP_MISSION_HOST,&snapshot.packet,&reply)==COOP_MISSION_INVALID && !reply.present);
    CoopMissionWithdraw(&guest);
    assert(!CoopMissionRequestSnapshot(&guest,&reply) && !reply.present);
    puts("PASS mission replica initial baseline, role checks, acknowledgements, dropped update resync and old scope refusal");
    return 0;
}
