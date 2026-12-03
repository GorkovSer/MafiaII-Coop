# Opt-in observation of native SAVE file reads

2026-12-03. Native call observation accepted in one game; explicit stop marker
accepted in one game after a complete rebuild/test-probe.
This records the causal virtual call that the stale stream digest alone cannot
establish. No mission publication, checkpoint generation or guest apply.

## Exact scope

After the observer's full pinned EXE hash/base/signature gate,
`-SaveLoadObservation` on `start-probe.ps1` requires Observer and an isolated
TestProfileFrom before file/game access. It creates a private
`save-load-observe.ini` with enabled1/capture_limit8. Missing/default config
leaves the virtual table untouched. Advanced private capture_limit is1..16.

Installed backend table0x190c6b4 slot+0x14 (cell0x190c6c8) normally points to
0x11c3340. Its pinned six-byte prefix, caller's thiscall argument, EAX result
and ret4 were audited. The diagnostic atomically exchanges **that one aligned
pointer cell**, preserving its page protection. It does not replace function
instructions or construct a trampoline. It refuses changed signatures/targets;
Stop restores only its own target and reports a foreign/protection conflict
instead of overwriting another owner. Caller owns configuration serialization
and DLL lifetime; do not unload the module while any call may be in flight.

The wrapper always calls the original exactly once with the original this/ID,
then returns its integer result and preserves Win32 last-error. Capture also
requires actual profile redirection and this matching the current backend
singleton. A bounded record includes sequence, completion time, actual thread,
candidate save ID, raw result and whether that thread matches the first
registered observer callback. This is association only, not ownership proof.
Concurrent capture contention, exhausted budget or logging failure may omit a
record; this is not a complete durable event stream. The load itself is never
suppressed, retried or emulated by the diagnostic.

The initial eight-call budget is immutable while installed. Event39 disables
capture and attempts owned restoration. Calls already in flight retain the
original function target. Stop atomically closes new capture claims; a capture
already claimed may finish after Stop returns. Cleanup cannot rearm capture.
Start refuses active wrappers and still requires caller-established quiescence
(including previously fetched wrapper pointers). The count is read/incremented
atomically; the shutdown count is a snapshot, not a completion barrier.
There is no engine-pointer retention, loaded-buffer
read or save/quest write in the new wrapper. File-read result0 does not prove
that subsequent layers restored or that the world is ready. Every record keeps
world_verified=0/checkpoint_verified=0. Source logs/IDs remain private.

## Checks so far

Synthetic x86 thiscall fixture PASS O0/O2 with Wall/Wextra/Werror: arguments
forwarded unchanged; original0/-2/-3 and last-error preserved;1000 repeated
calls still invoke the original after a four-record cap; foreign this and
unredirected profile do not consume captures; callback-thread association and
another thread; missing profile/default/invalid configuration/signature/foreign
slot refusal; no reconfiguration while installed; shutdown restoration and
read-only page protection; Stop never overwrites a foreign owner.

The first fixture attempt faulted because its **test caller** used a locked
compare-exchange to read a PAGE_READONLY cell. The fixture now uses a normal
aligned volatile read. Production exchanges already run under temporary writable
protection; its code was not changed to hide the fixture fault. Corrected O0/O2
runs passed. Pinned EXE audit PASS and clang static analyzer reported no issues.
Launch guard matrix passed under PS7/native PS5.1. Source b66c150 full runtime
build with warnings-as-errors/provenance and test-probe passed. Actual game
capture remains pending; the fixture is wired into build/test-probe.

Additional review reproduced a Stop race on b66c150: Stop between the early
enabled check and capture claim still allowed a new record (regression exit3).
The fix uses an atomic armed-to-claimed transition and conditional rearming,
tracks active wrappers, and tests Stop both before and after claim plus a stale
wrapper call after restoration. O0/O2 fixtures and static analysis pass; a fresh
complete build/test-probe of the fixed source is required before game launch.

## Next acceptance

