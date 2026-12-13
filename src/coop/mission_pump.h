#ifndef COOP_MISSION_PUMP_H
#define COOP_MISSION_PUMP_H
#include "mission_inbox.h"
#include "mission_replica.h"

/* Copy-only sink for a future bounded game->network queue. Return 1 only if
   the bytes AND authorization ticket have been copied/accepted, 0 if busy.
   No engine calls, no direct ENet calls, no pump/state mutation or reentry.
   Acceptance means queued, NEVER peer ACK or application to the game. */
typedef int (*CoopMissionSink)(void *context,uint32_t authorization_ticket,
    const unsigned char *bytes,size_t length);
typedef enum {
    COOP_PUMP_INVALID=0, COOP_PUMP_IDLE, COOP_PUMP_PROGRESS,
    COOP_PUMP_BACKPRESSURE, COOP_PUMP_WAIT_SCOPE, COOP_PUMP_WAIT_TRANSPORT,
    COOP_PUMP_REENTRANT
} CoopMissionPumpStatus;
typedef struct {
    uint32_t active, authorization_ticket, have_scope, ticket_floor;
    CoopMissionState *owner;
    CoopMissionScope scope;
    CoopMissionResponse pending;
    uint32_t have_request_scope;
    uint64_t request_floor;
    CoopMissionScope request_scope;
} CoopMissionPump;
typedef struct {
    CoopMissionPumpStatus status;
    uint32_t consumed, stale, rejected, overflows, responses_queued;
} CoopMissionPumpReport;

/* Single game-thread owner only. No game calls, clocks, allocation or waits.
   Init once before use; the first state owner remains fixed until re-init.
   Inbox belongs to the same receiver role as state. Argument storage must not
   alias pump/state/queue storage; objects must not move while in use.
   Scope/ticket must be supplied from CURRENT verified authorization, not cached
   input metadata. A closed gate or changed scope needs a strictly NEW ticket;
   old ticket values cannot reopen it. Floor survives Withdraw, never wraps.
   Tick never invents a loaded checkpoint or binds state. On blocked outbound
   host sends, remaining receive budget still services authenticated ACK/resync
   controls and retains a host request-nonce floor for the full mission scope.
   Superseded logical retries cannot replace pending or already queued replies;
   equal-nonce retries remain valid. Transport-only closure retains that floor,
   changed full scope/physical withdrawal resets it. Host control bursts are
   consumed before encoding at most one reply per tick; the receive budget
   includes any controls drained after a blocked sink callback. No sink retry
   or progress mutation from those controls; guest receive ordering unchanged. */
void CoopMissionPumpInit(CoopMissionPump *pump);
CoopMissionPumpReport CoopMissionPumpTick(CoopMissionPump *pump,
    CoopMissionInbox *inbox,CoopMissionState *state,uint32_t current_ticket,
    const CoopMissionScope *current_scope,CoopMissionSink sink,void *context,
    uint32_t budget);
/* Host event adapter must call this after independently verifying the local
   game event. Coalesces unsent changes into a full authoritative snapshot. */
CoopMissionResult CoopMissionPumpSet(CoopMissionPump *pump,CoopMissionState *state,
    const CoopMissionScope *current_scope,const CoopMissionObjective *objective);
/* Atomic host event batch. Local adapter must independently authorize EVERY
   event and current physical scope. On success queue one full snapshot,
   preserving a pending resync baseline nonce. Any failure leaves state/pump
   byte-for-byte unchanged, including an unassigned owner. No sink is called. */
CoopMissionResult CoopMissionPumpSetBatch(CoopMissionPump *pump,CoopMissionState *state,
    const CoopMissionScope *current_scope,const CoopMissionObjective *objectives,uint32_t count);
/* Resolve an independently verified host objective once. Completion may
   activate a new objective in the same snapshot. Failure retains progress
   and cannot advance. expected_revision is captured with the host event,
   never inferred from a guest request or a local quest name. */
CoopMissionResult CoopMissionPumpResolve(CoopMissionPump *pump,CoopMissionState *state,
    const CoopMissionScope *scope,uint64_t expected_revision,uint32_t id,
    uint32_t outcome,const CoopMissionObjective *next);
int CoopMissionPumpRequest(CoopMissionPump *pump,CoopMissionState *guest);
/* Game-thread transport fault: retire all local tickets <= retired_ticket.
   Keeps host objectives, closes guest Ready, clears pending sends. Repeated
   notification is idempotent; an older fault cannot close a newer gate.
   Returns 1 only when a gate/floor was actually retired. */
int CoopMissionPumpRetire(CoopMissionPump *pump,CoopMissionState *state,uint32_t retired_ticket);
/* Physical world withdrawal, game-thread only. Transport loss alone does not
   erase a host's local journal: use ticket0 Tick to suspend sends instead. */
int CoopMissionPumpWithdraw(CoopMissionPump *pump,CoopMissionState *state);
#endif
