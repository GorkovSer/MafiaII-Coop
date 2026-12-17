#ifndef COOP_RESTORE_CHAIN_H
#define COOP_RESTORE_CHAIN_H
#include "quest_transition.h"

/* One pinned observer lifetime, one registered owner. All fields are PRIVATE
   diagnostics. The operation is a comparison token, never dereferenced from
   state, logged, or sent. No phase grants mission publication or guest apply. */
typedef enum {
    COOP_CHAIN_CLOSED, COOP_CHAIN_REQUESTED, COOP_CHAIN_READ, COOP_CHAIN_RESTORING,
    COOP_CHAIN_INIT, COOP_CHAIN_POSTLOAD, COOP_CHAIN_RETURNED, COOP_CHAIN_ACTIVE,
    COOP_CHAIN_FINISHED, COOP_CHAIN_FAILED
} CoopChainPhase;
typedef struct {
    CoopChainPhase phase;
    uint32_t generation, id, mode, operation, player;
    uint64_t returned, next_sample, terminal_from_ms;
    CoopQuestTransition transition;
    /* Retire local evidence, NOT a previously accepted journal result. A
       real close/load clears this reason even if the phase is already 0. */
    uint32_t terminal_paused;
} CoopRestoreChain;

/* Read current AND pending via the pinned owner before touching any operation.
   Recheck both fields after the operation. An address recycled in an invisible
   ABA cycle cannot be distinguished by this local observation. */
int CoopChainOperation(CoopQuestReadMemory read,void *context,
    uint32_t operation,uint32_t id,uint32_t mode);
void CoopChainClose(CoopRestoreChain *s);
void CoopChainRequest(CoopRestoreChain *s,uint32_t id,uint32_t mode,uint32_t operation);
void CoopChainRead(CoopRestoreChain *s,uint32_t id,int result);
void CoopChainOuter(CoopRestoreChain *s,uint32_t id);
void CoopChainEvent(CoopRestoreChain *s,unsigned event);
void CoopChainReturn(CoopRestoreChain *s,uint32_t id,unsigned result,uint64_t now);
void CoopChainSample(CoopRestoreChain *s,uint64_t now,uint32_t player,
    uint32_t chapter,uint32_t part,const CoopQuestObservation *quest);
/* An intact, recent local candidate, never authorization. A frozen terminal
   expires too. now_ms is the current owner observation clock. */
int CoopChainJoeFresh(const CoopRestoreChain *s,uint64_t now_ms);
#endif
