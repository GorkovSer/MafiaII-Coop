#ifndef COOP_MISSION_SEND_POLICY_H
#define COOP_MISSION_SEND_POLICY_H
#include "mission_outbox.h"

typedef struct { uint32_t retry_ms, max_blocked_ms; } CoopMissionSendConfig;
typedef enum {
    COOP_SEND_POLICY_INVALID=0, COOP_SEND_POLICY_RAN, COOP_SEND_POLICY_DEFERRED,
    COOP_SEND_POLICY_STALLED, COOP_SEND_POLICY_CLOCK, COOP_SEND_POLICY_HALTED,
    COOP_SEND_POLICY_REENTRANT
} CoopMissionSendPolicyStatus;
typedef struct {
    CoopMissionSendPolicyStatus status;
    CoopMissionSendStatus sender_status; /* INVALID if sender was not invoked. */
    uint64_t retry_at;
} CoopMissionSendDecision;
typedef struct {
    uint32_t configured, active, have_time, blocked, halted, retired_ticket;
    uint64_t last_now, blocked_at, retry_at;
    CoopMissionSendConfig config;
    CoopMissionSender *owner;
    CoopMissionOutbox *route;
} CoopMissionSendPolicy;

/* Optional DRAFT pacing, disabled until explicitly initialized with a config.
   No defaults endorsed for gameplay. retry_ms>0, max_blocked_ms>retry_ms.
   Single network owner; init only while quiescent. Use either this wrapper or
   raw SenderTick, never interleave direct sends with an active policy.
   now_ms is a receiver-local monotonic uint64 clock, not peer time/ENet uint32.
   No sleeps, timer threads, sockets, engine calls or state/peer ACK changes. */
int CoopMissionSendPolicyInit(CoopMissionSendPolicy *policy,const CoopMissionSendConfig *config);
CoopMissionSendDecision CoopMissionSendPolicyTick(CoopMissionSendPolicy *policy,
    CoopMissionSender *sender,CoopMissionOutbox *outbox,uint32_t current_ticket,
    const CoopMissionScope *current_scope,uint64_t now_ms,
    CoopMissionReliableSend send,void *context);
/* STALLED/CLOCK retires the current send gate. Caller must notify the game
   authorization owner; only a strictly newer verified ticket can recover.
   Other queued packets remain filtered by ticket. Overflow discards its old
   pending packet and ends that packet's blocked timer; this is NOT a global
   transport liveness guarantee. Check scope/freshness separately. */
#endif
