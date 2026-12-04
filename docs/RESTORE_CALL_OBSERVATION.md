# Outer SAVE-service observation

2026-12-05; diagnostic code for issue36. One isolated game observation batch
completed below. This does not enable mission publication or guest apply.

## Why and exact scope

GAME_MAIN_FIRST/event32 and Application/event33 run inside SAVE layer callbacks.
The new opt-in observer brackets the outer service method instead of assuming
those events are a completed transaction. Full EXE pinning remains mandatory.
The pinned table0x190c70c slot+0x10 targets0x11c59a0: x86 thiscall, original
this/save ID, AL return and ret4. Signature and normal return are byte-audited.
The original service has a documented failure/fallback path, so even AL1 is
NOT all-layers success or physical-world identity.

restore_evidence.c follows the existing SAVE-backend observer's ownership and
bounded-capture pattern, with a distinct slot/config/stop file. It records entry
and return tick values, original AL, owner-thread association and an ordinal.
It does not acquire engine objects, copy payloads, retry, suppress or modify
the original operation. Nested calls and same-millisecond timestamps can make
ordering ambiguous; the ordinal is not a host attempt token.

Both incoming and outgoing Win32 LastError are preserved even if the clock or
logging modifies them. The original always runs exactly once before capture
filtering. Default has no hook, logging or polling. Enabled capture requires an
isolated profile, original signature/slot and the current service owner. Limits
are8 by default, hard maximum16; all reports retain world/checkpoint proof0.

## Enable and Stop

Developer-only start-probe option RestoreObservation requires Observer and
TestProfileFrom, with networking, auto-Continue and other native test modes off.
It can be combined with SaveLoadObservation to compare backend versus outer
calls. The ordinary GUI launcher does not enable either option.

The launcher creates a private restore-observe.ini beside the session log.
An empty restore-observe.stop requests closure on the registered owner's menu/
frame/pause cadence. Stop atomically closes captures and restores only our own
slot; it cannot overwrite another owner. A claimed capture may finish. Start
requires serialized configuration and no active wrappers. The DLL must remain
loaded until all wrappers have returned, even after restoring the slot.

## Completed checks

- Native x86 fixture O0/O2 PASS: original this/ID/AL unchanged,1000 repeated
  calls, incoming/outgoing LastError under a deliberately clobbering clock,
  entry/return timestamps, owner/profile/signature/foreign-slot guards,
  cross-thread association, capture limits and protected-page restoration.
- Stop before claim/after claim/inside the original call PASS. No late claim or
  rearming; Start refuses an in-flight wrapper. Empty-marker polling/owner/event
  restrictions and one-shot restoration PASS.
- Full pinned warnings-as-errors runtime build/provenance and test-probe PASS;
  additional final fixture-only boundary assertions passed O0/O2 afterward.
- Clang static analysis: no diagnostics. Full pinned EXE/hash audit PASS.
- Diagnostic option prerequisites refused before game/file access in PS7 and
  native Windows PowerShell5.1. Existing SAVE-backend observer remains passing.

## Actual failure/recovery/Stop/reload batch

Source e343efc (same tree as private package source673166b), session
20261205-021634-695. Windowed DISPLAY2, isolated approved control save, scoped
mute ready before launch, two guarded Escape presses. No peers/models.

1. Menu INIT catalogue recognized GAME_MAIN_FIRST at slot0. The catalogue still
   does not prove execution. Changed only the checksum word of this session's
   disposable sav1 after catalogue enumeration, preserving an exact backup.
2. Normal Continue displayed the native load-error dialog. Backend observation
   reported-3, no outer restore record or load32 appeared. Application cache was
   uninitialized and script progress missing. Cancelled with Escape. This shows
   that the outer observer alone does not cover failed input before restoration.
3. Restored the exact disposable file/hash, then normal Continue loaded the
   scene. Backend reported0; one outer call on the owner thread returned AL1
   over1172ms, containing the observed load32/load33 events. Scene confirmed.
   This is one successful observed path, not proof for all failure branches.
4. Empty stop markers restored both original slots, captured outer1/backend2.
   Normal task replay after Stop completed load_starts2/load_phase2; both scenes
   were confirmed and capture counts stayed1/2. No rearm or extra record.
5. Normal native quit1641ms, child_exit_code0, launcher_exit0,
   original_profile_changed_files0. Audio/worker errors empty. No force-close.

restore_call_audit.py validates bounded ASCII/canonical-decimal record grammar, ordinals/AL/timestamps,
capture budget and slot restoration, rejecting partial/unknown/missing evidence.
It allows a previously claimed record to finish after Stop and does not assume
concurrent/nested completion is entry order. The summary excludes raw IDs,
threads, timestamps and paths, and never claims process exit, world identity,
all-layers success or gameplay acceptance. Eight synthetic groups and this actual
log summary passed; complete Python results are recorded in the current handoff.
Final stricter numeric grammar passed the same8 groups and actual log summary;
unrelated unchanged suites were not repeated for this parser-only follow-up.
Raw logs/backups remain private.

The common preview remains source177d814; this dedicated diagnostic run is not a
new two-PC acceptance or release. Next bind an intended attempt to input before
the outer call, preserving failure-before-restore as a distinct outcome, then
verify post-return quest/world readiness. Never promote AL1, an event counter
or an observation ordinal into authority by itself. Issue36 remains open.
