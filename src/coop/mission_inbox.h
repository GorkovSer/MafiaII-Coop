#ifndef COOP_MISSION_INBOX_H
#define COOP_MISSION_INBOX_H
#include <stdatomic.h>
#include "mission_wire.h"

#define COOP_MISSION_INBOX_CAPACITY 8u
typedef enum {
    COOP_INBOX_INVALID=0, COOP_INBOX_QUEUED, COOP_INBOX_FULL,
    COOP_INBOX_EMPTY, COOP_INBOX_PACKET, COOP_INBOX_STALE, COOP_INBOX_OVERFLOW
} CoopMissionInboxResult;
typedef struct {
    uint32_t authorization_ticket, sender_role;
    CoopMissionPacket packet;
} CoopMissionEnvelope;
typedef struct {
    _Atomic(uint32_t) head, tail, overflow;
    uint32_t receiver_role;
    CoopMissionEnvelope slots[COOP_MISSION_INBOX_CAPACITY];
} CoopMissionInbox;

/* Draft C11 SPSC queue: exactly one network producer and one game-thread
   consumer. Init only before either thread can access the queue. Do NOT reset
   indices on scene changes; use a fresh nonzero authorization_ticket instead.
   Tickets are local, monotonic and never reused during this queue's lifetime;
   they come from the authorization owner, NEVER from the received payload.
   On ticket exhaustion stop/recreate the owning session; never wrap to reuse.
   Input/output buffers must not alias each other or queue storage.
   No engine, sockets, allocation, blocking or cross-thread state mutation. */
void CoopMissionInboxInit(CoopMissionInbox *inbox,uint32_t receiver_role);
/* Consumer only; atomically consumes overflow and discards the observed prefix.
   Allows an owner pump to revoke guest Ready BEFORE retrying a pending ACK. */
int CoopMissionInboxTakeOverflow(CoopMissionInbox *inbox);
CoopMissionInboxResult CoopMissionInboxPush(CoopMissionInbox *inbox,
    uint32_t authenticated_sender_role,uint32_t authorization_ticket,
    const unsigned char *bytes,size_t length);
/* Consumer revalidates its CURRENT physical scope/ticket for every Pop.
   PACKET grants only permission to call the pure mission dispatcher, never an
   engine API. All other results zero out. OVERFLOW discards the observed queued
   prefix: guest must close mission Ready/request a full baseline; host must
   retry delivery, never invent guest ACK. FULL must never be silently ignored.
   Queue packets are not freshness proof; future transport needs timeout rules. */
CoopMissionInboxResult CoopMissionInboxPop(CoopMissionInbox *inbox,
    uint32_t current_authorization_ticket,const CoopMissionScope *current_scope,
    CoopMissionEnvelope *out);
#endif
