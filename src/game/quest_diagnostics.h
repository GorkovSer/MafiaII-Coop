#ifndef COOP_QUEST_DIAGNOSTICS_H
#define COOP_QUEST_DIAGNOSTICS_H
#include <wchar.h>
/* Private opt-in evidence only, below observer's pinned-image gate. No mission
   publication or retained engine pointers. Configuration requires an isolated
   profile. Start runs before callback registration; Event pins its first thread. */
int CoopQuestDiagnosticsStart(const wchar_t *log_path);
void CoopQuestDiagnosticsEvent(unsigned int event_id);
#endif
