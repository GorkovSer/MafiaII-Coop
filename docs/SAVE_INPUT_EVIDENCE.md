# SAVE input evidence, not loaded-world authority

2026-12-03. Native5bbe5f6 remains unchanged; new Python diagnostics read files
or the retained read-only process handle. No additional hooks/game API calls,
engine writes, host checkpoint producer or guest apply are introduced.

## Pinned native route

Backend0x190c6b4 slot+0x14 is0x11c3340, called before the SAVE service reader.
It opens the selected file, reads the last four bytes and checks read counts,
loads the header/payload and verifies a checksum through0x1871fe0. That method
starts5381, multiplies by33 and adds each **sign-extended byte**, wrapping32bits.
It compares against a supplied4-byte word. This is not unsigned-byte DJB2,
cryptographic authentication or a full inner-format validator.

Backend init0x11bf960 and service init0x11ca2ee both assign their stream pointer
to `[0x1ac0c44]+0x20`. The shared owner is allocated64bytes, containing two
32-byte streams initialized by0x18234f0. Exact stream vtable is0x192dde0.
Data getter0x11bb820 reads+4; cursor getters use `(word_at_8<<5)+bit_at_c`.
**+0x10 is allocation capacity in bits**, rounded/grown by0x183d5f0. It is not
the loaded file's payload size. Do not hash capacity bytes or interpret the
extra allocated tail as serialized input. New source fingerprints PASS against
the complete pinned EXE; addresses are evidence for this image only.

## Offline envelope checker

```powershell
python -B scripts/audit_save_envelope.py <private-savN.dat> --output <new-private-report.json>
```

The checker accepts a diagnostic maximum16MiB, GSAV/version24 or25, an opaque
32-byte name and raw candidate ID prefix, plus checksum word/trailing length4.
It verifies the signed-byte checksum over everything preceding the eight-byte
footer and records separate SHA256 of the complete file and that payload.
It does not parse every serialized header field/object/layer, authenticate a
sender, establish save compatibility or prove that the game loaded this file.
`envelope_verified=true` keeps `full_format_verified=false` and
`loaded_world_verified=false`. Version25 is synthetic/static coverage only.
Report creation is exclusive; invalid inputs produce no new report, and an
existing report/source is preserved. Candidate ID and digests stay private.

Approved testdata/story-save.zip: sav1.dat575928bytes, sav100.dat214634bytes,
sav200.dat468794bytes all passed, version24. Signed-byte checksum matched each;
the unsigned-byte variant did not. No other profile/saves were published.

## Passive stream reader and optional one-shot digest

`save_stream_audit.inspect_save_stream` reads three roots, verifies disjoint
owners, exact service/backend vtables and both bindings to the shared stream.
It validates capacity/cursor arithmetic and rereads all headers/roots. Default
cost is at most12 reads/120bytes; it does not read the data buffer. Unknown,
short, overlapping, visibly changed or over-budget observations leave no partial
candidate fields. Rereads are not atomicity, engine references or ABA protection.

`inspect_runtime` includes this shape in its ordinary private story trace.
The explicit `--save-consumed-prefix` option instead performs a **one-shot**
digest of `ceil(cursor_bits/8)` bytes, twice, capped at2MiB. It refuses combination
with position/story sampling before process access to avoid repeated large reads.
The last byte may contain bits beyond the cursor; the digest is defined over
those exact rounded bytes. Empty cursor yields no digest. Private result names
it `consumed_prefix_sha256`, not a checkpoint key. Public output exposes only
status and false proof flags; no buffer addresses, candidate ID or digest.

```powershell
# With a known owned PID/creation, pinned game image and isolated profile:
python -B scripts/inspect_runtime.py <PID> --output <new-private-report.json> --save-consumed-prefix
```

The process path/full image hash and retained handle are checked by the caller.
Neither the prefix digest nor cursor supplies a current load/attempt binding.
The buffer can remain stale or be reused by later save work. These observations
must not open a mission/physical authority gate.

## One-game observation

Session20261203-104504-867: isolated approved alley, windowed DISPLAY2, mute
watcher ready before launch and muted exact PID, two native Escape intro skips.
Ordinary Continue3keys stopped at load_started1039ms, player telemetry2480ms;
loaded Vito/alley/HUD visually confirmed. No avatar/network peer in this run.

20s/20ms trace:966 samples,12 retained, stop=duration. Capacity remained
14400800bits. Cursor advanced0 ->4607359bits; one visibly changing header was
rejected with status changed and cleared fields. After loading, a separate
one-shot read produced575920bytes whose SHA256 **exactly matched the verified
sav1.dat payload**. Cursor was one bit short of that rounded byte length;
capacity corresponds to1800100bytes, so hashing the whole allocation would
have included1224180 unrelated tail bytes. sav100/sav200 payload hashes did
not match. All payload_extent_verified/loaded_world_verified flags remain false.

Normal exit1609ms, child/launcher0, original_profile_changed_files0;
stream/worker/audio stderr empty. Raw reports/digests remain private. This is
one read-only correlation of consumed prefix to known input in one game, not
a canonical checkpoint or attempt producer, two-client agreement or campaign.

Synthetic coverage:7 envelope groups and11 stream/prefix groups (signed bytes,
tampering/recomputed checksum limits, exact budgets, short/changing memory,
root/header aliasing and overflow, private/exclusive output). Prior story
fixture and full113 Python tests PASS. Native fingerprint audit PASS. No native
rebuild is needed for these Python-only changes.

## Repeat/menu/Continue batch, 2026-12-03

Session20261203-105212-223, unchanged native5bbe5f6 and this Python source67ff037,
same isolated/quiet/windowed setup. Five exclusive one-shot captures:

| Point | game_open | Cursor bits | Prefix bytes | Payload match |
| --- | --- | --- | --- | --- |
| Initial menu | false | 0 | none | none |
| First Continue | true | 4607359 | 575920 | sav1 |
| Native Replay Mission | true | 4607359 | 575920 | sav1 |
| Returned main menu | false | 4607359 | 575920 | sav1 |
| Continue again | true | 4607359 | 575920 | sav1 |

All four nonempty digests were identical. Native Replay Mission used the normal
pause menu/confirmation, not a script call. Local load_starts advanced1->2 while
epoch stayed1; returning to menu withdrew loaded/initialized, and another Continue
advanced load_starts3/epoch2. These counters describe observed local callbacks,
not canonical generations. The unchanged digest in the visually confirmed main
menu is a **real stale-buffer counterexample** to using digest as world readiness.
Game-open alone also stayed true during in-place replay, so it cannot prove a
new attempt either. Every proof flag remained false throughout.

Bounded20ms traces: replay30s1447samples/19retained; menu30s1459/6;
Continue20s966/14; all stop=duration. Quest audit read the complete375816-byte
log:240 complete groups,214 OBSERVED,0 terminal candidates. Its budget ended
before the final Continue, so this is not quest-filter acceptance of that third
load. Source snapshots/digests/reports remain private. Normal process exit,
child/launcher0/profile0, worker/audio/trace stderr empty; no avatar created.

Next: correlate failed/aborted load and save overwrite with an actual native
file-read completion record, owner lifecycle, input identity and stale buffers.
Then determine a host-issued attempt generation and a verified physical scope.
Do not publish mission events or bind scopes from the cursor/digest alone.
