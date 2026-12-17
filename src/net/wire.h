#ifndef COOP_WIRE_H
#define COOP_WIRE_H
#include <stddef.h>
#include <stdint.h>

#include "world_sync.h"
#define COOP_PROTOCOL 3
#define COOP_MODULE_VERSION 6u /* visual MVP 0.0.6; exact compatibility */
#define COOP_CAP_TELEMETRY 1u
#define COOP_CAP_VISUAL_SCENE 2u /* Explicit operator-agreed scene; visual models only. */
/* Additive opt-in extension. Exact capability match is required by HELLO.
   Existing STATE size/layout is unchanged; display has no gameplay authority. */
#define COOP_CAP_HOST_VIEW 4u
#define COOP_VIEW_TTL 1000u
enum {COOP_VIEW_HIDDEN=0, COOP_VIEW_ACTIVE=1, COOP_VIEW_DONE=2, COOP_VIEW_FAILED=3};
#define COOP_WIRE_MAX 64
#define COOP_STATE_MAX_AGE_MS 2000u /* Receiver-local validity; not a wire timestamp. */
#define COOP_HEADING_MAX 3.1415928f
enum { COOP_HELLO = 1, COOP_WELCOME = 2, COOP_STATE = 3, COOP_VIEW_REQUEST = 7, COOP_VIEW_SAMPLE = 8 };
typedef struct {
    uint16_t type;
    uint64_t session;
    uint32_t sequence;
    uint32_t player_id, epoch, active;
    float position[3];
    float heading; /* Visual facing in XY radians; never inferred from motion. */
    uint32_t heading_valid; /* Zero: unavailable, heading must also be zero. */
    unsigned char build[32];
    uint32_t capabilities;
    uint32_t module_version;
    CoopWorldToken world;
    uint64_t view_nonce; /* guest-created connection-scoped correlation only */
    uint32_t view_request,view_load,view_status,view_age; /* no absolute host clock */
} CoopMessage;

extern const unsigned char CoopGameBuild[32];
size_t CoopWireEncode(const CoopMessage *message, unsigned char out[COOP_WIRE_MAX]);
int CoopWireDecode(const unsigned char *bytes, size_t length, CoopMessage *out);
int CoopSequenceNewer(uint32_t value, uint32_t previous);
int CoopHeadingValid(float heading, uint32_t available);
#endif
