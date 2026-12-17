# Natural goal: owner-thread transition observed

## 2026-12-17: same-PC visual host, late guest, fresh guest

Local source 6eef9df (tree 46beb2a498081e8acf76b97cfa746af34dcc43c8),
unchanged runtime from 2e08dc4. Unpacked a single visual preview ZIP,
checked its 24 manifest entries and prepared both launcher roles. Ran the
packaged developer path `start-probe.ps1 -VisualNetwork -BackgroundVisualTest`,
not GUI clicks. Each guest explicitly named the concurrent host session.
One Windows boot, UDP 127.0.0.1:28960, windowed DISPLAY2, pre-armed per-process
mute and separate isolated profiles. Used only passive quest key 2 alongside
the visual session. SAVE/restore observation remained OFF in network mode.

- One host loaded and moved alone before guest A connected. The guest's
  ~76 s local pause withdrew visibility without disconnecting; host pose
  sampling continued and the host moved ~4.1 m. Models returned after resume.
  A separate distance withdrawal beyond 20 m was followed by a fresh bind
  within 18 m without another handshake.
- A quit, the same host continued, and a fresh guest B joined at the current
  host position. Host then quit normally; B received one `host_closed` and
  the launcher status reader retained it during retry. Delivery on a lost
  disconnect packet is not guaranteed. No GUI rendering claim.
- Across H/A/B the local visual create/release counts were 4/4, 3/3, 1/1.
  Each game/launcher pair exited 0/0; original profile changes 0.

For a private repeat, run `python scripts/joe_pair_audit.py HOST_LOG GUEST_LOG`
separately for A and B. Use closed single-load visual logs from the **same
Windows boot** only. Monotonic clocks on two PCs are unrelated. No raw rows
or absolute clock values are emitted. The tool requires one unambiguous
handshake within 1 s, same worker per process, one ordered load, two local
frames with continuous context, then one-to-one sample pairs within 250 ms.
It discards the pending frame on interruption, including pause, peer loss,
incomplete player context or scene exit. This is a conservative subset, not
a count of every frame or a proof of synchronized clocks or world identity.

| Connection | Pairs | Both active | State differed | Paused guest candidates ignored |
|---|---:|---:|---:|---:|
| A | 221 | 221 | 0 | 151 |
| B | 158 | 158 | 0 | 0 |

Both clients independently saw slot 5 active and older slot 3 done in the
same six-child shape. Neither client finished Joe here. Equal observations,
epoch counters and close timestamps do **not** link two physical loads to
one host attempt or identify a writable engine target. No guest goal HUD,
mission publication, guest apply, chapter pass or two-PC Radmin acceptance.

## 2026-12-17: one native Continue through Joe and the garage prompt

Two separate single-player runs, native source 0c09f66 (same tree as local
a17fca2); isolated approved save, windowed DISPLAY2, per-process mute armed
before launch. Network off. No teleport, goal write or cutscene skip.

- On both runs the HUD showed **Отправляйтесь к Джо**. A single request, SAVE
  read, outer call, load callbacks, current player and active six-slot history
  preceded the natural finish of the second same-name child (slot 5, not 3).
  The restore reducer reached phase 8 and the separate observation stream
  changed 0→1 once. The game played a cutscene, returned control and displayed
  **Следуйте за Джо в его гараж** with slot 6 (251010034) active. This records
  real activation, NOT completion of the garage objective.
- In the first run the two SAVE/restore monitors were removed after Joe but
  before the cutscene ended. The local transition was valid, and the next
  goal appeared 102.5 seconds later, but the longer route was rightly refused.
- In the second run both monitors stayed installed through the first two
  matching active garage observations. The delay was 103.031 seconds. Both
  slots were restored on request after these events. Both runs exited via
  normal quit, game/launcher 0/0, original profile changes 0, no avatar.
  No game was run with the subsequent terminal-pause guard in this change.

### Reproduce two separate test processes, not two games

1. Build with `tests/test-mission-enet.ps1 -Toolchain <pinned LLVM-MinGW>`.
   Run `python -B tests/run_joe_pair.py build/mission-enet/test_mission_enet-O2.exe`
   (repeat with O0). Synthetic fixtures need no private inputs.
2. For an owned **closed** log from an isolated combined Continue, first run
   `python -B scripts/joe_attempt_audit.py <private-log> --garage`. Add
   `--private-log <private-log>` to the pair command only if both monitors
   span the whole route. The stricter route checks each interim quest and
   corresponding script/player/control sample, stable chapter/part, load,
   local player, no pause/reload, cutscene lock and return. It rejects
   unexpected shapes rather than filling gaps; this is not a general parser
   for other saves or frame cadences. Only the host fixture receives the
   normalized local observations through private file-backed stdin.
