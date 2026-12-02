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
boundary keys. Full integration build, full test-probe suite and Clang static analysis passed. Real game is
pending below; do not equate the injected thread fixture with owner acceptance.

Next: compare complete owner-thread observations against external C/Python on
load/reload, then naturally finish a goal. Establish checkpoint/attempt identity
before enabling journal/game apply. Campaign sync remains unimplemented.
Initial real launch refused before entry: Start checked redirection before the first folder query. Fixed by deferring the profile gate to Event; no diagnostic memory reads occur until redirection. Failed session 20261202-151736-139 is not gameplay acceptance.
