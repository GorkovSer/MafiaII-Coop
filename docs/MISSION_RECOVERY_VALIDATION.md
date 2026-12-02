# Mission recovery through a pinned impairment relay

2026-12-02. The recovery work is in
codex/quest-goal-acceptance-20261202 / PR32. Acceptance-runner fixes are in
codex/coop-validation-fixes-20261202; see VALIDATION_FIXES_HANDOFF.md.
This is the future M2MJv2 adapter,
not live protocol3 or a game/mission producer.

The existing actual-UDP fixture now optionally accepts two distinct nonzero
literal decimal ports: bind host port, guest-facing relay port. Invalid ports
refuse before ENet initialization. Default direct mode still uses ephemeral
host binding and the original3s connection/5s exchange bounds. Explicit relay
mode allows15s per connection/exchange/overflow phase; no assertions or physical,
role, format, channel, ticket and scope guards are relaxed.

scripts/test-mission-chaos.py prepares canonical pinned sources through the
existing wrapper, verifies staged hashes against the dependency manifest again,
and launches only that prepared relay on loopback. The selected fixture must be
under this checkout's build directory and have the mission fixture name. Private
logs/packets stay in work. Relay RPC requests a normal bounded shutdown; only
that exact relay child may be terminated on cleanup failure, and forced cleanup
makes acceptance fail. It never starts or terminates Mafia.

Validated with pinned i686 Clang23.1.5/Werror at O0/O2:
- Direct full32-objective,596-byte snapshot, delta, physical approval withdrawal,
  forced incoming queue overflow and correlated baseline recovery PASS.
- Five malformed/duplicate port cases refuse with exit2 before network startup.
- Actual mission adapter via LAN and bad_wifi, seed1003: fixture/relay exits0,
  no forced cleanup, final revision43 and inbound_full1. LAN63 datagrams/0drops;
  bad_wifi70datagrams/3drops. Both optimization modes gave these counts.

Reproduce (with already downloaded pinned upstream and compiled fixture):

python scripts/test-mission-chaos.py --upstream <pinned-clone> --fixture build/mission-recovery-20261202/test_mission_enet-O2.exe

The fixture itself still synthesizes approved physical scope and both endpoints.
Delivery recovery does not prove engine apply, saved progress, two actual clients,
Radmin routing, natural objective completion or campaign support. Existing live
module/protocol and default fixed100 are unchanged.
## Decoder properties

A deterministic100000-case fixture now checks random bytes and mutated/truncated/
extended seeds for all4 packet kinds. Each input ends at a PAGE_NOACCESS guard;
accepted packets must re-encode byte-for-byte and respect output capacity/tail,
while refusal clears the entire decoded packet. Independent canaries surround
outputs. O0/O2/Werror:37173 accepted,62827 rejected in each mode, no guard fault.
Positive seeds prevent a decoder that rejects everything from passing. This is
bounded seeded property testing, not exhaustive verification or game acceptance.
The fixture is included in mission/build-probe/test-probe runners. Full integrated runtime build and test-probe passed on dea8d93, including the new codec property fixture. The subsequent reconnect extension was separately recompiled and checked directly/through both profiles at O0/O2.
## Reconnect and late traffic

The actual fixture now disconnects both ENet peers, closes synthetic approval,
retires the old authorization ticket and drains retired control events before
reusing peer slots. A first draft incorrectly asserted that no DISCONNECT event
could occur during that deliberate retirement; it failed directly and was fixed
by handling that event only in the explicit retirement phase (250ms fixture
interval, not a production reconnect recommendation).

HostRebind preserves32 goals/progress11/revision43, replaces canonical connection
scope and clears old acknowledgment. Guest bind closes Ready and allocates a
fresh baseline nonce. Old outgoing ticket is discarded. The new authenticated
connection then receives an explicitly injected old-scope snapshot and old ACK;
both receiver gates reject them while Ready/acknowledged_revision stay closed.
Only the new correlated baseline recovers Ready and host ACK. Direct O0/O2 and
actual LAN/bad_wifi O0/O2 PASS: reconnected1, stale_scope_refused2,
journal_preserved1. The runner now requires these markers, not just exit0.

The follow-up runner additionally requires forwarded traffic in both directions
and actual packet loss for bad_wifi. An otherwise successful fixture with empty,
one-way or loss-free bad_wifi evidence is inconclusive, recovery_pass=false and
CLI exit1. LAN does not require loss. Full exact fixture markers, child exits,
relay exit and normal cleanup remain mandatory; malformed evidence fails.
Packet counts are observed results, not exact deterministic expectations.