3. Two distinct processes use ENet on an ephemeral loopback port, never
   Radmin or the installed game. Each has a separate journal/baseline. The
   host must receive each ACK before proceeding; the guest sees revision 1
   (Joe active), 2 (Joe done, next unknown), 3 (Joe done, garage active).
   In the second recording 210 snapshots replayed at O0/O2. Timestamps are
   relative; the fixture does not sleep for the cutscene. Its canonical ID
   mapping, fresh grant and simulated guest observations remain synthetic.
   The guest's own simulated local Joe remains ACTIVE. No HUD, engine change,
   unlock or reward on a guest is inferred from the journal.

### Independent replay of two isolated controls

Use `--synthetic-conflict` for a portable conflict case with no game input.
For two private closed local sessions, pass both `--private-log <host-probe>`
and `--guest-log <other-probe>` to the same script. The test-only reader
requires distinct isolated sessions under work/probe-sessions, normal exit,
preserved original profiles and one monitored Continue each. It checks all
three post-exit GSAV files per profile against the approved test archive and
requires one unique matching input candidate on each side. No extraction or
file transfer; paths, clock values, save IDs and digests are not emitted.
Even identical post-exit files cannot prove which bytes the engine consumed.

The later recording supplied all 210 host observations. The earlier one
supplied only its three independently rebased Joe frames, not its uncovered
garage result. The synthetic event schedule puts the guest's local terminal
ahead of receipt of host DONE. A conflicting ACTIVE display is refused,
then DONE can be read, then the stale local observation expires. The
replicated ledger still reaches revision 3 with exactly two entries.
O0/O2 passed. Not simultaneous games; no guest action was sent to the
host or applied in a game. The timeline, permissions and mapping remain
synthetic. These checks reject accidental capture reuse, not forgery.

`CoopJoeFollow` handles the later activation separately from a truly
simultaneous batch. It checks the six completed children against the host
terminal record, then requires two consecutive seven-child observations
with an independently supplied ID. Lost context or pauses during this
interval prevent a fabricated activation. Peer replacement under the same
verified host attempt preserves the journal but discards partial evidence.
A separate loopback fixture disconnects and rejoins during the simulated
cutscene and verifies recovery of DONE before the next activation.

Pause regression (fixture only): after ACK 2, event 34 and the next
follow-up previously cleared the ledger and reset the ACK to zero. A
terminal pause now records an explicit reason for closing local evidence.
The ledger survives pause/resume only for an already accepted result under
the same verified attempt. The test checks ACK 2, rejoin, a failed outcome,
and that an interrupted garage sample cannot be reused. Teardown, a new
request or grant loss still withdraws the old scope even after disarming.

The gameplay network remains unchanged and the diagnostic restore option
still forbids networking. Before production: supply independently verified
physical identity and per-instance grants on both actual games, exercise
withdrawal through loading and pause, then check the guest display and
native effect separately. Never treat this recording as a live authority.

## 2026-12-17: Joe host adapter and guest read model, NOT game apply

`src/coop/joe_attempt.c` is linked to the standalone mission ENet fixture,
not to the game's protocol-3 dispatcher. It consumes one live, same-owner
restore reducer and an **independent** grant for this load and goal instance.
The owner allocates a new host epoch at request, before SAVE reads. A local
generation alone cannot grant admission. The host journal must be separately
bound to an approved session/connection/world/epoch/key. A matched active
snapshot is mandatory. Resolve requires the precise last adjacent sample,
the same goal and ledger revision, and the current observation tick.
Failure cannot advance. Success with an independently mapped next goal can
commit both in one snapshot. In the recorded fragment we have no such next
mapping, so only the original goal is resolved. Missing approval or stale
sample on an armed attempt withdraws the model.

The caller must close the external send/receive gate and retire outstanding
network tickets on physical withdrawal. A local pump reset does not cancel a
queued ENet packet. On peer loss alone, retain the host journal and retire
transport only. Remap the guest's own local generation after a fresh baseline.
GuestStatus returns only the host record to display; a local active goal can
coexist with a host DONE record. No reward, new objective, native mutation or
engine success is inferred from a transport ACK. No live grant producer yet.

