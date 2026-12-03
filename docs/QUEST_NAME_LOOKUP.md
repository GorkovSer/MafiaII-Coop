# Objective name conversion and snapshot lookup

2026-12-02, same working branch/PR32. Static analysis on the whole-SHA-pinned
EXE traced SetName0xa22900 ->0x181d0d0 ->0x181cf10. The conversion stores the
returned EAX/EDX pair at child+0x18/+0x1c, already covered by the prior reader.

- Null/empty string returns numeric zero.
- First byte1..9 and a complete unsigned decimal within uint64 use its value.
  The native threshold is UINT64_MAX/10 and final digit5 at equality.
- Leading zero, nondecimal content or overflow falls back to the whole-string
  FNV-1-64 hash: seed0xcbf29ce484222325, multiply0x100000001b3 THEN xor each
  unsigned byte. This is FNV-1, not FNV-1a.
- Numeric parsing calls a CRT class-mask4 predicate. The compiled default
  ASCII table was verified to mark exactly byte48..57. Runtime locale behavior
  and arbitrary non-ASCII strings were not reproduced or invoked.

The new quest_name.c/h helper implements only bounded ASCII (128-byte diagnostic
budget), refuses embedded NUL/non-ASCII/oversize input, clears failed output and
performs no game calls or memory reads/writes beyond caller-owned buffers.
FindObjectiveByAsciiName scans a consistent caller-owned snapshot from the end,
as the pinned native lookup does. It preserves raw state and allows repeated
names: removing the last entry from a snapshot can select an older finished
entry with the same token. This is not persistent instance identity or a
cross-load/physical checkpoint/authority proof.

Five independent pairs captured in earlier real C/Python observations match
ASCII literals including the leading zero; the duplicate goToJoe pair selects
slot5 in the six-child fixture, while the decimal text ID without that leading
zero does not match. O0/O2/Werror fixtures cover these pairs, numeric boundaries,
overflow/hash fallback, zero/invalid bytes, size bounds, reverse duplicates,
unknown raw states, slot/count consistency and output clearing. New exact-byte
fingerprints and the default ASCII class table pass audit_story_identity.py.

External coop_questcheck now optionally accepts ASCII_OBJECTIVE_NAME after its
existing PID/creation/key arguments and reports name_query_matched/slot (null
if absent). No query leaves its JSON unchanged. Invalid/empty/non-ASCII names
refuse before process access; the existing full image/creation/read-only guards
remain. Updated tool compiled and argument/foreign-image refusals passed.
No new live native lookup/setter or gameplay completion was tested.

Build-probe builds the new fixture/tool dependency; test-probe runs the fixture.
Manual tool build adds src/game/quest_name.c to the previously documented source
list. Complete current integration build/suite is pending after this source stage.
Next: use named observation with a verified checkpoint/attempt and a naturally
completed goal; do not replace host-issued goal IDs with names/hashes/slots.
## Named owner-thread diagnostics (2026-12-03)

Optional start-probe -QuestObservationName 0251010003 requires an explicit
QuestObservationKey and isolated Observer profile. The identifier whitelist
allows 1..128 ASCII letters/digits or _ . : -; the INI reader additionally
refuses oversize/non-ASCII values. Without this option existing logs are unchanged.
A quest_named row records either the last matching child in that same snapshot
or a cleared miss. No engine lookup is called and no mission authority is issued.
quest_event_audit validates each optional row against its complete child group,
rejecting duplicates, orphans, failed-status matches and mismatched payloads.
Focused O0/O2 diagnostics fixtures and ten audit test groups passed. Full current
integration and live named-observation acceptance remain pending.

## Integrated acceptance 2026-12-03

Runtime source46f69b3: full pinned i686/Werror build, test-probe and network
fixtures PASS. Full Python suite72 PASS, including ten quest audit groups and
the newly fetched PR33 relay evidence checks.
One isolated real game session20261203-003036-799, private preview on DISPLAY2,
window1280x720; ready mute watchdog preceded process creation, audio session
muted. Two guarded Escape presses skipped intros; native story menu entry
loaded the supplied alley, confirmed visually with Vito/HUD.
72 complete owner samples,42 OBSERVED. Exact query0251010003 selected slot5
(current raw state0) rather than old finished slot3. External guarded C query
matched that result. Query251010003 and absent both refused a match. Pause and
resume were exercised before normal exit1594ms; child/launcher exits0 and
original_profile_changed_files0. No peer/model was created in this observer run.
No natural goal completion, atomicity, checkpoint identity or campaign apply
is established by this read-only smoke. Raw reports remain private.

## Evidence-checker hardening

Two additional negative tests reproduced false acceptance: selecting an earlier
duplicate with otherwise matching child payload, and omitting named rows from
part of an otherwise configured log. The checker now requires the last matching
name pair and all-or-none named rows for the immutable per-launch query.
Twelve audit tests pass after the fix; the captured72-group private log still
passes with42 matches. A log with every named row removed is indistinguishable
from a legacy unconfigured log; named_samples makes that absence explicit.
Launch-option refusal tests pass in PS7 and native PS5.1 without opening a game
or reading an executable. Native INI boundary tests128/129/259 bytes pass O0/O2.
