# Read-only objective transition evidence

Current acceptance: nativebd046a9 session20261203-014353-058 captured a natural
owner-thread0->1 transition at sample34,500ms after active sample33. Exactly one
terminal candidate in1200 complete OBSERVED groups, normal exit/profile0.
See QUEST_GOAL_ACCEPTANCE.md. Canonical identity and mission apply remain closed.
The chronological stages below retain preceding failed/pending checkpoints.

2026-12-03, same working branch/PR32. quest_transition.c/h compares consecutive
caller-owned snapshots and emits candidate raw active0 -> finished1/failed2
changes for a bounded ASCII named query. Pinned enum evidence is recorded in
STORY_IDENTITY.md / audit_story_identity.py. No native setter or journal producer
is enabled, and this is not an authority or persistent-instance API.

A fresh/terminal attach is a baseline, never completion. Repeated terminal
samples emit no second event. Changed parent key/kind, child count, any ordered
child slot/text/name identity, selected slot, local observation series, clock
rewind/equality or an excessive gap yields at most a new baseline. Paused/menu/
loading samples, failed reads, missing query, unknown selected state, non-active
parent and malformed history reset the comparison with cleared evidence.
The first valid sample afterwards is another baseline. No completion is inferred
from removal of a goal or from a restored finished entry with the same name.

Caller must reset on lifecycle discontinuity and supply a nonzero local series
identifier; this identifier is NOT a verified checkpoint/attempt. Inputs, output
and tracker must not alias. Visible equality does not rule out ABA, same-slot
replacement or name collisions. Terminal->active regression begins a fresh
local comparison; a later raw transition is still only candidate evidence.
Do not map it to a second canonical event without independent instance proof.

The component is intentionally not linked into observer/mission transport yet.
It will support collecting a natural completion trace before establishing the
physical checkpoint/attempt producer and host-issued objective mapping.

Focused fixture compiled and passed O0/O2 with warnings-as-errors; Clang static
analysis passed. Covers terminal restoration, duplicate names, append/reorder/
identity changes, inclusive gap boundary, uint64 end/rewind, five reader failures,
clock/series breaks, pause, raw unknown state, absence and output clearing.
Full pinned runtime/Werror build and test-probe passed on9180633. The component
is included only as a fixture, not an observer/transport runtime dependency.
Private replay of72 validated samples from session20261203-003036-799 through
the production C filter yields0 candidate terminal events and2 baselines.
That is offline replay of real observations, not a game-owner invocation or
natural-completion acceptance. No new game transition or campaign acceptance.

## Opt-in owner diagnostic integration

Subsequent source stage connects the filter ONLY to existing named private
quest diagnostics. No name query means no transition rows or filter sampling.
Start initializes a1000ms comparison budget. Pause/load/menu/unknown callbacks reset local comparison before cadence
checks, so an unlogged pause/load also breaks continuity. Known tick-always5
and render7 callbacks interleaved with tick3 do not reset the comparison. Only event3 samples may compare; event4/22 rows retain read-only
raw evidence but cannot infer transitions. This is still no journal/game apply.

Each optional quest_transition row is grouped by sample. Non-event payload is
zero; event candidates include adjacent observed times, slot and raw states.
The checker requires coherent all-or-none rows with named observations, complete
child history and active ordinary callbacks; candidates must agree with the
preceding complete raw sample, selected last duplicate, state and timestamps.
Unknown states, invalid kinds, changed history, gaps, wrong source/target and
orphan/duplicate rows refuse. Old logs with no transition rows remain readable.
No static log checker proves unrecorded lifecycle continuity or physical identity.

Integrated owner fixture O0/O2 PASS: active->finished, repeat terminal, unlogged
pause and unlogged load retire comparison. Sixteen Python audit groups PASS.
A new full runtime build and actual named game smoke remain pending for this
integration; previous runtime/real-game results do not include it.

First actual owner integration session20261203-010221-673 (nativee846166):
66 complete groups,33 observed, zero terminal candidates; raw old finished then
new active duplicate history preserved; pause/resume, exit1562ms and exits0/
profile0. However28 ordinary samples ALL returned BASELINE, none UNCHANGED:
tick-always/render callbacks were resetting on each frame. This run FAILED
continuity acceptance; zero false completion alone is insufficient.
An interleaved5/7 regression reproduced FAIL. Excluding only these known routine
callbacks passes O0/O2 while cadence-hidden pause/load resets still pass.
A fresh full build and corrected owner game smoke remain pending.

