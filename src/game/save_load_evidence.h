#ifndef COOP_SAVE_LOAD_EVIDENCE_H
#define COOP_SAVE_LOAD_EVIDENCE_H
#include <wchar.h>
/* Opt-in pinned-image virtual-call observation. Caller must establish the full
   EXE gate before Start. Default does not patch anything. Original thiscall
   always runs; no save/quest setters. A return value is not world readiness.
   Start requires quiescence of prior wrappers; configuration ownership must
   be serialized. Stop closes new claims without waiting for an already claimed
   capture, which may finish. No DLL unload while calls may be in flight.
   Event only records callback-thread association. */
int CoopSaveLoadEvidenceStart(const wchar_t *log_path);
void CoopSaveLoadEvidenceEvent(unsigned int event_id);
int CoopSaveLoadEvidenceStop(void);
#endif
