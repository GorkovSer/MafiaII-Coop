# Integration verification, 2026-12-04

Target: `development`, starting at `5f9077ee0a7d52dbca3147afb9651c12c8c89916`.
Coauthor source: `bfc45fc5962942f8f90de358bb7c33a8b2d3290b` (25 commits).
Integration branch: `codex/integrate-update-20261204`. Preserve the source
branch and its commit authorship; merge normally without rewriting history.

## Included behavior

- Busy host rejection permits guest retry; valid STATE arriving before WELCOME
  is discarded without establishing identity, refreshing deadlines or accepting a pose.
- Host objective batches commit atomically. Invalid/conflicting batches roll
  back; successful batches publish a full snapshot.
- Blocked host output no longer starves inbound ACK/resync controls. Scoped
  nonce floors reject superseded requests, including after a newer reply left
  pending storage. Fresh scope/withdrawal and transport retirement remain distinct.
- A bounded host control burst is consumed before encoding one current response.
  Eight queued requests produce one response, with at most one sink attempt.
- Default-off, bounded quest/save diagnostics and read-only DATA catalogues
  support further identity research. They do not authorize mission application.

Code review covered handshake ordering, rollback, scoped nonce lifetime, receive
budgets, overflow recovery and diagnostic Stop/ownership. No additional runtime
defect was confirmed in this integration review; runtime changes are the
coauthor's commits. This follow-up records independent checks and replaces the
superseded stop/single-branch instructions in the current handoff.

## Independent checks

All checks below completed locally. No Mafia process was launched or closed;
installed preview, user profile and saves were not changed.

| Check | Result |
| --- | --- |
| Full native build, pinned LLVM-MinGW 20261104 / Clang 23.1.5, warnings as errors | PASS; runtime provenance complete |
| `scripts/test-probe.ps1` on final build | PASS, including guarded diagnostic launch options and own process/DLL fixtures |
| `tests/test-mission-state.ps1`, O0 and O2 | All 13 fixtures PASS at each optimization; codec 100000 cases per optimization |
| `tests/test-mission-enet.ps1`, O0 and O2 | PASS; revision47, atomic batch, rollback, retirement, fresh baseline, superseded request refusal and coalesced burst |
| Python unittest discovery on final source | 161 PASS, 17.674 seconds |
| `scripts/test-launcher-status.ps1` | PASS, including busy/refusal and bounded backlog handling |
| Full `scripts/test-network.ps1` | PASS at 1db1f3a; final bfc45fc changes mission pump only, independently rebuilt and retested above |
| Pinned coop-anything relay, O2, seed1003, LAN | PASS; forwarded c2s47/s2c49, 96 observed, zero dropped |
| Pinned coop-anything relay, O2, seed1003, bad_wifi | PASS; forwarded c2s48/s2c47, 99 observed, four dropped |

Both relay/fixture pairs exited0 with no forced cleanup. Their acceptance
requires `coalesced_burst=1` and recovery; `gameplay_acceptance=false`.
Packet counts depend on scheduling even with the same impairment seed.
Private logs remain under ignored `work/`; no build products or raw dumps
are included in the repository.

## Reproduce

From the checkout root with the pinned compiler and Python3.10+:

```powershell
./scripts/build-probe.ps1 -Toolchain '<pinned-toolchain>' -OutputDirectory build/integration
./scripts/test-probe.ps1 -BuildDirectory build/integration
./tests/test-mission-state.ps1 -Toolchain '<pinned-toolchain>' -OutputDirectory build/mission-state
./tests/test-mission-enet.ps1 -Toolchain '<pinned-toolchain>' -OutputDirectory build/mission-enet
python -B -m unittest discover -s tests -p 'test_*.py'
./scripts/test-launcher-status.ps1
python -B scripts/test-mission-chaos.py --upstream '<pinned-coop-anything-clone>' --fixture build/mission-enet/test_mission_enet-O2.exe
```

See [BUILD_PACKAGING.md](BUILD_PACKAGING.md) for a complete preview build.
The pump structure changed: rebuild all consumers together. No ZIP, tag or
release was produced by this integration; a native build alone is not a
coordinated runtime/frontend package or game acceptance.

## Remaining work

Coauthor game evidence remains documented separately; it was not repeated here.
Controlled fixed/adaptive quality A/B and current-build two-PC Radmin acceptance
remain outstanding. Shared missions, combat, vehicles and host-save progression
are not enabled. DATA26 semantics and causal attempt/world identity still need
evidence; pointers, names, local counters and successful reads are insufficient.
Continue with small reviewed changes from current development and update the
handoff with each substantive commit. Full campaign readiness remains the
previous subjective estimate of about20%, not a measured completion metric.
