# Busy peer retirement / quick guest rejoin

2026-12-03. Two actual Mafia processes with immutable native46f69b3, fixed100,
on this PC through pinned bad_wifi seed1003, both isolated/windowed DISPLAY2
and muted with ready watchers before launch. Explicit background diagnostic
focus-handler bypass enabled on both; normal launches do not use this patch.

Host20261203-004349-006 and guest20261203-004423-899 loaded the supplied alley.
Movement/heading were sent both ways; host visibly rendered the guest; native
pause/resume exercised on both. Host2/2 and guest3/3 model lifetimes balanced
after normal exits1640/1593ms, both child/launcher0/profile0.

Quick guest restart20261203-004543-707 FAILED rejoin: the new transport arrived
while host still retained the previous ENet peer. Host reject_busy_or_protocol
34818234 preceded old disconnect34819468; new guest retry_refused34818281
latched permanent refusal. No model was created in the replacement guest. It
stayed playable and exited normally1594ms, child/launcher0/profile0. This is
a confirmed test failure, not a passing reconnect or campaign acceptance.

## Fix and reproduction

Host now separates protocol mismatch (existing rejection reason1) from busy
(new ENet disconnect reason3). Busy does not evict/change incumbent peer, world,
deadline or ready state. Auto-reconnecting guests log retry_busy, clear old
identity/state and use the existing2s reconnect backoff. Reason1 still latches
retry_refused; it is never reinterpreted as busy for old hosts. Default-off
retry policy remains off. Packet layout/protocol3/channels remain unchanged.
Both participants need the candidate build for acceptance; no old-host recovery
is promised because old hosts conflate these reasons.

New actual UDP fixture test_session_busy.c reproduced FAIL on old production
source, then passed O0/O2 after the fix. It checks incumbent preservation, cleared
waiting state, no retry storm and admission only after the incumbent retires.
Existing compatibility/late-host retry fixture and full integrated checks, plus
a fresh two-game quick-rejoin run, remain pending for this fix.

Launcher status reader handles retry_busy as reconnecting immediately, without
clearing a latched permanent refusal. Host reject_busy keeps the incumbent's
existing avatar/status. PS7 and native PS5.1 status fixtures pass these cases.
Original two-game relay recorded3146 forwarded datagrams/142drops and normal
relay exit0 after a loopback RPC shutdown; raw packet logs remain private.

## Second actual game run and independent channel ordering defect

Busy-only nativefd1b1f8/scriptsb31328e full build, test-probe/network PASS,
including permanent compatibility refusal and default-off retry. Actual host
20261203-005021-128 / first guest20261203-005044-502 exchanged poses. Replacement
guest20261203-005122-169 correctly received three retry_busy events, each with
2s backoff. After old-peer retirement, host reached ready_host but guest rejected
phase before becoming ready. This second quick-rejoin acceptance FAILED.
All games exited normally, not force-closed.

Host sends unreliable channel1 STATE after queuing reliable channel0 WELCOME.
The channels have independent ordering; delay/loss can deliver STATE first.
The previous guest treated it as a phase violation. New actual ENet fixture
explicitly delays WELCOME, reproduced FAIL before fix, PASS O0/O2 after.
A decoded STATE on channel1 from the already selected peer is now dropped only
while guest not ready. No position/sequence/session/player/world/deadline is
retained/refreshed. WELCOME must still pass normal validation; only a new
post-welcome state becomes remote data. Wrong-channel early STATE still refuses;
malformed decode and other-peer checks precede this exception.
No protocol packet/layout/channel change. Both fixes need a fresh full rebuild
and a new two-game quick-rejoin run; do not call the busy-only run accepted.

Remaining rollout: candidate sources4d9e594 must be rebuilt together (session
consumer structures/config unchanged), packaged only with provenance, then
quickly restart guest while host stays open through bad_wifi. Require observed
retry_busy -> retry_connecting -> ready_guest and fresh visual bindings on both
sides; any new refusal is a failed acceptance. Preserve original source profiles
and report all child/launcher exits and model lifetimes before closing QA.

## Combined candidate acceptance

Native4d9e594, packaging/scriptscf9b8b7: full pinned i686/Werror build, test-probe
and test-network PASS, Clang session analysis PASS. New raw-channel and busy
fixtures pass O0/O2; permanent protocol refusal, default-off retry, late-host
and replacement-host regressions remain passing.

Actual third two-game run, same PC, fixed100, explicit background diagnostic,
quiet/windowed DISPLAY2 with separate profiles and pre-launch mute readiness:
- host20261203-005445-949; guest20261203-005509-874; quick replacement
  guest20261203-005548-542, through pinned836ec31f bad_wifi seed1003.
- Replacement logs two retry_busy/backoff cycles then ready_guest and world
  agreement; host logs a second ready_host and fresh network_bound. Both sides
  resume visual samples, with new guest position distinct from the old guest's
  last position. Both scenes confirmed; avatar visible at host.
- Host3/3, initial guest2/2, replacement guest1/1 model lifetimes all balanced.
  Normal exits1578/1594/1594ms; every child/launcher exit0/profile changes0.
- Actual relay2458 forwarded/113drops, normal shutdown via private loopback RPC.
  No forced game/relay termination. Raw logs and packet dumps stay private.

Quick-rejoin lifecycle is accepted for this local two-game candidate run. It
does not prove two-PC Radmin stability, smoothness/latency quality, adaptive
comparison or campaign support. The channel reorder itself is deterministically
covered by the raw ENet fixture; a passing impaired run need not encounter it.
Next: keep both fixes together, use identical candidate builds on two PCs, then
return to canonical checkpoint/attempt and natural goal transition evidence.