Reproduction:
1. `tests/test-mission-enet.ps1 -Toolchain <pinned LLVM-MinGW>` runs x86 O0/O2
   loopback with ordinary mission traffic and `--joe` synthetic snapshots.
2. Optional, private local evidence only:
   `python scripts/joe_replay_frames.py <private-probe.log> | <test_mission_enet.exe> --joe-frames`.
   The streaming auditor checks the entire log and requires one natural
   terminal transition, two preceding active observations, full slot history
   and consistent callbacks. The fixture validates name words independently.
   Three rows are a regression input, never canonical scope or new gameplay.

Both variants passed using synthetic authority and real loopback UDP. With
the Dec 3 owner samples 32–34, the isolated journal recorded ACTIVE→DONE once,
guest ACK revision 2, actual peer disconnect/reconnect and full recovery,
then ACTIVE in a simulated new attempt on the same save. Delayed old reliable
snapshot and ACK were rejected by both adapters. Failure and next-goal cases
are synthetic. x86 native build, test-probe, test-network and 196 Python tests
passed. No profiles or raw rows included. The later load trace and historical
goal were NOT from one run; do not report a verified physical checkpoint.

The Joe fixture also closes both endpoint gates and retires their tickets
on a real ENet guest disconnect. In one synthetic scenario, the host resolves
Joe and an independently supplied next goal offline. No send or new ACK is
possible then. Reconnecting with a new ticket, connection and baseline returns
revision 3 (DONE + ACTIVE). In another, while disconnected the host starts a
new simulated attempt on the same save. A late rejoin gets only the new
revision 1, then a fresh active frame and completion on that connection
advance to revision 2. The additional timing, next goal and guest loads are
synthetic even with `--joe-frames`; the active-pose field is not authority.
These scenarios passed O0/O2, not in-game.

### Same-window check for the next isolated run

Use `python scripts/joe_attempt_audit.py <private-probe.log>` on one closed
log recorded with chain, SAVE and named Joe observation together. The tool
checks bounded full input, separate record grammars, bracket order, owner,
mode, selected SAVE, timings and both stop counts. It requires an intact
six-child history (including FNV-1 name words), an active predecessor and
the reducer finish near that same transition without a pause or load.
`--frames` emits only the three rebased snapshots for local fixture replay
and refuses when no such interval exists. This is not authentication or
proof of physical identity. Do not concatenate sources.

The earlier Dec 17 single-client log correctly reported modes 2/1 active,
neither done. The older Dec 3 recording has the transition but no causal
load rows and was refused by the combined check. The separate historical
replay command above still works. No combined game pass is claimed.

## Accepted named owner observation, 2026-12-03

Nativebd046a9, isolated session20261203-014353-058. Quiet/windowed DISPLAY2,
ready mute watcher before launch, normal intro/menu/streets/doors/stairs. No
teleport, objective write, game setter or mission skip. Before the operator
created the empty arm marker, the log had zero quest samples despite navigation.
Capture then started with active slot5/state0; the next sample was UNCHANGED.

Sample33 ->34, both ordinary event3 on the same registered callback thread:
500ms apart, six children before/after, named goal0251010003 at slot5 changes
raw0 ->1. The production filter emits kind3 exactly once, agreeing with the
complete adjacent raw snapshots. The normal meeting/interior scene was visually
confirmed. The full1200-sample capture contains1200 OBSERVED groups on one
thread and exactly one terminal candidate, with no repeated completion later.
This accepts read-only owner observation/filter plumbing; it is NOT canonical
checkpoint/attempt/instance proof, world authority or mission game apply.

First native quit refused after foreground focus changed and sent no input.
After activating the observed owned game, normal exit1781ms; child/launcher0,
original profile changes0, audio/worker errors empty. No network peer or avatar
model was created in this observer run.

The long mixed probe log reached25473546 bytes after quest capture ended.
The old CLI8MiB whole-file reader refused it, leaving no report. A bounded
streaming scanner now validates the complete source (64MiB cap,4096-byte lines),
retains at most8MiB quest rows, preserves malformed known row prefixes and
hashes every scanned byte. It validated1164078 bytes of quest rows, all1200
complete groups and the single transition. Full Python85 tests PASS, including
23 auditor groups. Raw source/report/hash remain private. Ordinary telemetry
after budget exhaustion is not a rearmed capture or an active-game soak claim.

Next: establish canonical checkpoint/attempt and host-issued objective mapping
before wiring an event into the mission journal or applying it at a guest.

## Earlier external-only transition


