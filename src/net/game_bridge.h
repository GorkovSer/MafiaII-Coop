#ifndef COOP_GAME_BRIDGE_H
#define COOP_GAME_BRIDGE_H
#include <stddef.h>
#include <stdint.h>
/* Local sampler configuration is not consent to transmit. A separate per-role
   network INI opt-in is required. Exposes no mission/engine authorization. */
void CoopNetworkSetJoeObserverConfigured(int enabled);
void CoopNetworkPublishHostJoe(uint64_t sample_ms,uint32_t load,uint32_t status);
int CoopNetworkStart(const wchar_t *log_path);
typedef struct {
    uint32_t ready, player_id, epoch, active, rtt_ms, received_states;
    float position[3];
    float heading;
    uint32_t heading_valid;
    uint32_t have_state, received_sequence, connection_generation;
    uint64_t session_id, state_received_ms, mailbox_published_ms;
    uint32_t world_authorized, world_generation;
    uint64_t world_observed_ms;
    uint32_t visual_only; /* Manual preview scope; never physical actor authority. */
} CoopRemoteSnapshot;
/* Pure receiver-local validity filter. Does not read a worker or call the game. */
int CoopRemoteSnapshotAt(const CoopRemoteSnapshot *source, uint64_t now, CoopRemoteSnapshot *out);
int CoopNetworkReadRemote(CoopRemoteSnapshot *out);
/* Actor application must use this stricter gate, not telemetry readiness. */
int CoopNetworkReadRemoteWorld(CoopRemoteSnapshot *out);
/* Separate manual fixed-scene agreement for visual-only models. This mode
   always refuses ReadRemoteWorld: it grants no physical actor/campaign authority. */
int CoopNetworkReadRemoteVisual(CoopRemoteSnapshot *out);
int CoopNetworkVisualMode(void);
void CoopNetworkPublishVisualScene(uint32_t loaded_epoch);
/* loaded_epoch must change for every actual load/rewind, even for the same
   digest. NULL immediately withdraws local loaded-world authority. No producer is
   enabled until a verified game-specific world identity is implemented. */
void CoopNetworkPublishWorld(uint32_t loaded_epoch, const unsigned char *verified_key);
void CoopNetworkPublish(uint32_t epoch, const float *position);
/* NULL heading means unknown; NULL position withdraws both position and facing. */
void CoopNetworkPublishPose(uint32_t epoch, const float *position, const float *heading);
void CoopNetworkStop(void);
#endif
