#ifndef COOP_MISSION_WIRE_H
#define COOP_MISSION_WIRE_H
#include <stddef.h>
#include "mission_state.h"

/* Standalone DRAFT M2MJ/version2 codec. Not accepted by the live protocol-3 dispatcher.
   Future transport must negotiate a new capability/version, authenticate the
   peer role, and dispatch only in a verified physical-world scope. */
#define COOP_MISSION_WIRE_MAX (84u+16u*COOP_MISSION_OBJECTIVES)
#define COOP_MISSION_WIRE_VERSION 2u
enum { COOP_MISSION_SNAPSHOT=1, COOP_MISSION_DELTA=2,
    COOP_MISSION_ACK=3, COOP_MISSION_RESYNC=4 };
typedef struct {
    uint32_t type;
    union {
        CoopMissionSnapshot snapshot;
        CoopMissionDelta delta;
        struct { CoopMissionScope scope; uint64_t revision, baseline_id; } control;
    } payload;
} CoopMissionPacket;
/* Big endian, exact lengths, no native struct padding, allocation or strings.
   Encode leaves output untouched on failure; decode zeroes output on failure.
   Input and output storage must not alias. */
size_t CoopMissionEncode(const CoopMissionPacket *packet,unsigned char *out,size_t capacity);
int CoopMissionDecode(const unsigned char *bytes,size_t length,CoopMissionPacket *out);
/* Tag-based read-only accessor, not a validation or authorization check. */
const CoopMissionScope *CoopMissionPacketScope(const CoopMissionPacket *packet);
#endif
