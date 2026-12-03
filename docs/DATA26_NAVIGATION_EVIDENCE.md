# DATA26 navigation and objective links

2026-12-04; read-only static evidence for the pinned Classic GOG EXE only.
No new game acceptance, runtime API calls, memory writes or save edits.

## Result and consequence

DATA26's owner is associated with the navigation subsystem. A type6 record is
an objective navigation marker, not the objective itself or a checkpoint record.
This changes the next investigation: use markers only as optional presentation
evidence; do not keep capturing them in search of a canonical mission attempt.

The upstream m2o-reborn `vendor/m2sdk/include/classes/CNavigation.hpp` names
the singleton `0x1ab6440`, user marker methods `0x4e6a70`/`0x4e6b70`, and position
registration `0x4e72e0`. These names were leads, not assumed ABI compatibility.
The following links were independently inspected in the full-hash-pinned EXE
and added to `scripts/audit_story_identity.py` as exact-byte checks.

| Native path | What it establishes |
| --- | --- |
| Factory call `0x4ee974`, global store `0x4ee980` | Constructor `0x4e68d0` produces the owner installed at navigation singleton `0x1ab6440` |
| Constructor `0x4e68f5`, existing DATA26 registration checks | That owner has main table `0x18f82ac` and embedded DATA callback at `+0x24`, registered for layer5 |
| Position factory `0x478792` and record constructor `0x45684d` | Increment owner `+0x4c`, pass the result to the constructor, store it at record `+0x40` |
| Position factory `0x4787ae` | Kind0 stores two supplied coordinate words in record `+0`/`+4` |
| User marker path `0x4e6a8e`, `0x4e6b1e`, `0x4e6b73` | Creates type4 through that factory, stores its local ID in owner `+0x50`, removes it through `0x4d7770` |
| Objective registration `0x4e6fdf` | Uses the same position factory, sets type6, stores the supplied objective at `+8`, inserts through `0x4d78e0` and returns local ID `+0x40` |
| Insertion `0x4d78fb` | Supplies the type and record pointer to the container at owner `+0x34`; neither is checkpoint authority |
| Writer switch `0x49f51c` / type6 arm `0x49f400` | Serializes parent quest name token `+0x20/+0x24` and objective name token `+0x18/+0x1c`, with zero-token fallbacks |
| Reader `0x4d7c50` | Missing parent or unresolved/zero objective link goes to record cleanup, then continues the restore loop |
| Reader `0x4d7caa` | Restores owner `+0x4c` from the stream; the local ID counter is not a fresh attempt token |

Thus a successful DATA26 restore does not imply every quest is present, and
the absence of type6 markers does not imply no objectives exist. A name-token
pair aids lookup, but existing duplicate-name/reverse-lookup findings still
apply. No unique cross-client identity or atomic/lifetime guarantee follows.
The full meaning of other types and marker coverage remains unverified.

## Validation and next work

Run `python -B scripts/audit_story_identity.py '<pinned-mafia2.exe>'`.
Full EXE hash and all old/new exact-byte checks passed. The first audit refused
an incorrectly transcribed writer jump table; it was corrected from the actual
PE table, then the complete audit passed. This was an audit development error,
not an observed game bug. Raw disassembly and reports stay in ignored `work/`.
Full Python discovery on the final audit source: 161 tests PASS, 18.879s.
These are static/synthetic checks, not gameplay or two-PC acceptance.

No native source or network behavior changed. The previous coop-anything relay
acceptance remains documented in [INTEGRATION_20261204.md](INTEGRATION_20261204.md);
repeating it would not validate this native-layout finding.

Next investigate the main-story load/checkpoint selection and quest restoration
chain, including a causal host attempt boundary and evidence that each client
loaded the requested checkpoint. Do not infer this from navigation IDs, owner
pointers, equal save digests, missionPart or a local load counter. The separate
mission model is ready for an adapter only once those conditions are met.
