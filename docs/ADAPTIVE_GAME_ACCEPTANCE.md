# Explicit adaptive game acceptance

2026-12-02, following PR28/29 and the reviewed PR26 consumers. Optional
`-AvatarInterpolation adaptive` on start-visual-session/start-probe now selects
the existing local timeline configuration in an isolated diagnostic session.
Default remains fixed. No GUI, network negotiation, protocol or runtime change.
Adaptive is rejected outside visual-network diagnostics; unknown values fail
parameter validation before launch. The launch plan records normalized mode.

Use the pinned package/runtime and audio watchdog before starting the game,
windowed DISPLAY2. Begin with fixed, then explicitly adaptive using the same
native binaries, isolated save and synthetic trajectory. Observe model lifetime,
pause/resume, expiry/reconnect, clean exit and original profile diff. One game
with a synthetic peer does not prove two-client latency or gameplay smoothness.

scripts/test-visual-options.ps1 -PreviewRoot <short-preview> prepares only and
checks default/explicit/mixed-case plans plus invalid/non-visual refusal; game
must be closed. It creates private isolated seed profiles, not game processes.
Preparation matrix PASS under PS7 and native PS5.1; neither launched a game.

## One-game adaptive lifecycle result

Session20261202-153324-918, script sourcec4dd9bc and unchanged native binaries
from6770dc1 (same as preceding fixed100 acceptance). Runtime log explicitly
records interpolation_mode1. Isolated save, windowed DISPLAY2, scoped audio
watchdog ready before launch and mute confirmed. Normal intro skip/load and
avatar presence confirmed visually.

Two sequential synthetic guest trajectories35s each exercised state delivery
stall/expiry, guest reconnect and subsequent rejoin. First peer connections2,
sent308/received27; second connections2, sent309/received309. The first run's
pause occurred after peer withdrawal and is not counted as live-model pause.
The second peer was paused only after a new creation was confirmed: event34
immediately invalidated/removed that model, resume/reconnect created it again.
Five total confirmed creations/removals; lifetime balance true. Normal exit1578ms,
child/launcher0, original profile changes0, audio error file empty.

This accepts opt-in configuration and one-game lifecycle, not adaptive quality,
latency/performance, loss/jitter comparison, two actual clients or two-PC Radmin.
The ordinary launcher still uses fixed100. The pinned chaos tool negative
matrix and local ENet relay checks have since passed; see
CHAOS_VALIDATION_HANDOFF.md and VALIDATION_FIXES_HANDOFF.md. Next: fixed/adaptive
game comparisons with measured delivery conditions, then an identical package
on two real clients. Do not claim a campaign-ready release.

## Fixed-mode one-game impaired lifecycle, 2026-12-03

Session20261203-003801-282 used immutable native source46f69b3 (fixed100ms),
windowed DISPLAY2/mute ready before launch, isolated supplied alley. Source
9180633's transition helper was tested separately and is not in this runtime.
Actual pinned836ec31f bad_wifi relay, seed1003,48s; synthetic guest40s including
its delivery stall and reconnect. Observed1605 forwarded datagrams (767c2s/
838s2c) and83 drops (33c2s/50s2c). Peer connections2, last-lifetime sent408/
received373; peer/relay exits0, errors empty. Counts depend on scheduling.
Avatar was visually confirmed in the scene. Live pause/resume, synthetic stall/
expiry and reconnect were exercised;3 model lifetimes created/removed, balanced
after normal exit1625ms. Child/launcher exits0, original profile changes0.
One real game plus a synthetic peer is NOT two clients, two-PC acceptance or
fixed/adaptive quality comparison. Sparse500ms timeline samples are insufficient
to measure smoothness, input latency or frame-time impact. Raw logs stay private.

## Delivery-counter diagnostics, 2026-12-03

The existing 500ms opt-in visual-network diagnostic cadence now also emits
`visual_delivery` using the timeline's production delivery statistics:
accepted snapshots, positive receive intervals, underrun events, history
evictions, mean/variation in microseconds, last interval in milliseconds and
history peak. No per-frame file logging was added. The bounded line fits the
existing320-byte buffer even at all integer maxima. These are scope-local
counters; a reset/rebind starts another comparison interval. Never sum across
a counter regression or compare unpaired clients/runs as identical delivery.

Underrun events are not a duration of holding; history evictions are not
network packet loss. Interval statistics are not RTT, input latency or FPS.
Existing `visual_timeline` state samples retain their original semantics.
This instrumentation does not enable adaptive by default or alter authority,
pose processing, interpolation configuration or network packets. Maximum
formatted line length at all integer maxima is241bytes (<320). Native5bbe5f6
full warnings-as-errors/provenance build and test-probe PASS.

## Two actual clients in both modes, 2026-12-03

Both rounds used native5bbe5f6, the same isolated supplied alley, two actual
Mafia processes on this PC, explicit diagnostic background approval, windowed
DISPLAY2 and scoped mute watchers ready before each launch. Each intro received
two guarded native Escape presses. The ordinary Continue path and loaded scene
were checked; no mission setters/teleport or guest story apply were used.
Guest D900ms / host W700ms, host pause2s/resume and normal guest-then-host exit
were exercised in each round. Fresh remote poses and ready/bind were logged on
both sides. Adaptive clone presence was seen overlapping the initial player
position; separated-avatar visual quality was not established by these shots.

| Mode | Host session | Guest session | Delivery rows H/G | Models H/G |
| --- | --- | --- | --- | --- |
| fixed100 | 20261203-102532-178 | 20261203-102600-184 | 152/147 | 2/2 and3/3 |
| adaptive | 20261203-102822-293 | 20261203-102846-587 | 120/115 | 2/2 and3/3 |

All534 delivery rows matched an existing timeline row at the exact same local
timestamp and correct mode. Counters were monotonic within each network binding,
positive intervals/evictions never exceeded accepted snapshots and history peak
stayed <=8. Compare bindings separately; own normal quit briefly unpaused and
created a final guest model before event14 withdrew approval. That lifecycle
also finished with a confirmed removal; it is included in the3/3 guest count.
Fixed logged100..100ms delay; adaptive logged100..150ms on both clients.

Two separate pinned836ec31f bad_wifi relays, seed1003: fixed recorded1818c2s/
2135s2c fwd verdicts and75/94drops; adaptive1456/1779fwd and68/78drops.
Both directions carried real traffic; both relays shut down through their owned
loopback RPC and exited0. These are packet-log verdict counts, not RTT, loss
estimates or a controlled identical-arrival replay. Run lengths, operator timing
and packet scheduling differed. Do not derive a smoothness improvement percentage
from the underrun totals or these sparse state samples.

Normal exits fixed host1657ms/guest1593ms; adaptive host1578ms/guest1656ms.
Every child/launcher exit0 and original_profile_changed_files0; all worker/audio
stderr empty, total10/10 model lifetimes balanced, no Mafia left running.
Private reports/logs/JSON summary remain local. This accepts the new diagnostics
and opt-in adaptive two-client lifecycle through an impaired local relay.
FPS/frame pacing, end-to-end input latency, comparative smoothness and two-PC
Radmin acceptance remain pending. Fixed100 remains the ordinary launcher default.
