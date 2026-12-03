# DATA child contracts: read-only evidence

2026-12-03 follow-up to [SAVE_RESTORE.md](SAVE_RESTORE.md). This is a map of
pinned stream operations, not a mission-state schema or an approved game-call API.
Full campaign readiness remains approximately20%; mission publication/apply stays closed.

## Seven non-stub readers

| Read target | Pinned behavior | Unresolved contract |
| --- | --- | --- |
| 0x892c30 | Requests one bit, compares against child+0x74, may call0x8929f0, then stores the byte. | Meaning of the byte, parent+0x30 and nested side effects. |
| 0x893590 | Requests one bit and passes its normalized value to0x893510. | The helper's gates, owner and side effects. |
| 0x893600 | Requests one bit and calls0x8935d0, which does not read that argument. The helper branches on existing+0x4d/+0x48, may pass constant1 to0x88b1d0, then clears+0x4e. | Consumed stream bit is not an independently applied flag here; class semantics unknown. |
| 0x88bbc0 | Three direct one-bit requests feed nested setters; another setter receives constant1. | Meanings/lifetimes of referenced objects at+0x3dc..+0x3f0. |
| 0x88bcf0 | Requests eight bits; low byte0 skips the subsequent fields. Nonzero arm reads flags, two32-bit values and a variable tail; both paths clear+0x57 and return AL1. | Prefix meaning/allowed range and tail contract; no complete payload size claimed. |
| 0x88c140 | Delegates to0x88c0f0 through four child members. Each helper clears its container, reads an eight-bit count and loops over pairs of32-bit requests. | Pair/key meanings, insertion contract and nested container lifetime. |
| 0x861e60 | Four32-bit requests stored via floating-point loads/stores at+0x4c/+0x50/+0x54/+0x34; one bit normalized into byte+0x5d. | Units, ownership, interpretation and relationship to story progression. |

Exact bytes for these branches, stores and delegates pass the complete pinned-EXE
audit. These are direct request widths; the full stream framing, alignment and
all nested function effects are not established. No game functions were called
to validate this table. The11 existing no-op readers remain distinct from these
seven; a no-op may be intentional for its type.

## Supported passive field snapshot

Inside the existing explicit `--save-data-state` mode, only the exact pair
table0x195c9e0/read0x861e60 gets additional `field_candidates`:

- `word34`: current raw32-bit word at child+0x34.
- `words4c`: three current raw32-bit words at+0x4c/+0x50/+0x54.
- `flag5d`: raw byte at+0x5d, obtained from the aligned four-byte window+0x5c.
- Semantics/checkpoint/world flags: false.

No float conversion, units, unique IDs or readiness are assigned. These are
current memory bits, not proof of byte-for-byte serialized payload preservation
through native floating-point conversion. No extra reads occur in default or
owner-only mode. No whole-child/parent dump, nested object traversal, reference
acquisition or native call is added. The existing per-layer budgets and closing
rereads include every new region. A replaced read method, short read or visible
mutation refuses the whole catalogue and emits no partial fields. ABA and
non-atomic read races remain unresolved; pointers are private candidates.

## Validation and actual acceptance

24 focused synthetic groups/full149 Python PASS (17.255s). Field fixtures
include raw NaN/infinity/negative-zero bit patterns without converting them,
the exact flag byte index, every extra region's short/closing-mutation failure,
changed executable reader refusal and proof-flag checks. Pinned static audit PASS.
Native runtime/build unchanged.

Observer-only session20261203-194230-400 loaded Continue to Vito/alley/HUD and
returned observed_registrations with exactly one supported field group. The game
was windowed on DISPLAY2, owned audio watcher ready before launch/session muted,
two native intro Escapes. Normal quit1578ms, child0/launcher0/profile changes0,
audio/worker errors empty; all owned processes ended. Raw values/report remain
private. SAVE hook/model/network paths disabled; no co-op/mission acceptance.

Next: inspect the child write slots and constructor/parent bindings, then select
a natural gameplay transition that can actually exercise one of these fields.
Do not repeat idle/movement captures as mission acceptance. Do not introduce a
host authority producer until canonical attempt/world evidence is established.

Follow-up pinned writer/constructor/update evidence associates the inspected
four-word child with alcohol visual-effect assets and a countdown-like update.
Do not pursue those fields as mission identity. Investigation and the accepted
DATA26 typed-record catalogue continue in [DATA_TYPED_RECORDS.md](DATA_TYPED_RECORDS.md).
