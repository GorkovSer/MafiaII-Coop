# DATA26 typed-record candidates

2026-12-03. This diagnostic does not identify a loaded checkpoint or publish
mission events. Full campaign readiness remains approximately20%.

## Why change the investigation target

The four-word DATA23 child from DATA_CHILD_CONTRACTS.md has pinned references to
alcohol fade-in/fade-out assets. Its constructor installs the observed table and
stores a parent pointer; its update subtracts frame delta from+0x4c and clamps
negative values to zero. Its writer serializes the same four words and flag as
the reader. This associates the child with visual effects, not mission identity;
its complete class semantics remain unassigned. Further idle/movement captures
of those fields are not a useful mission-development target.

DATA26 instead contains typed records. Its restore type6 arm looks up quest and
objective names and stores the returned objective pointer at entry+8. This is a
candidate link worth investigating; null/skipped lookup still does not prove
required quest state restored. Other record types are not identified as quests.

## Explicit bounded diagnostic

`--save-data-records --save-data-owners --save-layer-callbacks 5` adds a private
DATA26 catalogue. It is separate from `--save-data-state`; default, owner-only
and existing DATA23 state read coverage remain unchanged. CLI selection errors
are rejected before OpenProcess. No game calls, writes, allocation inside the
game or intrusive references are added.

The reader uses the enclosing catalogue's600-read/16KiB budget and closing
rereads. It accepts at most64 records, checks the sentinel, parent links, cycles,
node count and duplicate record pointers, reads entry kind/type at+0x1c/+0x20
and emits raw private candidates. This is a bounded graph walk, not serialized
execution order. The node word+0x0c is deliberately ignored, not exposed as an ID.
All failures clear the entire selected layer's rows, including owner evidence.
Other layers inspected separately are not an atomic transaction.

Current scalar extraction follows pinned restore stores: type2 raw bytes8/9,
type3 raw words8/c, type5 word10/byte14, type7 byte8, type6 objective pointer8.
It also reads flags44; the pinned writer excludes records with bit13 set.
This describes the writer's current filter, not which records a past save file
actually contained. Unknown types (including observed9) remain opaque. Values
stay raw: no float conversion, normalized bool, invented units or canonical IDs.
Objective pointers are never dereferenced. No candidate becomes mission authority.

## Failures and validation

The first actual attempt incorrectly required the node word+0x0c to be unique.
The game reader refused with no partial records; it did not crash or write memory.
The assumption was removed and a repeated-zero-word regression fixture added.
The original refusal and diagnostic follow-up remain private alongside the
corrected report; do not present the first attempt as successful.

Full161 Python PASS (17.372s), record9 groups and catalogue27 groups; complete
pinned-EXE static audit PASS. Fixtures cover count/parent/cycle/duplicate-entry
failures, short reads, enclosing closing mutations, input bounds, separate opt-in,
type6 null/non-null links without dereference, opaque types, non-unique node words
and exact raw scalar payload/flag offsets. Native runtime/build unchanged.

Actual isolated observer session20261203-195209-354 reached Vito/alley/HUD.
Corrected graph catalogue accepted24 records: type2=18, type3=3, type7=1,
type5=1, type9=1; no type6 records. Independent quest-tree diagnostic observed
three quest objects, which does not establish a causal link to these records.
The later scalar/flags44 extraction is synthetic/static-tested only; it was added
after the game capture and is NOT included in that actual acceptance.
DISPLAY2/windowed, mute ready before launch/session muted, two intro Escapes.
Native normal quit1610ms; child0/launcher0/profile changes0, worker/audio errors
empty. Raw values/logs/saves stay private. No SAVE hook/models/network in this run.

Follow-up 2026-12-04: the owner is associated with navigation, and type6 is an
objective navigation marker. The constructor, singleton, registration, local
ID and symmetric save/restore paths are now pinned; see
[DATA26_NAVIGATION_EVIDENCE.md](DATA26_NAVIGATION_EVIDENCE.md).
Do not pursue the catalogue or its local IDs as a checkpoint ledger. Marker
coverage and other type meanings remain incomplete. Mission publication and
guest apply remain closed until physical scope is established.
