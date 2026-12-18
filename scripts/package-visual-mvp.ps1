param([string]$BuildDirectory='build/visual-network-20261124', [string]$OutputDirectory='dist',
      [string]$FrontendDirectory='build/launcher', [switch]$PrivateBuildOnly)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$commit=(& git -C $root rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0) {throw 'Source commit not available'}
$pending=@(& git -C $root status --porcelain --untracked-files=normal)
if($LASTEXITCODE -ne 0) {throw 'Cannot verify the source worktree'}
if($pending.Count) {throw 'Commit source changes before packaging so the manifest identifies the exact source'}
. (Join-Path $PSScriptRoot 'build-provenance.ps1')
. (Join-Path $PSScriptRoot 'package-archive.ps1')
. (Join-Path $PSScriptRoot 'check-player-native.ps1')
$runtimeRecord=Assert-CoopBuildProvenance -Root $root -OutputDirectory (Join-Path $root $BuildDirectory) -Kind runtime -Artifacts @('probe_launcher.exe','coop_observer.dll')
$frontendRecord=Assert-CoopBuildProvenance -Root $root -OutputDirectory (Join-Path $root $FrontendDirectory) -Kind frontend -Artifacts @('MafiaII-Coop.exe')
if($runtimeRecord.symbol_policy -cne 'player-stripped' -or $frontendRecord.symbol_policy -cne 'player-stripped'){
    throw 'Private diagnostic or unlabelled native build cannot be packaged; rebuild the player binaries without -KeepPrivateSymbols.'
}
foreach($name in @('coop_observer.dll','probe_launcher.exe')) {
    Assert-CoopPlayerImage (Join-Path (Join-Path $root $BuildDirectory) $name)
}
Assert-CoopPlayerImage (Join-Path (Join-Path $root $FrontendDirectory) 'MafiaII-Coop.exe')
$stamp=Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$stage=Join-Path $root "work/visual-package/$stamp/MafiaII-Coop-visual-preview"
if(Test-Path -LiteralPath $stage) {throw 'Package staging already exists; no overwrite performed'}
$files=@('scripts/coop-launcher.ps1','scripts/launcher-session.ps1',
    'scripts/launcher-diagnostics.ps1','scripts/launcher-status.ps1','scripts/launcher-game.ps1','scripts/launcher-guard.ps1','scripts/launcher-files.ps1',
    'scripts/start-visual-session.ps1','scripts/start-probe.ps1','scripts/host-checkpoint.ps1','scripts/prepare-host-continuation.ps1',
    'scripts/install-test-save.ps1','scripts/launch-result.ps1','scripts/visual-session-report.ps1',
    'testdata/story-save.zip','testdata/story-save.json',
    'third_party/enet/LICENSE','docs/VISUAL_MVP.md','docs/LAUNCHER.md','docs/TWO_PC_TEST.md')
