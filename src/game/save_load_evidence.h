#ifndef COOP_SAVE_LOAD_EVIDENCE_H
#define COOP_SAVE_LOAD_EVIDENCE_H
#include <wchar.h>
/* Opt-in pinned-image virtual-call observation. Caller must establish the full
   EXE gate before Start. Default does not patch anything. Original thiscall
   always runs; no save/quest setters. A return value is not world readiness.
   Start/Stop require serialized configuration ownership; no DLL unload while
   calls may be in flight. Event only records callback-thread association. */
int CoopSaveLoadEvidenceStart(const wchar_t *log_path);
void CoopSaveLoadEvidenceEvent(unsigned int event_id);
int CoopSaveLoadEvidenceStop(void);
#endif
