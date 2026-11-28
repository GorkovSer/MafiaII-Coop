#ifndef COOP_MISSION_OUTBOX_H
#define COOP_MISSION_OUTBOX_H
#include "mission_inbox.h"

/* Reuses the SPSC inbox storage with opposite endpoint roles. Game-thread is
   the sole producer; network-thread is the sole consumer. Initialize before
   threads start and never reset ring indices during a checkpoint change. */
typedef struct { uint32_t local_role; CoopMissionInbox queue; } CoopMissionOutbox;
typedef struct {
    uint32_t active, authorization_ticket, have_scope, have_pending, ticket_floor;
    CoopMissionOutbox *owner;
    CoopMissionScope scope;
    CoopMissionEnvelope pending;
} CoopMissionSender;
typedef enum {
    COOP_SEND_INVALID=0, COOP_SEND_IDLE, COOP_SEND_QUEUED, COOP_SEND_BLOCKED,
    COOP_SEND_STALE, COOP_SEND_OVERFLOW, COOP_SEND_WAIT_SCOPE,
    COOP_SEND_WAIT_TRANSPORT, COOP_SEND_REENTRANT
} CoopMissionSendStatus;
/* Future negotiated RELIABLE transport callback: copy packet+ticket before
   returning 1; 0 means busy. No state mutations, ACK claims or reentry.
   Existing protocol3/64-byte dispatcher MUST NOT receive these packets. */
typedef int (*CoopMissionReliableSend)(void *context,uint32_t authorization_ticket,
    const unsigned char *bytes,size_t length);

void CoopMissionOutboxInit(CoopMissionOutbox *outbox,uint32_t local_role);
void CoopMissionSenderInit(CoopMissionSender *sender);
/* Signature matches CoopMissionSink. A failed/full enqueue retains the pump's
   response; host pump changes it to a full baseline rather than lose a delta. */
int CoopMissionOutboxSink(void *context,uint32_t authorization_ticket,
    const unsigned char *bytes,size_t length);
/* Network-thread owner only; sender remains tied to its first outbox until
   re-init. Objects must not move while in use; no input/output aliases.
   At most one send callback and eight stale skips
   per tick. Retains its own packet on BLOCKED; overflow/gate changes discard
   it. CURRENT scope/ticket must be revalidated at EACH retry by the caller.
   Gate closure/scope changes need a new monotonic ticket; floor never wraps.
   QUEUED means reliable enqueue only; delivery is tracked separately by ACK. */
CoopMissionSendStatus CoopMissionSenderTick(CoopMissionSender *sender,
    CoopMissionOutbox *outbox,uint32_t current_ticket,
    const CoopMissionScope *current_scope,CoopMissionReliableSend send,void *context);
#endif