Rebuild the complete runtime from this source, run test-probe and package from a
clean commit. Use the existing isolated/muted/windowed DISPLAY2 procedure and
two native Escape intro skips. Enable only this diagnostic initially; ordinary
Continue, native Replay Mission, main-menu return and Continue again can share
one game session. Compare native read completion records/thread association to
load_started/load_finished and the private consumed-prefix captures. Normal exit
must restore the slot and preserve original profile/child/launcher results.
Then test a bad file only in a separate disposable isolated profile, preserving
the approved seed and originals. Synthetic negative returns are not an actual
corrupt-save acceptance. A host attempt/world producer still needs its own
review/proof; do not bind it from these logs automatically.

## First actual call-observation batch

Native00631be full warnings-as-errors/provenance build and test-probe PASS.
Private session20261203-112523-571: Continue, native Replay Mission, return to
main menu and Continue again. All three read completions returned0 on the
registered callback thread, before their three load_started/load_finished pairs;
scene with Vito/HUD confirmed after each load. Native replay retains local epoch1,
menu/Continue reaches epoch2. No world/checkpoint proof inferred. No network or
model test was enabled. Muted/windowed DISPLAY2 with two intro Escapes.
Normal quit1609ms, child0/launcher0/original_profile_changed_files0; worker/audio
errors empty. There are no visual model lifetime records in this observer-only
run; the visual report correctly does not claim a model-balance acceptance.

**Observed limitation:** this normal exit emitted game_done/mission_close/
no_game_end, but no shutdown39. Therefore no owned-restoration record was seen;
do not claim restoration occurred in this run. Process exit destroys the private
address space, and no EXE/save file was patched. Synthetic Stop restoration
passed; actual restoration still requires a separately observed Stop.

The new explicit private stop request is an empty `save-load-observe.stop` beside
the INI/log. Only opt-in installed diagnostics poll it, at most every500ms on the
registered callback owner during ordinary tick3, paused tick4 or menu tick22.
Render callbacks, directories and nonempty/unreadable markers do not request a
stop. It logs requested=1 and attempts owned restoration; it never deletes the
marker or rearms capture. A foreign slot conflict remains a failure, not a forced
overwrite. Event39 remains supported, but is not assumed to arrive. Fixture O0/O2
checks directory/nonempty refusal, cadence, render exclusion and single Stop;
static analyzer PASS. The path guard budgets the longer .stop suffix before
copying; the maximum-path regression refuses without patching. Next rebuild/package, create marker in a live isolated
session, require restored=1, then replay via the original target with no new
records and normal exit. Default launcher/config remains unchanged.

## Actual explicit stop and original-target replay

Native4876562 complete warnings-as-errors/provenance build and test-probe PASS.
Private session20261203-113142-263: Continue produced one result0/owner_match1
record and a scene-confirmed alley. Operator then created a fresh empty .stop
marker. The callback logged requested=1 and restored=1 captured=1. Native Replay
Mission subsequently produced the second load_started/load_finished pair and the
same playable scene with **no additional save_load_call records**. The marker
was not deleted/rearmed. Native normal quit1563ms, child0/launcher0/profile0;
worker/audio errors empty. Muted/windowed DISPLAY2, two intro Escapes. No visual
model/network test enabled. This accepts the explicit opt-in stop path for this
one-game scenario, not arrival of event39 or DLL unload with calls in flight.

The separate checksum-failure/recovery batch is recorded below. This observation
remains default-off and provides no loaded-world/checkpoint/guest-apply proof.

## Actual checksum refusal, cancel and recovery

Native4876562, separate disposable profiles, approved seed/originals preserved.
Only one payload byte was flipped without updating the checksum; exact private
original bytes were retained outside that disposable profile.

- Session20261203-113326-621 changed the disposable seed before process startup.
  Continue selected a different known valid save and returned0. One load pair
  occurred, but the captured view was black/loading; do not claim alley/gameplay
  visual acceptance. This is not an actual negative return test. Explicit Stop
  restored1/captured1, normal quit1157ms, child0/launcher0/profile0.
