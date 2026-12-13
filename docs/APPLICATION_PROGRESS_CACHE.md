# Application progress cache and INIT restoration

2026-12-05; issue36 investigation, not a completed checkpoint/attempt contract.

## Native evidence

Full pinned EXE and exact-byte checks now also establish:

- Application constructor0x4e239d sets primary table0x18f7d50, the known save
  callback at+0x94 uses0x18f4f54. Constructor0x4e241d sets both progress fields
  +0xb8/+0xbc to signed-1.
- Application INIT reader0x507b30 converts the two progress floats and writes
  part at+0xbc in0x507cd3 and number at+0xb8 in0x507ceb. The earlier CGame
  slot+0x1c predicate can bypass this branch via0x507c7f; it is not an unconditional
  load-completion publication.
- The ordinary save writer0x473910 also writes the same fields in0x47399f and
  0x4739bf. Thus a valid cache cannot prove that a restore actually executed.
- After these stores, INIT invokes the CGame slot+0x14 with literal FirstCity.
  This map resource is not a unique story checkpoint or a fresh attempt token.

No new native code, engine calls, hooks, protocol changes or memory writes.

## Reader

application_progress_audit.py reads only the Application root, two constructor
tables and eight bytes of progress, then rereads them in a closing bracket.
Maximum8 callbacks/40bytes. Unknown tables, short reads, visible mutation and
invalid pointers clear both values. The native(-1,-1) sentinel is reported as
uninitialized_cache. Other negative/over-budget values remain unclassified;
0..65535 is a conservative diagnostic range, not a claimed engine limit.

The private story observation/trace includes the cache; public stdout includes
only status and false proof flags. Matching script variables and cache is still
not cross-client identity, causal pairing, atomicity, ABA or lifetime proof.

## Validation

- Eight new synthetic unittest groups PASS: owner/table checks before payload,
  sentinel/range handling, every short/missing read and closing mutation, fixed
  read budget, no reuse of previous success. Full discovery179 PASS,17.418s.
- Full EXE/hash audit PASS; existing standalone story audit fixture PASS.
- Actual observer session20261205-014546-001 used unchanged native4876562,
  isolated supplied save, windowed DISPLAY2, scoped mute ready before launch,
  two guarded intro Escapes. No peer/models were created.

| Observed state | Application cache | Script variables |
| --- | --- | --- |
| Initial menu | uninitialized | missing |
| Normal Continue | number2/part1 | number2/part1 |
| End task to main menu | uninitialized | missing |
| Continue again | number2/part1 | number2/part1 |

Main menu and both loaded scenes were visually confirmed. Public outputs for
all four captures were checked to exclude cache values/catalogue IDs/rank.
Normal native quit1546ms, child_exit_code0, launcher_exit0,
original_profile_changed_files0; audio/worker errors empty. First quick pause
navigation resumed the game instead of selecting Exit; the observed screen was
checked and subsequent explicit down navigation reached the intended dialog.
No failed-load, restart-cache or two-PC acceptance is claimed for this run.

The observed menu reset is useful negative-state evidence, but valid values can
still come from a save writer and are repeated across separate loads. Issue36
remains open; mission gate stays closed. Next inspect CGame's INIT predicate and
the quest restoration boundary, retaining the distinction between cached values,
an observed restore call and an actually ready requested world.