Corrected owner smoke20261203-010527-829, native143f705: full pinned runtime
build/test-probe PASS.50 complete groups/29 observed;27 RESET,2 BASELINE,
21 UNCHANGED,0 terminal candidates. Ordinary comparisons now persist; pause/
resume starts a new baseline. Old restored/new active same-name history produces
no inferred completion. Windowed DISPLAY2, ready mute watcher, isolated alley
visually confirmed; normal exit1579ms, child/launcher0/profile changes0.
No peer/models in this run. This accepts comparison plumbing and refusal, not
a naturally completed goal or canonical checkpoint/instance identity. Full
Python78 tests PASS; actual terminal transition still pending.

## Bounded longer acceptance capture

start-probe -QuestObservationSamples 1200 explicitly extends an isolated quest
observation to at most1200 samples at500ms (roughly10min). Default remains240.
Requires QuestObservationKey; that key still requires Observer plus an isolated
profile. No new GUI option or ordinary-game diagnostic sampling. Range1..1200
permits short budget-exhaustion tests. Native INI sample_limit uses strict bounded
decimal parsing, refuses zero/signs/overflow/junk and never rearms automatically.
Only nondefault limits emit quest_budget samples=N interval_ms=500 before the
first sample. The complete-group auditor validates early/unique budget metadata,
per-sample ceiling and the exact terminal budget marker. Legacy logs stay240;
the existing8MiB input limit remains in force.

Focused C owner tests O0/O2 PASS for malformed configuration and a two-sample
stop with no further memory reads. Python auditor18 groups PASS, including
limits1/2/1200, missing final marker, late/duplicate headers and overflow. Launch
parameter refusal tests PASS in PS7/nativePS5.1 before game/file access. Full
current build and long-window real-game acceptance are pending at this stage.

Explicit budget runtime85364df full build/test-probe and Python80 PASS. Actual
session20261203-011219-643 produced1200 complete groups/1182 observed and stopped
exactly at budget. Natural completion occurred later and was captured ONLY by
external C reads; see QUEST_GOAL_ACCEPTANCE.md. Owner terminal acceptance remains
pending. Normal exit1062ms, child/launcher0/profile0; no peer/models.

## One-shot deferred capture

QuestObservationDeferred additionally requires QuestObservationKey and therefore
the isolated Observer profile. Native INI deferred accepts only0/1, default0.
When1, the owner waits for an operator-created EMPTY quest-observe.arm file next
to its own quest-observe.ini. It checks only on the existing500ms cadence and
performs NO quest candidate reads while waiting. Nonempty/unreadable/directory
markers do not arm. The first valid empty marker latches capture once, starts a
fresh comparison baseline and uses the normal bounded sample budget. Removing
or replacing the marker cannot rearm an exhausted/stopped capture. Default
launches never open a marker. The marker is private diagnostic input, not game
control, checkpoint agreement or permission to publish/apply a mission event.

For an explicitly owned current session after reaching the target normally:

```powershell
New-Item -ItemType File -Path (Join-Path $SessionDirectory 'quest-observe.arm')
```

Use a fresh session directory; do not overwrite a pre-existing marker. No engine
state is written, no native function is called, and scripts/config are not hot
reloaded into the game. Opt-in owner polling is already part of the candidate.
Focused O0/O2 tests PASS: no pre-arm reads, nonempty marker refusal, latched
capture after marker removal, exact budget stop/no rearm. Launch prerequisite
checks PS7/nativePS5.1 PASS. Nativebd046a9 full pinned runtime build/test-probe PASS. Actual deferred
arming/goal acceptance remains pending; startup has emitted no quest samples
while the operator is still navigating. No completed game verdict for that run
is claimed yet.

Owner repeat20261203-012743-522 on the preceding runtime again exhausted1200
groups (1177observed) before reaching the goal; normal exit1594ms, child/launcher0
and profile0. Natural owner completion is still pending. This motivates deferred
operator arming rather than pretending an exhausted trace captured the event.

## Long mixed-log scanner

The CLI now uses audit_stream: max64MiB complete source scan, max4096 bytes per
line and the existing8MiB selected quest-evidence cap. It UTF-8-validates all
source lines and hashes every byte, retains every known quest prefix (including
malformed rows) and delegates complete-group/transition validation to audit().
Bounds/encoding/group failures produce no new report; exclusive output creation
is unchanged. Read-time EOF/hash does not prove an atomic file or world identity.
Pure audit(text) retains its8MiB text-input contract for existing callers.
Reproduction: old whole-input audit refuses the valid long-telemetry fixture;
streaming succeeds with one complete group and exact full-source hash. New tests
cover independent source/quest bounds, exact/overlong line boundaries, malformed
row preservation, invalid unrelated UTF-8, BOM and empty input.23 auditor groups
and full85 Python tests PASS; no native rebuild needed for the Python change.
