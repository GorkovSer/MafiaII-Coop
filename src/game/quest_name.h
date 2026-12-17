#ifndef COOP_QUEST_NAME_H
#define COOP_QUEST_NAME_H
#include "quest_observation.h"
#define COOP_QUEST_NAME_BYTES 128u
typedef enum {
    COOP_QUEST_NAME_INVALID=0,COOP_QUEST_NAME_EMPTY,
    COOP_QUEST_NAME_NUMBER,COOP_QUEST_NAME_FNV1
} CoopQuestNameKind;
/* Bounded ASCII subset of the pinned name conversion, not locale-dependent
   arbitrary string support. Explicit bytes exclude NUL; empty/null+0 maps to
   zero. First byte1..9 plus an in-range decimal string uses numeric64; other
   nonempty ASCII uses FNV-1 (multiply THEN xor), including leading zero and
   decimal overflow. Zeroes both output words on refusal. No game calls. */
CoopQuestNameKind CoopQuestNameFromAscii(const char *text,size_t length,uint32_t words[2]);
/* Read only this caller-owned snapshot, scan from its end like native lookup.
   Duplicate names are allowed. Nonempty query required; all slots/count must
   be consistent. Output is separate storage and cleared on refusal/not found.
   Returned slot/text/name/state do NOT establish cross-load instance identity,
   freshness, physical checkpoint agreement or permission to apply an effect. */
int CoopQuestFindObjectiveByAsciiName(const CoopQuestObservation *snapshot,
    const char *text,size_t length,CoopObjectiveObservation *out);
/* Exact local six-child control shape, not an instance or write grant. */
int CoopQuestJoeControlHistory(const CoopQuestObservation *snapshot);
#endif
