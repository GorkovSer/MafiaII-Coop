#ifndef COOP_MISSION_REPLICA_H
#define COOP_MISSION_REPLICA_H
#include "mission_wire.h"
typedef struct { uint32_t present; CoopMissionPacket packet; } CoopMissionResponse;
/* Draft transport-independent dispatcher. sender_role must come from the
   authenticated connection, NEVER from a packet field. Future caller must
   recheck physical-world authorization before every receive/apply/send.
   Response is an enqueue request only, not proof of delivery or engine apply.
   No input/state/output aliases; no cross-thread use. */
CoopMissionResult CoopMissionHandle(CoopMissionState *state,uint32_t sender_role,
    const CoopMissionPacket *packet,CoopMissionResponse *response);
int CoopMissionRequestSnapshot(const CoopMissionState *state,CoopMissionResponse *response);
#endif