if($PrivateBuildOnly) {
    # A build-verification archive, not a public release or a portable control save.
    # Keep only the public hash policy for a separately held, authorized test seed.
    $files=@($files | Where-Object {$_ -ne 'testdata/story-save.zip' -and $_ -notlike 'docs/*'})
    $files+='docs/JOE_PREVIEW_STATUS.md'
}
$binaryDirectory='build/visual-network-20261124'
$frontend=Join-Path (Join-Path $root $FrontendDirectory) 'MafiaII-Coop.exe'
if(!(Test-Path -LiteralPath $frontend -PathType Leaf)){throw 'Build the GUI entry point with scripts/build-launcher.ps1 before packaging'}
$expectedSource=@{}
foreach($file in $files) {
    $source=Join-Path $root $file
    if(!(Test-Path -LiteralPath $source -PathType Leaf)) {throw "Missing package input: $file"}
    $expectedSource[$file]=(Get-FileHash -LiteralPath $source).Hash.ToLowerInvariant()
}
foreach($name in @('probe_launcher.exe','coop_observer.dll')) {
    $source=Join-Path (Join-Path $root $BuildDirectory) $name
    if(!(Test-Path -LiteralPath $source -PathType Leaf)) {throw "Missing binary: $name"}
}
New-Item -ItemType Directory -Path $stage -Force | Out-Null
Copy-Item -LiteralPath $frontend -Destination (Join-Path $stage 'MafiaII-Coop.exe')
foreach($file in $files) {
    $destination=Join-Path $stage $file
    New-Item -ItemType Directory -Path (Split-Path $destination -Parent) -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $root $file) -Destination $destination
}
$files+='MafiaII-Coop.exe'
foreach($name in @('probe_launcher.exe','coop_observer.dll')) {
    $relative="$binaryDirectory/$name"; $destination=Join-Path $stage $relative
    New-Item -ItemType Directory -Path (Split-Path $destination -Parent) -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path (Join-Path $root $BuildDirectory) $name) -Destination $destination
    $files+=$relative
}
foreach($name in @('probe_launcher.exe','coop_observer.dll')) {
    $expected=@($runtimeRecord.artifacts | Where-Object {$_.name -ceq $name})[0].sha256
    $expectedSource["$binaryDirectory/$name"]=$expected
    if((Get-FileHash -LiteralPath (Join-Path $stage "$binaryDirectory/$name")).Hash.ToLowerInvariant() -cne $expected) {
        throw 'Runtime artifact changed while copying; package not created'
    }
}
$expectedSource['MafiaII-Coop.exe']=$frontendRecord.artifacts[0].sha256
if((Get-FileHash -LiteralPath (Join-Path $stage 'MafiaII-Coop.exe')).Hash.ToLowerInvariant() -cne $frontendRecord.artifacts[0].sha256) {
    throw 'Frontend artifact changed while copying; package not created'
}
$runtimeRecord | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $stage 'runtime-build-provenance.json') -Encoding UTF8
$frontendRecord | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $stage 'frontend-build-provenance.json') -Encoding UTF8
$files+=@('runtime-build-provenance.json','frontend-build-provenance.json')
$readme=@'
# Mafia II Coop: visual preview 0.0.6

One complete package: launcher, matching runtime, scripts and control save.
Exact source commit and file hashes: visual-preview-manifest.json.
Native build inputs/artifacts are checked during packaging. This does not prove
gameplay or two-PC acceptance of this exact archive; it is not a campaign release.
Russian step-by-step instructions: docs/TWO_PC_TEST.md.

Experimental fixed-scene preview: visible network model, movement and facing.
No walk animation, collision, combat, vehicles or shared story progress yet.
An earlier build passed two-client movement/pause/rejoin checks on one PC.
This new build still needs in-game acceptance. Both PCs must use the SAME ZIP:
the visual handshake checks the observer bytes even for equal version numbers.
Mission replay safely withdraws both models; restart the preview to reapprove.
Real two-PC/Radmin and sustained quality/FPS acceptance remain pending.

Both PCs need the pinned Mafia II Classic game and must be on the same Radmin VPN.
Extract into a short path such as C:\MafiaCoop; keep the entire folder layout.
Double-click MafiaII-Coop.exe to open the separate connection window, without CMD.
Choose host or guest, enter the HOST's Radmin IPv4, select the game folder,
then launch. The launcher always uses port 28960; there is no port selection.
Both players use the same HOST IP. No in-game menu is installed.
The draft launcher uses the same isolated-profile launch scripts below.
Original saves are not transferred; both choose Continue from the control save.
Closing the launcher leaves the game running. Exit Mafia II normally.
The Crash logs button opens work/crashlogs, even before starting a session.
Failure reports contain launcher/worker exceptions and session log paths;
native engine minidumps are not automatically collected. No monitor checkbox.

Command-line alternative: open PowerShell in this folder.

Host (use the Radmin IP assigned to the HOST computer):
  .\scripts\start-visual-session.ps1 -Role host -Address 26.X.X.X -GameDirectory 'C:\Games\Mafia II Classic'

The guest can start before the host or after the host loads the control save.
Guest (use that SAME host Radmin IP):
  .\scripts\start-visual-session.ps1 -Role guest -Address 26.X.X.X -GameDirectory 'C:\Games\Mafia II Classic'

