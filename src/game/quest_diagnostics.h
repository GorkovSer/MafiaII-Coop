#ifndef COOP_QUEST_DIAGNOSTICS_H
#define COOP_QUEST_DIAGNOSTICS_H
#include <wchar.h>
#include <stdint.h>
/* Private opt-in evidence only, below observer's pinned-image gate. No mission
   publication or retained engine pointers. Configuration requires an isolated
   profile. Start runs before callback registration; Event pins its first thread. */
int CoopQuestDiagnosticsStart(const wchar_t *log_path);
/* Latched once before worker/thread startup; never enables a sampler itself. */
int CoopQuestDiagnosticsJoeConfigured(void);
void CoopQuestDiagnosticsEvent(unsigned int event_id);
typedef struct {
    int owner, gap, sampled, last, state; /* state=-1 when a sampled history was ambiguous. */
    uint32_t index; /* local bounded row number, not an engine or mission identity */
    uint64_t ms;
} CoopQuestJoeFrame;
/* Optional copied scalars only from THIS ordinary owner callback and key 2.
   Disabled/deferred/exhausted or foreign-owner callbacks never return a frame. */
void CoopQuestDiagnosticsFrame(unsigned int event_id,CoopQuestJoeFrame *out);
/* Only queried by the registered, sampled owner. An intervening foreign
   lifecycle invalidates this entire local read; no game state is accessed. */
int CoopQuestDiagnosticsTakeGap(void);
#endif
