#ifndef COOP_QUEST_OBSERVATION_H
#define COOP_QUEST_OBSERVATION_H
#include <stddef.h>
#include <stdint.h>
#define COOP_QUEST_OBSERVATION_CHILDREN 32u
#define COOP_QUEST_OBSERVATION_PATH 128u
typedef int (*CoopQuestReadMemory)(void *context,uint32_t address,void *out,size_t size);
typedef enum {
    COOP_QUEST_OBSERVATION_UNAVAILABLE = 0,
    COOP_QUEST_OBSERVATION_LAYOUT,
    COOP_QUEST_OBSERVATION_BUDGET,
    COOP_QUEST_OBSERVATION_NOT_FOUND,
    COOP_QUEST_OBSERVATION_CHANGED,
    COOP_QUEST_OBSERVATION_OBSERVED
} CoopQuestObservationStatus;
typedef struct {
    uint32_t slot,text_id,state,name_words[2];
} CoopObjectiveObservation;
typedef struct {
    uint32_t key,kind,state,child_count;
    CoopObjectiveObservation children[COOP_QUEST_OBSERVATION_CHILDREN];
} CoopQuestObservation;
/* Candidate lookup for the pinned EXE layout, not an authority/apply adapter.
   Caller owns process-image validation and the read callback's lifetime. No
   engine calls, allocation, ownership acquisition, network publication or
   memory writes. Path membership is checked, not the entire map. Diagnostic
   budgets are not engine capacities. Visible reread changes fail with a zero
   output; rereads cannot prove atomicity/ABA or protect a live pointer. Text,
   name token, key and slot are NOT cross-client instance/checkpoint identities.
   States remain raw: parent and child enum meanings differ. All failures zero
   the complete output. Nothing is wired to the game/mission transport yet. */
CoopQuestObservationStatus CoopObserveQuest(CoopQuestReadMemory read,void *context,
    uint32_t key,CoopQuestObservation *out);
#endif