Replace the example IP/path with the real values. Both players choose Continue
from the supplied fresh profile, then one player should step aside a few paces.
Original saves are separate. Stay in the initial
scene. Pausing withdraws the model and resuming restores it. Reloading/changing
the scene ends approval: close and restart the preview on both PCs.
The visual guest retries after a transport timeout or disconnect, with a
two-second delay between attempts. Old poses are cleared before reconnecting.
An observed protocol refusal blocks retries until the guest is restarted.
Reconnection never renews approval after reloading/changing the scene.

Use -SecondScreen to put the game on a second monitor. -PrepareOnly creates the
isolated profile and checks files without starting the game. Private diagnostics
are written under work/probe-sessions. This package contains no original game EXE
or game assets; the same previously authorized control save is included.

After closing the game, summarize a session without starting the game:
  .\scripts\visual-session-report.ps1 -SessionDirectory .\work\probe-sessions\SESSION_ID
The report summarizes evidence; an active session has no exit/save verdict.
'@
if($PrivateBuildOnly) {
    $readme=@'
MafiaII-Coop - private native build-verification preview only. Do not distribute.
This archive contains the actual x86 GUI entry point, observer runtime and launcher scripts.
It contains no game executable/assets, save archive, profile, raw log or dump.
It does not establish Windows gameplay, two-PC operation, shared objectives or a completed campaign.
Do not point the installer at a personal save. Running the controlled game scenario requires
an operator to supply the separately authorized, hash-matching test seed on the isolated test machine.
Without that seed this archive is for build/entry inspection, not for user gameplay.
'@
}
[IO.File]::WriteAllText((Join-Path $stage 'README.txt'),$readme,[Text.Encoding]::UTF8)
$files+='README.txt'
Assert-CoopBuildInputs $runtimeRecord.inputs @(Get-CoopBuildInputs $root runtime)
Assert-CoopBuildInputs $frontendRecord.inputs @(Get-CoopBuildInputs $root frontend)
$finalCommit=(& git -C $root rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0 -or $finalCommit -ne $commit) {throw 'Source commit changed while packaging'}
$finalPending=@(& git -C $root status --porcelain --untracked-files=normal)
if($LASTEXITCODE -ne 0 -or $finalPending.Count){throw 'Source worktree changed while packaging'}
$records=@(foreach($file in $files) {
    $path=Join-Path $stage $file
    $hash=(Get-FileHash -LiteralPath $path).Hash.ToLowerInvariant()
    if($expectedSource.ContainsKey($file) -and $hash -cne $expectedSource[$file]) {
        throw 'Staged payload differs from intended source; package not created'
    }
    [pscustomobject]@{path=$file;sha256=$hash;bytes=(Get-Item -LiteralPath $path).Length}
})
$manifest=[pscustomobject]@{schema=1;mode='visual-only-preview';module_version=6;protocol=3;
    build_directory=$binaryDirectory;source_commit=$commit;launcher_validation='unverified-user-test';files=$records}
if($PrivateBuildOnly) {
    $manifest.launcher_validation='private-build-only'
    $manifest | Add-Member -NotePropertyName test_profile_included -NotePropertyValue $false
}
# Include the manifest's own exact bytes as an out-of-band archive record.
$manifestName='visual-preview-manifest.json'
$manifestBytes=[Text.Encoding]::UTF8.GetBytes(($manifest | ConvertTo-Json -Depth 4)+[Environment]::NewLine)
[IO.File]::WriteAllBytes((Join-Path $stage $manifestName),$manifestBytes)
$digest=[Security.Cryptography.SHA256]::Create()
try {$manifestHash=[BitConverter]::ToString($digest.ComputeHash($manifestBytes)).Replace('-','').ToLowerInvariant()}
finally {$digest.Dispose()}
$archiveRecords=$records+@([pscustomobject]@{path=$manifestName;sha256=$manifestHash;bytes=$manifestBytes.Length})
$out=Join-Path $root $OutputDirectory
New-Item -ItemType Directory -Path $out -Force | Out-Null
$flavor=if($PrivateBuildOnly){'private-build-only'}else{'visual-preview'}
$zip=Join-Path $out "MafiaII-Coop-$flavor-0.0.6-$stamp.zip"
$zipHash=New-CoopPreviewArchive $stage $zip $archiveRecords
[pscustomobject]@{archive=$zip;sha256=$zipHash;
    stage=$stage;file_count=$records.Count;source_commit=$commit}
