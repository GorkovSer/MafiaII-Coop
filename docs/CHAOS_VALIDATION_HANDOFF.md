# Pinned chaos wrapper validation

2026-12-02, stacked on PR30. Tooling only; no Mafia/runtime/protocol changes.
The optional wrapper now refuses IPv4 0/8 and classD/E consistently with the
native session endpoint policy. A spawn failure or timeout writes a terminal
private result with null exit code instead of leaving only a prepared plan.
subprocess.run still kills/reaps only its own timeout child; no process-name
termination, firewall or install changes.

11 fixture groups pass: pin/HEAD and blob hash checks, malformed manifest/source
set, literal IPv4/endpoint/range/self-target refusal, no child on preparation,
missing Git/clone, unsupported Python/profile, -I/-B argv/environment isolation,
nonzero child result and spawn refusal. A real fixture Python child sleeping60s
was limited by the wrapper's16s timeout, killed/reaped and terminal failure
recorded. Fixture sources are synthetic, not upstream relay/game acceptance.

Actual pinned Git sources836ec31f were independently prepared, all5 hashes and
LICENSE validated. Dirty checkout LICENSE did not affect the canonical staged
blob; the private checkout was restored afterward. No install/MCP/full upstream
QA executed.

Actual ENet UDP visual bridge fixtures through separate local relay/host ports,
seed1003, two13s relay runs with9s peers:

| profile | host/guest exits | relay exit | packets c2s/s2c | drops |
| --- | --- | --- | --- | --- |
| lan | 0/0 | 0 | 188/192 | 0 |
| bad_wifi | 0/0 | 0 | 189/189 | 24 |

Both peers in each profile report ready/seen/withdrawn1, physical_refused1,
stable_receipt1, stopped_zero1. Selected impairment delay median/max was
0.487/0.699ms LAN and35.791/59.857ms bad_wifi. These are requested per-datagram
relay delays from the private packet log, not measured delivery/RTT/game latency.
Scheduling and the input datagram sequence are not fixed by the seed alone.

Reproduce fixtures: python -m unittest discover -s tests -p test_coop_anything_chaos.py
(about16s, one real fixture child; no game/sockets). For the actual relay use
commands in COOP_ANYTHING_INTEGRATION.md and existing visual_bridge_host fixture
with matching manual scene keys; guest endpoint is the relay port. Private
harness work/validate-chaos-network-20261202.py and results remain ignored.

No actual game through relay, Radmin bind/firewall, two PCs or campaign tested.
No fixed/adaptive quality comparison is claimed: these bridge fixtures do not
render a timeline. Next mission work is natural goal completion evidence and
verified checkpoint/attempt identity before host journal/game apply.