# Outer SAVE-service observation

2026-12-05; diagnostic code for issue36. Game acceptance is pending at this
checkpoint. This does not enable mission publication or guest apply.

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

No Mafia launched with the new observer yet. The common preview remains the
accepted-source177d814 package; do not replace it with this diagnostic runtime
or claim a new paired acceptance. Next isolated batch: checksum failure before
load, exact disposable-save restoration, normal Continue, explicit Stop, then
normal reload/exit. Compare backend calls, outer intervals and owner events;
record refusals and preserve original profile. Never use the observer's result
as readiness/authority without a separately verified contract.
