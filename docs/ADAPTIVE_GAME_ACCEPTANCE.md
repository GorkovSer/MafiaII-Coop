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
