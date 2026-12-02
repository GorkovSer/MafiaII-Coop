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
