# Host control progress while outbound sends are blocked

The host pump previously returned immediately when its pending snapshot could
not enter the outbound queue. Consequently queued guest resync requests and ACKs
were not consumed until outbound capacity returned. A newer required baseline
could wait behind an older response, adding avoidable retries and queue pressure.

The deterministic reproducer printed `FAIL host resync requests starve behind
blocked outbound snapshot` and exited3 on the unchanged implementation. No game
or network was involved in this RED result; raw output remains private.

## Change

After a host sink refusal, the pump retains a full snapshot and spends only its
remaining per-tick receive budget on authenticated guest ACK/resync controls.
Encountered requests update the pending correlated response; ACKs affect delivery
bookkeeping only. No host objective changes are accepted from the guest. The sink
is not retried inside that blocked path, there are no waits or allocations, and
the result remains BACKPRESSURE even when inbound controls progressed.

Both ordinary and blocked-host paths use the same Pop/dispatch helper. Current
scope/ticket, stale envelope and overflow handling remain shared. Overflow still
discards the lost prefix and forces a full host response; a dropped request's
nonce is never invented. Guest receive/ACK ordering is unchanged. The existing
retirement fence still checks before and after the pump call. This remains a
single game-thread owner model, not a new cross-thread state mutation API.

## Validation

- Reproducer now PASS at-O0/-O2 with warnings-as-errors. It verifies two resync
  requests consumed under a blocked sink, exact receive budget, one sink attempt,
  current batch coalescing/nonce, stale scope, authenticated ACK progress, inbound
  overflow/discard and a later valid retry. Sending is never treated as peer ACK.
- Complete mission foundation suite PASS at-O0/-O2, including codec100k per
  optimization, SPSC, baseline correlation, retirement and host batch rollback.
- Full runtime/provenance build and test-probe PASS; Clang analysis PASS.
- Full161 Python PASS (17.401s), including strengthened acceptance markers.
- Actual UDP-O0/-O2 and pinned LAN/bad_wifi regressions PASS after the code fix.
  They exercise batch rollback, offline host updates and a second real ENet
  reconnect while a snapshot is sender-held. FencePublish/PumpTickFenced retire
  the old ticket; TicketsNext allocates a fresh ticket. The old sender-held item
  is dropped without sending, an old-scope batch snapshot injected over the new
  peer is rejected, then a fresh correlated baseline and ACK converge at47.
  This is model control/transport evidence, not physical world authorization.

Final relay evidence: LAN43/46 forwarded, no drops; bad_wifi46/45 forwarded with
four observed drops. Fixture/relay exits0, no forced cleanup. The exact report
now requires revision47, at least three stale-scope refusals and atomic/rollback/
offline/retired-batch/fresh-baseline markers on one complete line. Earlier
revision45 output intentionally cannot satisfy the newer scenario's checker.

An initial reconnect assertion expected STALE for a sender-held item. Existing
sender behavior closes that item on a new ticket before polling an empty queue,
so its correct result is IDLE. The test was corrected to require IDLE, no pending
item and an unchanged native-send counter; production sender code was not changed
for that expectation. The failed output is retained privately.

No Mafia process was launched or accepted preview replaced in this stage. No new
campaign, native producer/apply, protocol or two-PC acceptance. Overall campaign
readiness remains approximately20%.

## Scoped logical request floor

Follow-up reproduced RED exit4 when an older logical request replaced a newer
pending correlated response, and RED exit5 when the obsolete request generated
another reply after the newer response had already been queued. Both failures
were reproduced before the corresponding fix; private outputs are retained.

The host pump now retains a request-nonce floor tagged with the full mission
scope. Only a successfully validated host snapshot response can advance it;
the current same-scope pending response is also accounted for. Lower nonces do
not create or replace responses. Equal-nonce retries still receive a fresh
snapshot. Transport-only closure retains the floor; changed full scope and
explicit physical withdrawal reset it. This is correlation metadata, never
physical-world authority. No nonce increment/wrap is introduced by this filter.

O0/O2 mission suite PASS, including UINT64_MAX, equal-nonce refresh, obsolete
retries after send, transport closure, fresh-scope nonce1, invalid high-nonce
requests and physical withdrawal. Full runtime/provenance build+test-probe and
Clang analysis PASS; current runtime inputs match that completed build.
CoopMissionPump grew: rebuild all consumers together before packaging. No wire
format/protocol change; the accepted installed preview was not replaced.
Full161 Python PASS (17.348s).

Actual UDP-O0/-O2 and pinned LAN/bad_wifi regressions PASS. A superseded logical
resync in a fresh reliable envelope with the correct scope was explicitly
observed entering the host queue, then produced no obsolete response; guest
Ready/revision47 remained valid. This differs from the older wrong-scope packet
refusal. The exact acceptance line now also requires superseded_resync=1.
Final LAN44/47 forwarded, no drops; bad_wifi47/47 forwarded/four drops. All
fixture/relay exits0, no forced cleanup. No new Mafia or two-PC acceptance.

User requested publishing and stopping at this checkpoint. All checks finished;
do not start more work/tests merely to extend this session. On a new instruction,
retain the closed native mission gate and use the current handoff. Current batch
API: MISSION_BATCH_HANDOFF.md; diagnostic next targets: DATA_TYPED_RECORDS.md.
