# Host control burst coalescing

## Problem and behavior

The host previously alternated control dequeue and response sends. A queued
resync burst could therefore emit superseded snapshots even though the scoped
request floor prevented later nonce downgrade. The new regression failed on
the unchanged implementation with exit6.

Host ticks now consume up to the caller's receive budget before encoding a
response. Eight queued requests produce one snapshot with the last valid nonce
and at most one sink attempt per tick. If the sink is blocked, the existing
post-send drain can use only the remaining receive budget. No waits, allocation
or additional sink retry loop were added. Guest ordering is unchanged.

Scope/ticket/overflow guards and the scoped request floor remain in force.
Invalid controls cannot advance the floor. This is single-owner logical state,
not a native mission reader or physical-world authority. Wire format is unchanged.

## Regression coverage

- Eight controls -> one reply, nonce8, no pending response; guest accepts baseline.
- Eight further controls fill the inbox; a ninth overflows it. Recovery discards
  the prefix but preserves host revision2, both objectives and request floor8.
- A proactive nonce0 snapshot cannot reopen guest Ready. The guest requests17;
  that matching snapshot reopens Ready with both goals intact. Its unchanged
  objective revision correctly returns UNCHANGED, not APPLIED.
- Only the subsequent real ACK sets acknowledged_revision2.
- The baseline fixture now explicitly blocks its first sink when asserting a
  pending response: an accepting sink may correctly answer within that same tick.

The actual ENet fixture queues eight authenticated requests before the host pump
runs. It requires exactly one adapter send, empty outbox/no held item, and the
guest's final accepted nonce at revision47. The Python relay acceptance requires
coalesced_burst=1; missing/zero markers fail acceptance.

## Completed checks

- Mission foundation suite at O0/O2, including codec100k per optimization: PASS.
- Clang static analyzer on mission_pump.c: no diagnostics.
- Full runtime/provenance build and test-probe: PASS; runtime source input hashes
  revalidated after the final test-only changes.
- Full Python suite:161 tests PASS,17.338s.
- Actual loopback ENet O0/O2 and pinned LAN/bad_wifi: PASS. LAN forwarded
  c2s47/s2c49,96 packets/no drops; bad_wifi48/48,101 packets/5 observed drops.
  Fixture and relay exits0, no forced cleanup, recovery accepted.

These are synthetic mission scopes/objectives over real loopback UDP. They do
not prove Mafia gameplay, two-PC networking, performance or campaign readiness.
No game was launched and the installed preview was not replaced. Native mission
publication/guest apply remain closed; overall campaign readiness stays about20%.

## Next work

Resume only on the user's next task after this upload. Do not repeat unchanged
suites without a relevant change. Native mission integration still needs causal
attempt/world identity and validated DATA26 semantics; pointers, save hashes and
local counters are insufficient. Review this draft together with the scoped
request-floor and retirement guards before any integration or packaging.
