#include "remote_actor.h"
#include <math.h>
#include <string.h>

static int position_valid(const float p[3]) {
    for (unsigned int i = 0; i < 3; ++i)
        if (!isfinite(p[i]) || fabsf(p[i]) >= 1000000.0f) return 0;
    return 1;
}
static int enabled(const CoopRemoteActor *a) {
    return a->ops.create && a->ops.position && a->ops.move && a->ops.stop &&
        a->ops.begin_remove && a->ops.removed;
}
void CoopRemoteActorInit(CoopRemoteActor *a, const CoopRemoteActorOps *ops, void *context) {
    memset(a, 0, sizeof(*a));
    if (ops) a->ops = *ops;
    a->context = context; a->status = COOP_ACTOR_DISABLED;
}
static CoopRemoteActorStatus retire(CoopRemoteActor *a) {
    a->retiring = 1;
    if (!a->stopped) {
        if (!a->ops.stop(a->context, a->handle)) return a->status = COOP_ACTOR_BACKEND_REFUSED;
        a->stopped = 1;
    }
    if (!a->removal_started) {
        if (!a->ops.begin_remove(a->context, a->handle)) return a->status = COOP_ACTOR_BACKEND_REFUSED;
        a->removal_started = 1;
    }
    if (!a->ops.removed(a->context, a->handle)) return a->status = COOP_ACTOR_REMOVING;
    a->handle = a->retiring = a->stopped = a->removal_started = 0;
    return a->status = COOP_ACTOR_WAIT_WORLD;
}
int CoopRemoteActorEnableSmoothing(CoopRemoteActor *a, int enable) {
    if (!a || a->busy || a->handle || a->retiring) return 0;
    if (a->smoothing_enabled == (unsigned int)(enable != 0)) return 1;
    CoopRemoteTimelineReset(&a->timeline);
    a->smoothing_enabled = enable != 0;
    return 1;
}
int CoopRemoteActorConfigureSmoothing(CoopRemoteActor *a, const CoopTimelineConfig *config) {
    if (!a || a->busy || a->handle || a->retiring) return 0;
    if (!CoopRemoteTimelineConfigure(&a->timeline,config)) return 0;
    a->smoothing_enabled=1;
    return 1;
}
static CoopRemoteActorStatus tick(CoopRemoteActor *a, const CoopRemoteSnapshot *remote, uint64_t now) {
    if (!enabled(a)) return a->status = COOP_ACTOR_DISABLED;
    CoopRemoteSnapshot s;
    int authorized = CoopRemoteSnapshotAt(remote, now, &s) && s.active && s.world_authorized && !s.visual_only;
    int changed = authorized && (s.session_id != a->session || s.connection_generation != a->connection ||
        s.world_generation != a->generation || s.epoch != a->epoch || s.player_id != a->player);
    /* Receiver withdrawal ends packet identity, not local policy/diagnostics.
       A changed scope is handled by TimelineAt after old ownership is retired.
       Do not repeatedly wipe warm-up while create() is retrying without a handle. */
    if (!authorized) {
        if (!remote || !remote->ready || !remote->active ||
            !remote->world_authorized || remote->visual_only) {
            CoopRemoteTimelineWithdraw(&a->timeline);
        } else {
            /* An invalid/expired physical candidate still retires the actor,
               but must not erase the last accepted sequence/clock guard. */
            CoopRemoteFrame refused;
            (void)CoopRemoteTimelineAt(&a->timeline,remote,now,&refused);
        }
    }
    if (a->handle && (a->retiring || !authorized || changed)) return retire(a);
    if (!authorized) return a->status = COOP_ACTOR_WAIT_WORLD;
    float target[3]; memcpy(target, s.position, sizeof(target));
    float heading=s.heading;
    uint32_t heading_valid=s.heading_valid;
    if (a->smoothing_enabled) {
        CoopRemoteFrame frame;
        if (!CoopRemoteTimelineAt(&a->timeline, &s, now, &frame)) {
            if (a->handle) return retire(a);
            return a->status = COOP_ACTOR_WAIT_WORLD;
        }
        memcpy(target, frame.position, sizeof(target));
        heading=frame.heading; heading_valid=frame.heading_valid;
    }
    if (!a->handle) {
        if (now < a->retry_after) return a->status = COOP_ACTOR_CREATING;
        a->retry_after = now > UINT64_MAX - 500 ? UINT64_MAX : now + 500;
        uint32_t handle = a->ops.create(a->context, target);
        if (!handle)
            return a->status = COOP_ACTOR_BACKEND_REFUSED;
        a->handle = handle; a->session = s.session_id; a->connection = s.connection_generation;
        a->generation = s.world_generation; a->epoch = s.epoch; a->player = s.player_id;
        a->stopped = a->removal_started = a->retiring = 0;
        return a->status = COOP_ACTOR_CREATING; /* Do not move during creation. */
    }
    float p[3];
    if (!a->ops.position(a->context, a->handle, p) || !position_valid(p)) return retire(a);
    if (a->invalidated) return retire(a);
    float dx = target[0] - p[0], dy = target[1] - p[1];
    float distance = sqrtf(dx*dx + dy*dy);
    float raw_dx=s.position[0]-p[0], raw_dy=s.position[1]-p[1];
    /* No implicit teleport, vertical warp or unbounded catch-up through walls.
       These policy limits require real-game tuning; velocities use world
       coordinate units per second, not a native MoveDir mode byte. */
    if (distance > 20.0f || fabsf(target[2] - p[2]) > 3.0f ||
        raw_dx*raw_dx+raw_dy*raw_dy > 400.0f || fabsf(s.position[2]-p[2]) > 3.0f) {
        if (!a->stopped) {
            if (!a->ops.stop(a->context, a->handle)) {
                a->retiring = 1; return a->status = COOP_ACTOR_BACKEND_REFUSED;
            }
            a->stopped = 1;
        }
        return a->status = COOP_ACTOR_TOO_FAR;
    }
    /* Smoothing changes presentation only; authority and raw distance guards
       continue to use s, including the checks immediately above. */
    if (heading_valid && (!a->ops.face || !a->ops.face(a->context, a->handle, heading)))
        return retire(a);
    if (a->invalidated) return retire(a);
    if (distance <= (a->stopped ? 0.20f : 0.10f)) {
        if (!a->stopped && !a->ops.stop(a->context, a->handle)) {
            a->retiring = 1; return a->status = COOP_ACTOR_BACKEND_REFUSED;
        }
        a->stopped = 1; return a->status = COOP_ACTOR_STANDING;
    }
    float speed = fminf(4.0f, distance * 4.0f);
    float velocity[2] = {dx / distance * speed, dy / distance * speed};
    /* A failed submission can still have reached the engine. The old stopped
       acknowledgement predates this attempt and cannot authorize removal.
       retire() must confirm stop again, including after a standing->move error. */
    a->stopped = 0;
    if (!a->ops.move(a->context, a->handle, velocity)) return retire(a);
    return a->status = COOP_ACTOR_MOVING;
}
CoopRemoteActorStatus CoopRemoteActorTick(CoopRemoteActor *a, const CoopRemoteSnapshot *remote, uint64_t now) {
    if (!a) return COOP_ACTOR_DISABLED;
    if (a->busy) {
        a->invalidated=1;
        if (!remote || !remote->ready || !remote->active ||
            !remote->world_authorized || remote->visual_only) a->withdrawal_pending=1;
        return COOP_ACTOR_BACKEND_REFUSED;
    }
    a->busy=1; a->invalidated=a->withdrawal_pending=0;
    CoopRemoteActorStatus result=tick(a,remote,now);
    if (a->invalidated) {
        /* create()/move() can reenter before returning their acquired handle
           or reporting a submission. Keep ownership and close it once instead
           of accepting the outer snapshot after nested withdrawal/invalidation. */
        if (a->handle && !a->retiring) result=retire(a);
        if (a->withdrawal_pending) CoopRemoteTimelineWithdraw(&a->timeline);
        else CoopRemoteTimelineReset(&a->timeline);
        if (!a->handle) result=a->status=COOP_ACTOR_WAIT_WORLD;
    }
    a->invalidated=a->withdrawal_pending=0; a->busy=0;
    return result;
}
