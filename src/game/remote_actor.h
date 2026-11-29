#ifndef COOP_REMOTE_ACTOR_H
#define COOP_REMOTE_ACTOR_H
#include "../net/game_bridge.h"
#include "../net/remote_timeline.h"

/* Game-thread-only controller. Backend owns all engine references and must
   validate pinned image, registry identity, context and AI exclusion itself. */
typedef struct {
    /* Zero means no retained resources; nonzero transfers exactly one handle. */
    uint32_t (*create)(void *context, const float position[3]);
    int (*position)(void *context, uint32_t handle, float out[3]);
    /* Failure does not prove no engine effect: controller requests stop before
       retiring even when a submission failed after a previous standing state. */
    int (*move)(void *context, uint32_t handle, const float velocity_xy[2]);
    int (*stop)(void *context, uint32_t handle); /* Success confirms physical stop. */
    int (*begin_remove)(void *context, uint32_t handle);
    int (*removed)(void *context, uint32_t handle); /* registry absence, not queued release */
    /* Needed when the current snapshot supplies visual XY heading in radians.
       Unknown facing holds the existing direction; it is not guessed from speed. */
    int (*face)(void *context, uint32_t handle, float heading);
} CoopRemoteActorOps;
typedef enum {
    COOP_ACTOR_DISABLED, COOP_ACTOR_WAIT_WORLD, COOP_ACTOR_CREATING,
    COOP_ACTOR_MOVING, COOP_ACTOR_STANDING, COOP_ACTOR_REMOVING,
    COOP_ACTOR_BACKEND_REFUSED, COOP_ACTOR_TOO_FAR
} CoopRemoteActorStatus;
typedef struct {
    CoopRemoteActorOps ops;
    void *context;
    uint32_t handle, retiring, stopped, removal_started;
    uint64_t session, retry_after;
    uint32_t connection, generation, epoch, player;
    CoopRemoteActorStatus status;
    CoopRemoteTimeline timeline;
    unsigned int smoothing_enabled;
    unsigned int busy, invalidated, withdrawal_pending;
} CoopRemoteActor;
void CoopRemoteActorInit(CoopRemoteActor *actor, const CoopRemoteActorOps *ops, void *context);
/* Configure before actor creation only. Off by default pending acceptance. */
int CoopRemoteActorEnableSmoothing(CoopRemoteActor *actor, int enabled);
/* Opt-in fixed/adaptive policy before actor creation only. Invalid config or
   an owned/retiring handle or callback in progress leaves all state unchanged.
   Enabling/disabling smoothing and stream withdrawal retain the selected
   local configuration. */
int CoopRemoteActorConfigureSmoothing(CoopRemoteActor *actor, const CoopTimelineConfig *config);
/* NULL/expired/unagreed remote retires the owned actor. Repeat while removal
   is pending, including in menus. Never reset a live controller to discard it.
   Supply a CURRENT receiver copy and a clock sampled after that copy. Invalid
   candidates retire the model without clearing accepted-packet identity.
   Recursive Tick from a backend callback dispatches no operations and returns
   BACKEND_REFUSED. The outer tick cancels further application and retires any
   acquired handle; explicit recursive withdrawal also ends stream identity.
   This is a same-thread reentry barrier, not cross-thread synchronization.
   Never Init/reset a live controller from a callback. */
CoopRemoteActorStatus CoopRemoteActorTick(CoopRemoteActor *actor,
    const CoopRemoteSnapshot *remote, uint64_t now_ms);
#endif
