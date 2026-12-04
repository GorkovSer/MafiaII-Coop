# Main-story Continue selection contract

2026-12-05; partial investigation for issue36, not checkpoint acceptance.

## Pinned native path

The full Classic EXE SHA256 gate in audit_story_identity.py is unchanged.
New exact-byte checks pin the complete selector0x11c3690 and Continue call site:

- 0x473cbb takes the category argument, obtains the catalogue owner from
  global0x1ac0c50 and calls0x11c3690. With category1 the selector accepts ID1 or
  unsigned IDs100..1999, from the pointer vector owner+0x0c/+0x10.
- Records supply ID at+8 and an unsigned ranking word at+0x0c. Only a strictly
  greater ranking word replaces the current choice. First in vector wins ties;
  zero-ranked records never win. The word is not established as a timestamp.
- A found record supplies its ID to0x450c30 after additional native calls.
  No record returns AL0. The0x450c30 path maps its mode argument into the load
  interface slot+0x30 and returns AL1 after enqueueing. This is not world-ready.
- The existing audited0xb2d020 wrapper queues the operation whose+8 holds the
  selected ID. Selection, queued request, SAVE read and restored world remain
  distinct stages. No native calls/hooks/writes were added by this change.

## Passive reader

save_selection_audit.inspect_continue_selection replaces the old unbracketed
ID-only catalogue loop in inspect_runtime.py. It bounds the vector to256 records,
checks aligned/ranged roots and pointers, reads only record+8/+0x0c, deduplicates
record reads and closes with record/vector/header/root rereads. Empty vectors
also recheck their owner. Short/missing/changed reads clear all partial values.
Maximum callbacks518 and requested bytes6168 for256 distinct records.

This rejects visible mutation only: no atomic snapshot, ABA protection, acquired
engine reference or object lifetime guarantee. Caller pins the process handle
and EXE. No result is cached. IDs/rank remain in the explicit private JSON;
public stdout contains status/count and false proof flags only. The predicted
record is not proof that a Continue request actually occurred.

## Checks and actual observation

- New10 synthetic unittest groups PASS: category boundaries, unsigned ordering,
  zero/tie rules, empty/max vectors, duplicate pointers, invalid pointers/budget,
  every short/missing read and closing mutation, no cached previous success.
- Complete full-hash/exact-byte native audit PASS.
- Python discovery171 tests PASS,17.370s. Runtime sources unchanged, so no new
  native build or network regression is claimed or needed for this reader.
- Actual observer session20261205-013920-325: existing native4876562, isolated
  supplied profile, windowed DISPLAY2; owned mute watcher ready before launch,
  two guarded Escape keys. Main menu and loaded scene visually confirmed.
- Catalogue had3 records. Main menu, normal Continue and task restart all
  selected the same ID1/rank5 with the same IDs. Restart was independently
  observed as load_starts2/load_phase2, while missionNumber2/missionPart1 stayed
  unchanged. The scene was visually confirmed again. This is a counterexample
  to treating catalogue selection/rank as a fresh attempt token.
- Normal native quit1672ms; child_exit_code0, launcher_exit0,
  original_profile_changed_files0. Audio/worker errors empty. Observer-only run,
  no peer/avatar/model lifetime acceptance. Initial enter helper used the wrong
  checkout session root and refused before input; the existing preview-local
  guarded helper then performed the normal menu path successfully.

Raw reports/IDs/process data remain private. This run does not accept failed
load, menu-return/re-Continue or a cross-client checkpoint contract. Issue36
stays open; no mission gate, host publication or guest apply is enabled.

Next trace the selected save's restored Application INIT and quest lifecycle;
do not use the catalogue rank/ID, navigation IDs or load-end alone as authority.
