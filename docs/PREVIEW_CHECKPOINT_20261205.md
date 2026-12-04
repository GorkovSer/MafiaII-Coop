# Agreed local preview checkpoint, 2026-12-05

One complete ZIP contains the launcher, matching runtime, scripts and approved
control save. It is available locally for transfer to both players, not uploaded
as a GitHub release. No source-only archive or old release is substituted.

- Source:177d8149c46576d58a5f88f956cbcd94427f6b8f, branch
  codex/checkpoint-load-contract-20261205 (PR42), based on development9dfe1ee.
- ZIP:MafiaII-Coop-visual-preview-0.0.6-20261205-015849-760.zip
- SHA256:7da8f04a1c46982641600a54a547a471427a53cf8d36eb980bda078050af524a
- Manifest:24 files, visual-only-preview, module6/protocol3.
- Pinned game SHA256:
  16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f.

Native/runtime and frontend source inputs and artifact hashes match their
completed build provenance. Unchanged binaries were reused instead of rebuilt
for diagnostic Python/documentation changes. Packaging ran from the published
source commit in a clean checkout; staged files and newly extracted files match
the manifest. The final payload's24 distributed files exactly match those used
in the smoke below; only manifest source_commit changed from a local equivalent
commit to the published commit before producing the final ZIP.

## Checks and limitations

- Both host and guest PrepareOnly paths passed in the fresh installation, no
  game/network started and no original profile writes. Guest used a reserved
  documentation address purely for preparation; it is not a real connection.
- Actual observer session20261205-015522-999 launched the packaged runtime with
  an isolated profile on DISPLAY2/windowed, owned mute ready before launch,
  two Escape presses and normal Continue. Loaded scene visually confirmed.
  Normal quit1656ms, child/launcher0/profile0, audio/worker errors empty.
- Private native input helpers were added only for this QA and removed after
  exit. They are not distributed or required for manual play. Initial entry
  refused before input because the input helper is intentionally absent from
  the portable package; it was supplied for the guarded QA path only.
- GUI entrypoint exited0 and spawned its UI processes without bootstrap errors.
  Computer Use did not enumerate their windows, so fresh visual frontend
  acceptance is NOT claimed. UI-only test children were cleaned up; no game
  process was terminated forcibly. Prior user screenshot is historical evidence.
- No peer/avatar or new two-PC Radmin acceptance in this smoke. Current fixed/
  adaptive comparison and paired rejoin remain pending; no shared missions,
  combat, vehicles, animation or host-save transfer has been enabled.

Reproduce from that source with the pinned runtime/frontend builds and
scripts/package-visual-mvp.ps1, supplying BuildDirectory and FrontendDirectory.
ZIP hashes change on repackaging; compare each new archive to its own recorded
hash. Never combine EXE/DLL/scripts from separate packages. Logs remain private.

For users: same ZIP on both PCs, same host Radmin IPv4 in both launchers,
fixed UDP28960, same control scene via Continue. See TWO_PC_TEST.md.
The source changes remain in PR42 pending integration; publication is not merge.
