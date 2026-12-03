# Quest observation on the event thread

Opt-in private diagnostics, 2026-12-02. `quest_diagnostics.c` calls the existing
bounded C candidate reader from registered observer callbacks, below the
whole-EXE gate. Default is disabled; no gameplay, network or mission authority
changes. No retained engine pointers, API calls or writes to game memory.

`start-probe.ps1 -Observer -TestProfileFrom <id> -QuestObservationKey 2` creates
`quest-observe.ini` next to the private probe log. Other normal launch options
still apply. The observer waits to read until isolated-profile redirection is actually observed. Invalid/missing/overflowing keys refuse
startup; keys 0 and UINT32_MAX are valid candidates, not instance identities.

First registered callback pins the diagnostic thread with an interlocked claim.
Only that thread can sample on tick/tick_paused/no_game_tick, at most once per
500ms. Lifecycle transitions themselves do not read candidates. Shutdown or
240 samples ends observation; no automatic rearming on reload. Every sample
uses fresh local storage and zeros failures. Self ReadProcessMemory handles
unreadable/unmapped candidates without a VirtualQuery/memcpy race. It does not
make the multi-read snapshot atomic or defeat ABA/lifetime changes.

Private log groups: quest_observation header, zero or more quest_child rows,
quest_sample_end. Match sample numbers and advertised child count; incomplete
groups are not snapshots. Output preserves duplicate text/name values and raw
parent/child states. It must not be uploaded or used as physical world authority.

Build-probe now builds questcheck as a diagnostic tool and links the optional
observer. The portable ZIP does not distribute questcheck. Its command and
exit codes are unchanged. No launcher UI option is introduced.

Validation: new controller/configuration fixture and existing candidate reader
pass with pinned i686 Clang23.1.5 at O0/O2 and warnings-as-errors. Covers default
off, malformed keys, isolated profile refusal, thread exclusion, cadence, raw
duplicate history, read failure without stale children, budget, shutdown and
boundary keys. Full integration build, full test-probe suite (repeated after the startup fix) and Clang static analysis passed.

Next: naturally finish a goal while collecting the bounded owner-thread evidence. Establish checkpoint/attempt identity
before enabling journal/game apply. Campaign sync remains unimplemented.
Initial real launch refused before entry: Start checked redirection before the first folder query. Fixed by deferring the profile gate to Event; no diagnostic memory reads occur until redirection. Failed session 20261202-151736-139 is not gameplay acceptance.

## Actual game acceptance, 2026-12-02

Runtime source0993b0c; session20261202-151957-792. Windowed DISPLAY2,
client1280x720, audio watchdog ready before launch, scoped mute confirmed and
no audio errors. Isolated bundled save loaded normally; two native Escape
presses skipped intro, standard Enter sequence stopped at loading. Scene/HUD
confirmed visually. Pause and task restart confirmed through normal menus.

240 complete samples: 76 NOT_FOUND in menu, 164 OBSERVED, all from one thread
matching logged tick/pause/load callbacks. Events22/4/3:76/38/126. Observed
child count5/6 preserves restored history and later active child. After reload,
all6 ordered children, their raw states and opaque name pairs exactly matched
external questcheck and Python. Parent state also matched. The 240-sample limit
stopped collection while ordinary game telemetry continued. Load starts1->2,
mission epoch1 unchanged. Natural goal completion was not performed.

Normal guarded Alt+F4/Enter exited in1562ms, child/launcher exit0,
original_profile_changed_files0. No peer/model was created in this observation
session; it is not a two-client or campaign acceptance. No physical identity,
checkpoint authority, atomic snapshot/ABA protection or engine ownership claim.

scripts/quest_event_audit.py validates complete sample groups, unsigned bounds,
thread continuity, minimum cadence, failure clearing, sample order and terminal
budget marker. It refuses partial/duplicate/orphan groups instead of silently
accepting a damaged log. Eight unittest groups pass. Reproduce locally:

python -m unittest discover -s tests -p test_quest_event_audit.py
python scripts/quest_event_audit.py <private-probe.log> --output <new-private.json>

The output report contains raw candidates and stays private. Stdout is counts
only. Private runtime reports are under the session directory; no game assets,
raw reports or build products are committed. Fixed100 remains the default.
Named lookup follow-up and accepted one-game read-only smoke (2026-12-03):
see QUEST_NAME_LOOKUP.md. This does not establish a natural goal transition.
