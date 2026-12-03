#ifndef COOP_QUEST_TRANSITION_H
#define COOP_QUEST_TRANSITION_H
#include "quest_name.h"

typedef enum {
    COOP_QUEST_TRANSITION_RESET=0, COOP_QUEST_TRANSITION_BASELINE,
    COOP_QUEST_TRANSITION_UNCHANGED, COOP_QUEST_TRANSITION_FINISHED,
    COOP_QUEST_TRANSITION_FAILED
} CoopQuestTransitionResult;
typedef struct {
    uint32_t max_gap_ms, have_previous;
    uint64_t continuity, observed_ms;
    CoopQuestObservation previous;
    CoopObjectiveObservation selected;
} CoopQuestTransition;
typedef struct {
    CoopObjectiveObservation before, after;
    uint64_t before_ms, after_ms;
} CoopQuestTransitionEvidence;

/* Pure read-only evidence filter, NOT a journal producer or permission to apply.
   continuity is a caller-owned local observation series, never a physical-world
   identity. Caller changes it on any load/restart/owner-lifetime discontinuity.
   live_tick must be exactly1 only for uninterrupted ordinary game ticks;
   pause/menu/loading/unavailable reads reset the baseline. max_gap1..60000ms.
   A first terminal observation, changed child history, clock rewind/gap or
   regression establishes at most a new baseline; none means completion.
   Visible equality cannot rule out ABA, hash collision or same-slot replacement.
   All inputs/output/state are separate caller-owned storage. No engine pointers,
   game calls, network, allocation, canonical scope or instance identity. */
int CoopQuestTransitionInit(CoopQuestTransition *state,uint32_t max_gap_ms);
CoopQuestTransitionResult CoopQuestTransitionObserve(CoopQuestTransition *state,
    CoopQuestObservationStatus status,const CoopQuestObservation *snapshot,
    const char *name,size_t length,uint64_t now_ms,uint64_t continuity,
    int live_tick,CoopQuestTransitionEvidence *out);
#endif
