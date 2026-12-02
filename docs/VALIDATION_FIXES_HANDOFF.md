# Candidate validation fixes

2026-12-02. Branch `codex/coop-validation-fixes-20261202`, based on
PR32 `1f929817ccf313be56810846b425081397e1e8bb`. PR26 and PR27 are already
ancestors. This follow-up changes test tooling and current instructions;
native game/network code, protocol, launcher and packaging are unchanged.

Publication update: the user subsequently requested all accumulated changes
in the main repository. PR33 is retargeted to development to integrate this
fix together with its PR23–32 ancestors using a normal merge. Future work starts
from fresh origin/development after that merge, not from an old stacked base.
This publication does not add gameplay acceptance or create a release.

## Confirmed defects and changes

1. A fresh checkout had no ignored `work` directory. All11 wrapper tests failed
   in setUp with FileNotFoundError before exercising their contracts. setUp now
   creates the parent before TemporaryDirectory; fixture cleanup remains scoped
   to its own unique temporary directory.
2. The mission relay runner checked fixture stdout/exits but did not require
   relay traffic or loss. Empty logs, control-only records, one-way/drop-only
   logs and loss-free bad_wifi could yield recovery_pass=true. Evaluation now
   requires at least one forwarded packet in each direction and observed drops
   for bad_wifi. LAN still accepts zero drops. Missing traffic/loss gives
   status=inconclusive, a specific reason, recovery_pass=false and CLI exit1.
   This is insufficient evidence, not a declaration of a runtime defect.
3. Substring checks accepted numeric prefixes such as reconnected=10 and
   journal_preserved=10. A single complete, exact fixture report is now required;
   duplicate reports, wrong scenario values and malformed packet records fail.
   Fixture/relay exits and no forced cleanup are still required.
4. The coordination summary and related adaptive documents mixed historical
   pending actions with completed checks. They now distinguish one-game adaptive
   lifecycle, read-only quest observation and relay tooling from still-pending
   quality/two-PC/campaign acceptance. questcheck is correctly listed in
   build-probe, outside the portable ZIP. PR28–32 are included in the branch map.

The runner retains recovery_pass for existing callers and adds fixture_pass,
status/reason and per-direction forwarded counts. A successful fixture alone
does not establish that the configured impairment occurred. No exact datagram
count is asserted: runtime scheduling affects traffic even with a fixed seed.

## Reproduction and before/after evidence

Run with the existing Python3.10+ interpreter from the checkout root:

```text
python -B -m unittest discover -s tests -p test_mission_chaos.py
python -B -m unittest discover -s tests -p test_*.py
```

- Before fix: full Python suite59 tests /11 setup errors on a fresh checkout.
- Original acceptance predicate was extracted unchanged, then exercised by
  the new negative scenarios:9 test methods /6 failure reports. False acceptance
  was reproduced for missing traffic/loss and misleading fixture text.
- After fix:11 acceptance test methods PASS. Full70 Python tests PASS in a fresh
  source copy explicitly checked to have no work directory before launch.
  The wrapper's bounded timeout test starts/reaps only its own Python fixture;
  it does not launch a game or UDP relay.

Actual pinned relay rerun (upstream836ec31f, seed1003, existing reviewed O2
mission fixture built from PR32):

```text
python -B scripts/test-mission-chaos.py --upstream <pinned-clone> --fixture build/review/test_mission_enet.exe
```

| Profile | Packets | Forwarded c2s/s2c | Drops | Fixture/relay exits | Result |
| --- | --- | --- | --- | --- | --- |
| lan | 63 | 30/33 | 0 | 0/0 | passed |
| bad_wifi | 61 | 29/29 | 3 | 0/0 | passed |

Both runs: no forced cleanup; reconnect1, stale scope refusals2, preserved
journal1. Raw relay packets/reports remain under ignored work directories.
These are real local UDP sockets with synthetic mission authority, not gameplay.

## Candidate checks already rerun during the preceding review

On the same PR32 native source: full pinned i686 Clang23.1.5/Werror runtime
build/provenance, test-probe, test-network and eleven mission executables O0/O2
passed. The codec property fixture checked100000 inputs at each optimization
level:37173 accepted,62827 refused, guard page/roundtrip/output bounds passed.
No native source changed in this follow-up, so those builds were not repeated.

Timeline legacy17, clock and adaptive19 groups O0/O2 passed. Six replay traces
had zero presentation rewinds. Holding during delivery, fixed/adaptive ms:
stable0/0, jitter2750/420, gap-burst3960/2650, recovery2200/420,
stop-turn0/0, relocation0/0. These synthetic metrics do not measure real latency
or prove gameplay smoothness.

Launcher provenance/files/status/report checks passed. Initial guard/worker
test invocation could not run its Windows PowerShell child because of execution
policy; native Windows PowerShell with process-only -ExecutionPolicy Bypass
passed guard/worker/reattach. No system policy was changed. Native input checks
refused a foreign executable for all17 actions; no game input was sent.

## Build and remaining work

No new binary/package is required for these tooling fixes. For a future runtime
candidate use the pinned toolchain and a new output directory:

```text
./scripts/build-probe.ps1 -Toolchain <llvm-mingw-20261104-msvcrt-x86_64> -OutputDirectory build/candidate
./scripts/test-probe.ps1 -BuildDirectory build/candidate
./scripts/test-network.ps1 -BuildDirectory build/candidate
```

Do not retrofit provenance onto old artifacts. Follow BUILD_PACKAGING.md when
preparing a new package. No game was launched in the review/fix stage; it adds
no one-game or two-PC acceptance. Fixed/adaptive quality under impairments with
two real clients, canonical checkpoint/attempt identity, natural goal
completion and mission game apply remain pending. The current native backend
does not provide full story co-op, combat, vehicles or synchronized animations.
