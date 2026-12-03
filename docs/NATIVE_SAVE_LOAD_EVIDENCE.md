# Opt-in observation of native SAVE file reads

2026-12-03. Source/fixture stage: full DLL/game acceptance pending.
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
original function target; there is no engine-pointer retention, loaded-buffer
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
Launch guard matrix passed under PS7; native PS5.1/full runtime/test-probe and
actual game capture remain pending. The fixture is wired into build/test-probe.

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