- Session20261203-113438-677 started from a healthy isolated copy. Once the Story
  menu was ready, that session's own save was opened exclusively and changed.
  Continue and three further Enter attempts returned-3 four times, same callback
  owner. All four were BEFORE any load_started; epoch/load-start counters stayed0.
  The native warning was visually confirmed. Left/Enter and hover/Enter did not
  cancel: Enter retried. Native Escape cancelled and returned to the main menu.
  The disposable file was restored byte-for-byte from its own private backup;
  ordinary Continue then returned0, produced the first load pair and the alley
  with Vito/HUD. Stop restored1/captured5. Normal quit1641ms, child0/launcher0/
  profile0; worker/audio errors empty. Muted/windowed DISPLAY2 throughout.

This distinguishes failed read retries from successful engine load events, and
shows why pre-start checksum corruption can silently change the chosen input.
It does not prove every recovery branch, inner-layer restore, checkpoint identity,
full save format, host-issued attempt lifetime or network synchronization.

## Bounded offline verifier

`scripts/save_load_audit.py <private probe.log> --output <new private report.json>`
scans all source bytes (64MiB/4096-byte-line budgets), validates known rows,
sequence/capture bounds, integer/proof flags, callback counters and thread match.
It retains at most16 call records. Private JSON contains source hash/IDs/threads;
stdout contains aggregate counts only. Output uses exclusive creation; malformed
input produces no report. Existing source/report files are never overwritten.

Associations are **candidate log-order evidence**, not atomic snapshots or a
cross-thread causal clock. Only the latest unconsumed zero result from the owner
can associate with a same-thread load_started; nonzero/foreign reads invalidate
it. Same-counter/same-thread load_finished can complete that candidate pair.
A read cannot be reused for another load. Restored-original loads remain
unmatched. Missing/contended records may prevent association; the tool never
claims a complete event stream or world/checkpoint proof. One previously claimed
capture can finish after Stop (count is a snapshot); further late captures are
refused. EOF can leave a load/capture incomplete without inventing completion.

12 synthetic groups PASS, including four failures/cancel/recovery, wrong thread,
read reuse, interruption, malformed fields/counters, stop race contract, foreign
restoration, budgets/UTF8/BOM/digest and exclusive CLI privacy. Full Python125
PASS. All four actual logs audited: first batch3 candidate pairs/no restore;
explicit-stop batch1 candidate pair plus1 unmatched original-target load;
pre-start fallback1 pair/restore; late-corruption4 nonzero +1 zero/1 pair/restore.
No captures after restoration in these runs. Raw reports stay private.

Next owning-source target: correlate successful file input with stable story
DATA/INIT lifetime and inner restore failure/cancellation, then design an explicit
host-issued attempt scope. Keep checkpoint/world producer closed until that
physical evidence is reviewed; never publish from file return/counter/hash alone.


## Default-off two-game network regression

Native4876562 same runtime on both real clients on this PC, fixed100ms, pinned
coop-anything bad_wifi seed1003, owned isolated/muted/windowed DISPLAY2 sessions:
host20261203-115919-057; guest20261203-120000-684; replacement guest
20261203-120212-336. SAVE observation config absent and zero save_load rows in
all three. Guest D900ms, host D600ms, host pause2s/resume, guest normal quit and
rejoin. Replacement saw two busy/backoff cycles then ready; fresh remote poses
and the separated remote avatar were observed. Host and replacement guest both
visually showed the other model, not just an overlapping initial clone.

All seven model lifetimes balanced (host3/3, first guest2/2, replacement2/2).
Native quit1578/1656/1609ms respectively; every child/launcher0/profile0,
worker/audio errors empty. 529 delivery/timeline pairs (270/204/55), delay100ms,
history/peak<=8, interval/eviction bounds checked. Remote position spans reflected
both commanded movements; replacement's host was stationary after rejoin.
Relay forwarded3257c2s/4056s2c and dropped131c2s/176s2c; normal RPC shutdown exit0.

This is regression evidence that the observer integration with the new default-
off diagnostic preserved these visual-network paths. It is not two-PC Radmin,
controlled fixed/adaptive A/B, animation/combat/vehicle/campaign acceptance or a
smoothness/FPS measurement. Raw session/packet reports stay private.
