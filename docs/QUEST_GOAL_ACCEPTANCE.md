# Natural goal: external transition observed; owner confirmation pending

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