2026-12-03, native85364df. Isolated quiet/windowed DISPLAY2 session
20261203-011219-643 loaded the supplied alley and reached Joe normally through
streets, both entrance doors and three staircase flights. No teleport, objective
write, native setter or mission skip. Reaching/interacting near Joe's apartment
started the normal Vito/Joe meeting cutscene, visually confirmed.

A guarded external C query trace sampled the named goal0251010003. Adjacent
valid snapshots550ms apart show raw state0 ->1 at the same selected slot5/name,
with six children before/after. This is read-only observation, not atomicity,
persistent instance/checkpoint identity or game-owner-thread acceptance.
Raw trace counts are recorded in the private report; no assets/logs are shipped.

The owner log had already exhausted its explicit1200 sample budget before the
apartment interaction:1200 complete groups/1182 observed, zero terminal candidates.
That proves bounded capture/stop and ordinary comparisons, NOT owner completion.
Full pinned build/test-probe, Python80 and focused O0/O2/PS7/PS5.1 checks PASS.
Normal exit1062ms, child/launcher0, original profile changes0, audio errors empty.
No network peer/model in this run. Repeat using the now-known route inside the
capture window before connecting any host event producer or guest game apply.

## Route learned through normal gameplay

Door threshold is approximately95/881/-19.6, facing west, beside the cafe.
Press E when its actual Open Door prompt appears and move through, then open
the inner double door above three steps to reach the staircase near86/880/-19.16.
The initial vestibule alone is not the full stairwell. Inner E interaction was
the missing step in the older attempt.

Stair flights alternate: west alongY878.7 toX76/Z-17.2; shift north toY880.8
at the west landing, then east toX84/Z-15.25; shift south toY878.9 and climb
west toX76/Z-13.3. Walk north along the third-floor hall, then east toward the
apartment near82.36/888.55/-13.32 and interact normally. Camera-relative keys
must be checked from the current view; these waypoints are not teleport commands.
Do not copy old PID/creation values or use coordinates as mission authority.

During the meeting cutscene, raw player XYZ stopped while the model moved under
script control. A cached player position cannot establish live control/physical
readiness. Canonical checkpoint/attempt and native ownership remain unresolved.

## Historical incomplete attempt

# Natural goal observation: incomplete

2026-12-02 follow-up to PR31. Natural goToJoe completion remains unverified;
do not turn these candidate reads into mission journal authority or game apply.

Actual isolated session20261202-154512-862 used immutable runtime0993b0c,
windowed DISPLAY2, owned audio watchdog ready before launch, two Escape intro
skips and normal Continue. Full owner log:240 complete samples,206 OBSERVED,
sample budget ended before the later interior navigation. Two private60s Python
traces were also collected. End-of-session external C still observes the active
goal; there is no accepted completion transition.

Normal gameplay reached and entered the correct vestibule after an E interaction
and fade. For future QA, the entrance is beside the cafe, approximately
X95/Y881/Z-19.6 facing west; the door interaction leads inside nearX94/Y881.
The existing GPS road point is not the door. Going directly diagonally from the
starting alley hits a storefront dead end: follow the main street west, turn
north at the nearby intersection, then approach the raised courtyard. A low
wall can be crossed with the game's Space prompt. The apparent three steps
at the back of the vestibule have not established the upstairs route.
Do not repeat blind movement toward a wall; observe layout/camera and retain
this incomplete result. No teleport, native objective write or mission skipping.

Normal exit1593ms, child/launcher0, original profile changes0; audio errors empty.
No peer/model or two-client campaign test in this session. Raw logs/traces stay
private. A clean exit does not make this natural-goal test pass.

## Guarded diagnostic input

native_input now also accepts m (map), space (the observed vault prompt), and
look_left/right/up/down. Camera actions send exactly one relative mouse move:
horizontal40 or vertical20 counts, no buttons/held keys and no hold argument.
Existing full-image/PID/creation/foreground guards remain before all input.
System focus can still change after a check; this is not an atomic input lease.
Map and vault were verified in the actual game, and small camera steps provided
usable bounded view changes. These are operator diagnostics, not an actor/AI API.

Compile helper separately with the pinned i686 compiler; run
scripts/test-native-input.ps1 -BuildDirectory <helper-output>. It exercises
all17 action parsers against its own non-Mafia PowerShell process and checks
refusal before input, plus invalid holds/actions. A full future portable build
must be rebuilt with provenance after this source change; old immutable game
runtime packages are not represented as containing the new helper.
