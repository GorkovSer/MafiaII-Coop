# Atomic host objective batches

The pure mission foundation can now commit a frame containing multiple approved
objective updates without leaving a partially changed host ledger. This does not
provide a native event producer, physical checkpoint identity or guest game apply.
Full campaign readiness remains approximately20%.

## API and behavior

`CoopMissionSetBatch(state, objectives, count)` accepts0..32 unique objective IDs
on an initialized bound host. It upserts only the supplied objectives; omitted
objectives remain. Each changed objective advances revision once. An empty or
all-identical batch returns UNCHANGED without changing any state bytes. Invalid
items, duplicate IDs, illegal transitions, capacity failure or revision exhaustion
roll back everything, including delta/ACK bookkeeping. Applied batches clear the
individual last-delta representation; callers must export a full snapshot.

`CoopMissionPumpSetBatch(pump, state, current_scope, objectives, count)` stages
both objects and queues one complete snapshot only after success. It preserves
a pending resync nonce for the same scope. On failure the pump and state remain
byte-for-byte unchanged, including an as-yet-unassigned state owner. Reentry,
wrong role, different owner and scope mismatch are refused. No sink/callback,
heap allocation, game call or wait occurs during a batch.

These are single-owner logical transactions, not CPU-atomic stores for concurrent
readers. Existing separate-storage/caller-ownership requirements apply. Every
event and the current physical scope still need independent authorization before
calling either API. Temporary transport closure can preserve a valid local host
ledger; loss of physical-world approval still requires normal withdrawal.

The draft M2MJ/version2 codec and live protocol3 are unchanged. The draft mission
adapter remains unconnected to the game dispatcher. No source inspection or
synthetic scope can enable campaign publishing.

## Validation

- Complete mission foundation suite PASS at-O0/-O2 with warnings-as-errors,
  including atomic rollback when a terminal conflict occupies each of32 batch
  positions, capacity/revision exhaustion, duplicate/malformed IDs, empty and
  unchanged batches, owner/scope/reentry guards and pending nonce preservation.
- Codec/pump scenario verifies one full guest baseline after backpressure and
  distinguishes outbound sink acceptance from the actual guest ACK.
- Full runtime/provenance build and test-probe PASS. Current runtime input bytes
  were rechecked against the completed build after subsequent test-only edits.
  No new game build was installed; accepted preview remains unchanged.
- Clang static analysis of mission_state.c and mission_pump.c PASS.
- Extended actual UDP fixture PASS at-O0/-O2:32 goals,596-byte payload, existing
  overflow/reconnect/old-scope checks, rejected partial batch, then two valid
  changes committed while transport is disabled and delivered as a full snapshot
  after transport resumes. Guest/host ACK converge at revision45; no guest44
  state is constructed by this batch path.
- Pinned coop-anything LAN/bad_wifi seed1003 PASS. Final LAN forwarded32/36,
  no loss; bad_wifi forwarded35/35 with four observed drops. Fixture/relay exits0,
  no forced cleanup. These are loopback model objectives with synthetic gates,
  not two-PC Radmin or Mafia mission acceptance. Private raw reports retained.
- Full161 Python PASS (17.391s); after the final offline-batch report marker,
  the11 focused chaos-acceptance groups PASS. The acceptance runner now requires
  revision45 and atomic_batch/batch_rollback/offline_batch evidence on one exact
  report line; older scenario output is deliberately refused.

The new C fixture is wired into build-probe, test-probe and the O0/O2 runner.
Do not rerun unchanged full suites without a new failure/change to investigate.

The retirement/fresh-ticket/reconnect batch scenario is now accepted at model
revision47 with two actual ENet reconnects. Its stronger checks, final relay
counts, corrected sender-IDLE expectation and the host resync starvation fix
are in [MISSION_RESYNC_BACKPRESSURE.md](MISSION_RESYNC_BACKPRESSURE.md).
Keep native producer/apply closed; diagnostic DATA work: DATA_TYPED_RECORDS.md.
