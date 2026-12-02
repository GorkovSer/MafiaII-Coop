#ifndef COOP_MISSION_FENCE_H
#define COOP_MISSION_FENCE_H
#include "mission_pump.h"
#include "mission_send_policy.h"

/* One network publisher, read-only game consumer. Only the greatest retired
   local authorization ticket is needed: retiring N also invalidates all <N.
   Never reset/consume the watermark while either thread can access it.
   Ticket comes from LOCAL policy, never from peer bytes. Diagnostic fault
   reasons remain on the network thread; no torn ticket/reason pair exists. */
typedef struct { _Atomic(uint32_t) retired_ticket; } CoopMissionRetirementFence;
typedef struct { uint32_t last, exhausted; } CoopMissionAuthorizationTickets;
typedef struct {
    CoopMissionPumpReport work;
    uint32_t fence_floor, retired_ticket; /* Applied retirement, 0 if none. */
} CoopMissionFencedPumpReport;
void CoopMissionFenceInit(CoopMissionRetirementFence *fence);
int CoopMissionFencePublish(CoopMissionRetirementFence *fence,uint32_t retired_ticket);
uint32_t CoopMissionFenceRead(const CoopMissionRetirementFence *fence);
/* Game-owner local allocator, not checkpoint verification/peer negotiation.
   Merges the retired floor, never reuses/wraps a ticket. Init only for a new
   quiescent lifetime of all associated queues/gates. Network must not access
   this non-atomic allocator; only the shared fence is cross-thread storage. */
void CoopMissionTicketsInit(CoopMissionAuthorizationTickets *tickets);
uint32_t CoopMissionTicketsNext(CoopMissionAuthorizationTickets *tickets,
    const CoopMissionRetirementFence *fence);

/* Optional network-owner wrapper: policy STALLED/CLOCK/HALTED publishes the
   retired floor without touching game-thread state or calling engine code. */
CoopMissionSendDecision CoopMissionSendPolicyTickFenced(CoopMissionRetirementFence *fence,
    CoopMissionSendPolicy *policy,CoopMissionSender *sender,CoopMissionOutbox *outbox,
    uint32_t current_ticket,const CoopMissionScope *current_scope,uint64_t now_ms,
    CoopMissionReliableSend send,void *context);
/* Game-owner wrapper: checks the fence before and after the pure pump tick.
   Old faults cannot revoke a newer ticket; a fault published during a sink
   callback closes the model before this wrapper returns. Queued counts remain
   enqueue counts, never proof that an already-retired packet was delivered.
   Raw Tick APIs remain available but do not provide this cross-thread glue. */
CoopMissionFencedPumpReport CoopMissionPumpTickFenced(const CoopMissionRetirementFence *fence,
    CoopMissionPump *pump,CoopMissionInbox *inbox,CoopMissionState *state,
    uint32_t current_ticket,const CoopMissionScope *current_scope,
    CoopMissionSink sink,void *context,uint32_t budget);
#endif
