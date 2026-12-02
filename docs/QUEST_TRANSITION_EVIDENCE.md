# Read-only objective transition evidence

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
