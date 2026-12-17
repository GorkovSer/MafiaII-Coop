#ifndef COOP_RESTORE_EVIDENCE_H
#define COOP_RESTORE_EVIDENCE_H
#include <wchar.h>
#include <stdint.h>
/* Default-off x86 outer SAVE-service call observation. Caller must pin the
   complete EXE before Start. Original thiscall runs exactly once with the same
   this/ID; incoming/outgoing Win32 last-error and original AL are preserved.
   Entry/return timestamps bound a call only, not successful restoration, a
   causal host attempt, all-layers commit or physical-world authority.
   Serialized configuration ownership and quiescence are required for Start.
   Stop closes new captures; an already claimed one may finish. Never unload
   the DLL while wrappers may be in flight, including after slot restoration. */
int CoopRestoreEvidenceStart(const wchar_t *log_path);
void CoopRestoreEvidenceEvent(unsigned int event_id);
int CoopRestoreEvidenceStop(void);
/* Chain-only private inputs. Validated SAVE callback and raw loaded player
   tick respectively; neither is a network/authority decision. */
void CoopRestoreEvidenceRead(uint32_t id,int result);
void CoopRestoreEvidencePlayer(uint32_t guid,uint64_t now);
#endif
