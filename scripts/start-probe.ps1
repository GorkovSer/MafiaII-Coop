param([Parameter(Mandatory=$true)][string]$GameDirectory, [switch]$WaitForExit,
      [switch]$Observer, [switch]$RequireApprovedCheckpointInputs, [switch]$RequireClosedHostCheckpoint, [switch]$BackgroundVisualTest, [string]$BuildDirectory = 'build/probe', [switch]$SecondScreen, [switch]$Windowed,
      [ValidateSet('off','host','guest')][string]$NetworkRole='off',
      [string]$Address='127.0.0.1', [ValidateRange(1,65535)][int]$Port=28960,
      [ValidatePattern('^\d{8}-\d{6}-\d{3}$')][string]$TestProfileFrom,
      [string]$SessionInfoPath, [uint32]$QuestObservationKey,
      [ValidatePattern('^[A-Za-z0-9_.:-]{1,128}$')][string]$QuestObservationName,
      [ValidateRange(1,1200)][uint32]$QuestObservationSamples=240,
      [switch]$QuestObservationDeferred, [switch]$EnableHostJoeSpectator,
      [switch]$SaveLoadObservation,
      [switch]$RestoreObservation,
      [switch]$RestoreRequestObservation,
      [switch]$RestoreChainObservation,
      [ValidateSet('fixed','adaptive')][string]$AvatarInterpolation='fixed',
      [switch]$ContinueMainStory, [switch]$TestModelClone, [switch]$TestHuman,
      [switch]$TestScriptMove, [switch]$TestVisualAvatar, [switch]$VisualNetwork,
      [ValidatePattern('^[A-Za-z0-9_.-]{1,64}$')][string]$VisualScene='classic-alley-mvp-v1',
      [ValidatePattern('^\d{8}-\d{6}-\d{3}$')][string]$ConcurrentHostSession)
$ErrorActionPreference = 'Stop'
$NetworkRole=$NetworkRole.ToLowerInvariant()
if($EnableHostJoeSpectator -and (!$Observer -or !$TestProfileFrom -or !$VisualNetwork -or
    $NetworkRole -eq 'off' -or $QuestObservationKey -ne 2)) {
    throw 'Host Joe spectator requires an isolated visual-network session and quest key 2; no game started'
}
if($PSBoundParameters.ContainsKey('QuestObservationName') -and !$PSBoundParameters.ContainsKey('QuestObservationKey')) {
    throw 'A named observation requires QuestObservationKey; no game started'
}
if($PSBoundParameters.ContainsKey('QuestObservationSamples') -and !$PSBoundParameters.ContainsKey('QuestObservationKey')) {
    throw 'A custom observation budget requires QuestObservationKey; no game started'
}
if($QuestObservationDeferred -and !$PSBoundParameters.ContainsKey('QuestObservationKey')) {
    throw 'Deferred observation requires QuestObservationKey; no game started'
}
if($AvatarInterpolation -eq 'adaptive' -and !$VisualNetwork) {
    throw 'Adaptive avatar presentation requires visual network diagnostics; no game started'
}
if($PSBoundParameters.ContainsKey('QuestObservationKey') -and (!$Observer -or !$TestProfileFrom)) {
    throw 'Quest observation requires an isolated observer profile; no game started'
}
if($SaveLoadObservation -and (!$Observer -or !$TestProfileFrom)) {
    throw 'Save-load observation requires an isolated observer profile; no game started'
}
if($RestoreChainObservation -and ($RestoreObservation -or $RestoreRequestObservation)) {
    throw 'Select one restore observation point'
}
if($RestoreChainObservation) {
    $RestoreObservation=$true
    $SaveLoadObservation=$true
}
if($RestoreRequestObservation -and $RestoreObservation) { throw 'Select one restore observation point' }
if($RestoreRequestObservation) { $RestoreObservation=$true }
if($RestoreObservation -and (!$Observer -or !$TestProfileFrom -or $NetworkRole -ne 'off' -or
    $BackgroundVisualTest -or $ContinueMainStory -or $TestModelClone -or $TestHuman -or
    $TestScriptMove -or $TestVisualAvatar -or $VisualNetwork -or $ConcurrentHostSession)) {
    throw 'Restore observation requires isolated observer with networking and native tests off; no game started'
}
if($RequireApprovedCheckpointInputs -and (!$VisualNetwork -or !$Observer -or !$TestProfileFrom)) {
    throw 'Approved checkpoint staging requires an isolated visual control profile'
}
if($RequireClosedHostCheckpoint -and (!$Observer -or !$WaitForExit -or !$TestProfileFrom -or $RequireApprovedCheckpointInputs -or $NetworkRole -ne 'off' -or
    $VisualNetwork -or $ConcurrentHostSession -or $BackgroundVisualTest -or $TestVisualAvatar -or $ContinueMainStory -or $TestModelClone -or
    $TestHuman -or $TestScriptMove -or $SaveLoadObservation -or $RestoreObservation -or $PSBoundParameters.ContainsKey('QuestObservationKey'))) {
    throw 'Closed-host continuation is strictly offline with an isolated profile and ordinary manual Continue'
}
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'launch-result.ps1')
. (Join-Path $PSScriptRoot 'launcher-files.ps1')
if($RequireClosedHostCheckpoint){
    . (Join-Path $PSScriptRoot 'host-checkpoint.ps1')
    $offlineOriginals=@(Get-CoopCleanOfflinePaths)
    $offlinePackage=Get-CoopOfflinePackage $root
    if($BuildDirectory -cne $offlinePackage.build){throw 'Use the exact packaged offline runtime'}
    Confirm-CoopHostOriginBuild $root $TestProfileFrom $offlinePackage
}
$exe = Join-Path $GameDirectory 'pc/mafia2.exe'
$expected = '16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f'
if ((Get-FileHash -LiteralPath $exe).Hash.ToLowerInvariant() -ne $expected) {
    throw 'Unknown game executable. Audit the new build before probing; no game started.'
}
$games=@(Get-Process mafia2 -ErrorAction SilentlyContinue)
if($ConcurrentHostSession) {
    if(!$Observer -or !$VisualNetwork -or !$TestProfileFrom -or $NetworkRole -ne 'guest' -or
       $games.Count -ne 1 -or $games[0].Path -ne $exe){throw 'Second-client diagnostic requires one owned isolated visual host'}
    $hostRoot=Join-Path $root "work/probe-sessions/$ConcurrentHostSession"
    $hostLog=Get-Content -LiteralPath (Join-Path $hostRoot 'probe.log') -Raw
    $logAge=((Get-Item -LiteralPath (Join-Path $hostRoot 'probe.log')).CreationTimeUtc-$games[0].StartTime.ToUniversalTime()).TotalSeconds
    $hostConfig=Get-Content -LiteralPath (Join-Path $hostRoot 'coop-session.ini') -Raw
    if($logAge -lt 0 -or $logAge -gt 30 -or $hostLog -notmatch "(?m)^process_id=$($games[0].Id)\r?$" -or
       $hostLog -notmatch '(?m)^profile_local_appdata_redirected=1\r?$' -or
       $hostConfig -notmatch '(?m)^role=host\r?$' -or $hostConfig -notmatch '(?m)^visual_only=1\r?$') {
        throw 'Existing game is not the isolated visual host named by the diagnostic'
    }
} elseif($games.Count){throw 'Close existing Mafia II before starting this probe.'}
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$local = Join-Path $root "work/probe-sessions/$stamp"
if(Test-Path -LiteralPath $local){throw 'Fresh launch session required; no files overwritten'}
if($VisualNetwork -and (!$Observer -or !$TestProfileFrom -or $NetworkRole -eq 'off' -or
    $TestHuman -or $TestScriptMove -or $TestModelClone -or $ContinueMainStory -or $TestVisualAvatar)) {
    throw 'Visual network requires an isolated observer profile, host/guest role and no native diagnostics'
}
if($TestVisualAvatar -and (!$Observer -or !$TestProfileFrom -or $NetworkRole -ne 'off' -or
    $TestHuman -or $TestScriptMove -or $TestModelClone -or $ContinueMainStory)) {
    throw 'Visual avatar test requires an isolated observer profile, networking off and no other native tests'
}
if($BackgroundVisualTest -and (!$Observer -or !$VisualNetwork -or !$TestProfileFrom)){throw 'Background diagnostic requires isolated visual networking'}
New-Item -ItemType Directory -Path $local -Force | Out-Null
if($RestoreObservation) {
    $restorePoint=if($RestoreChainObservation) { 'chain' } elseif($RestoreRequestObservation) { 'request' } else { 'outer' }
    "[restore_observation]`r`npoint=$restorePoint`r`nenabled=1`r`ncapture_limit=8`r`n" |
        Set-Content -LiteralPath (Join-Path $local 'restore-observe.ini') -Encoding ascii
}
if($SaveLoadObservation) {
    "[save_load_observation]`r`nenabled=1`r`ncapture_limit=8`r`n" |
        Set-Content -LiteralPath (Join-Path $local 'save-load-observe.ini') -Encoding ascii
}
if($PSBoundParameters.ContainsKey('QuestObservationKey')) {
    $nameSetting=if($PSBoundParameters.ContainsKey('QuestObservationName')){"candidate_name=$QuestObservationName`r`n"}else{''}
    $deferredSetting=[int][bool]$QuestObservationDeferred
    "[quest_observation]`r`nenabled=1`r`ncandidate_key=$QuestObservationKey`r`nsample_limit=$QuestObservationSamples`r`ndeferred=$deferredSetting`r`n$nameSetting" |
        Set-Content -LiteralPath (Join-Path $local 'quest-observe.ini') -Encoding ascii
}
if($SessionInfoPath) {
    Write-CoopRunJson $SessionInfoPath @{schema=1;session_id=$stamp}
}
if($BackgroundVisualTest){[IO.File]::WriteAllText((Join-Path $local 'background-test.ini'),"[test]`r`nbackground_visual_client=1`r`n",[Text.Encoding]::ASCII)}
if($ConcurrentHostSession){
    [IO.File]::WriteAllText((Join-Path $local 'instance-test.ini'),"[test]`r`nsecond_visual_client=1`r`n",[Text.Encoding]::ASCII)
}
if($TestVisualAvatar) {
    [IO.File]::WriteAllText((Join-Path $local 'visual-test.ini'),"[test]`r`nvisual_once=1`r`n",[Text.Encoding]::ASCII)
}
if($TestScriptMove -and (!$TestHuman -or $NetworkRole -ne 'off')) {
    throw 'Script movement acceptance requires the isolated Human test with networking off'
}
if($TestHuman) {
    if(!$Observer -or !$TestProfileFrom -or $TestModelClone){throw 'Human test requires observer, isolated profile and no simultaneous model-only test'}
    $scriptMoveValue=[int][bool]$TestScriptMove
    [IO.File]::WriteAllText((Join-Path $local 'human-test.ini'),"[test]`r`nhuman_once=1`r`nscript_move_once=$scriptMoveValue`r`n",[Text.Encoding]::ASCII)
}
if($TestModelClone) {
    if(!$Observer -or !$TestProfileFrom){throw 'Model clone test requires observer and an explicit isolated test profile'}
    [IO.File]::WriteAllText((Join-Path $local 'model-test.ini'),"[test]`r`nclone_once=1`r`n",[Text.Encoding]::ASCII)
}
if($ContinueMainStory) {
    if(!$Observer -or !$TestProfileFrom){throw 'Continue test requires observer and an explicit earlier test profile'}
    [IO.File]::WriteAllText((Join-Path $local 'story-test.ini'),"[test]`r`ncontinue_main_story=1`r`n",[Text.Encoding]::ASCII)
}
if($NetworkRole -ne 'off') {
    if(!$Observer) {throw 'Network telemetry requires observer build'}
    $ini=Get-CoopSessionNetworkIni $NetworkRole $Address $Port ([bool]$VisualNetwork) $VisualScene $AvatarInterpolation ([bool]$EnableHostJoeSpectator)
    [IO.File]::WriteAllText((Join-Path $local 'coop-session.ini'),$ini,[Text.Encoding]::ASCII)
}
# Private data stays in ignored work; absence is recorded, never fabricated.
if($RequireClosedHostCheckpoint) {
    # Known folders were fetched with DoNotVerify once for this process. Do
    # not reopen shell folders, enumerate personal data, or run backup code.
    $candidates=$offlineOriginals
    Assert-CoopOfflineOriginalsAbsent $candidates
    $saveState=@(foreach($p in $candidates){[pscustomobject]@{Path=$p;Present=$false}})
} else {
    $candidates = @(
        (Join-Path $env:LOCALAPPDATA '2K Games/Mafia II'),
        (Join-Path $env:APPDATA '2K Games/Mafia II'),
        (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games/Mafia II')
    )
    $saveState = @()
    for ($i=0; $i -lt $candidates.Count; $i++) {
        $present = Test-Path -LiteralPath $candidates[$i]
        $saveState += [pscustomobject]@{Path=$candidates[$i];Present=$present}
        if ($present) { Copy-Item -LiteralPath $candidates[$i] -Destination (Join-Path $local "save-backup-$i") -Recurse }
    }
}
$saveState | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $local 'save-locations.json')
function Get-OriginalProfileHashes {
    if($RequireClosedHostCheckpoint){Assert-CoopOfflineOriginalsAbsent $candidates;return @{}}
    $result = @{}
    for ($i=0; $i -lt $candidates.Count; $i++) {
        if (Test-Path -LiteralPath $candidates[$i]) {
            Get-ChildItem -LiteralPath $candidates[$i] -File -Recurse | ForEach-Object {
                $key = "$i/" + $_.FullName.Substring($candidates[$i].Length+1)
                $result[$key] = (Get-FileHash -LiteralPath $_.FullName).Hash
            }
        }
    }
    return $result
}
$profileBefore = Get-OriginalProfileHashes
$profileBefore | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $local 'original-profile-before.json')
if ($Observer) {
    $profileRoot = Join-Path $local 'profile-localappdata'
    $profileParent = Join-Path $profileRoot '2K Games'
    if(!$RequireApprovedCheckpointInputs -and !$RequireClosedHostCheckpoint){New-Item -ItemType Directory -Path $profileParent -Force | Out-Null}
    $profileSource=if($TestProfileFrom) {
        Join-Path $root "work/probe-sessions/$TestProfileFrom/profile-localappdata/2K Games/Mafia II"
    } else {$candidates[0]}
    if(!$RequireApprovedCheckpointInputs -and !$RequireClosedHostCheckpoint -and $TestProfileFrom -and !(Test-Path -LiteralPath $profileSource)){throw 'Earlier test profile not found'}
    if($RequireApprovedCheckpointInputs) {
        $controlSet=Get-CoopApprovedControlSet $root
        Copy-CoopApprovedControl $root $TestProfileFrom $stamp $controlSet
    } elseif($RequireClosedHostCheckpoint) {
        $controlSet=Get-CoopApprovedControlSet $root
        $closedExpected=Copy-CoopClosedHostCheckpoint $root $TestProfileFrom $stamp $controlSet
    } elseif (Test-Path -LiteralPath $profileSource) {
        Copy-Item -LiteralPath $profileSource -Destination (Join-Path $profileParent 'Mafia II') -Recurse
    }
    if ($SecondScreen -or $Windowed) {
        $videoPath = Join-Path $profileParent 'Mafia II/Saves/videoconfig.cfg'
        $video = (Get-Content -LiteralPath $videoPath -Raw).Trim() -split '\s+'
        if ($video.Count -ne 8 -or @($video | Where-Object {$_ -notmatch '^-?\d+$'}).Count) {
            throw 'Unknown video configuration; no game launched'
        }
        $video[0]='0'; $video[1]='0'; $video[2]='1280'; $video[3]='720'; $video[4]='0'
        [IO.File]::WriteAllText($videoPath, ($video -join ' '), [Text.Encoding]::ASCII)
    }
}
if ($SecondScreen -and !$Observer) { throw 'Second-screen tests require isolated observer profile' }
if ($Windowed -and !$Observer) { throw 'Windowed tests require isolated observer profile' }
Get-ChildItem -LiteralPath (Join-Path $GameDirectory 'pc') -File |
    Where-Object Extension -in '.exe','.dll','.asi','.ini','.cfg' |
    Get-FileHash | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $local 'baseline-hashes.json')
$launcher = Join-Path (Join-Path $root $BuildDirectory) 'probe_launcher.exe'
$dllName = if ($Observer) { 'coop_observer.dll' } else { 'coop_probe.dll' }
$dll = Join-Path (Join-Path $root $BuildDirectory) $dllName
$log = Join-Path $local 'probe.log'
$extra = @('--user')
if ($WaitForExit) { $extra += '--wait' }
if ($Observer) { $extra += '--early' }
if ($SecondScreen) { $extra += '--monitor2' }
Write-CoopSessionPhase $SessionInfoPath 'game_starting' $stamp
if($RequireApprovedCheckpointInputs) {
    $deployed=Get-CoopDeployedControlProfile $root $stamp
    Test-CoopControlTree $deployed $controlSet -WindowAdjusted
    $receiptText=ConvertTo-Json -InputObject ([ordered]@{schema=1;approved_checkpoint_inputs_verified=$true;
        verified_nonvideo_files=6;engine_load_verified=$false;shared_attempt_verified=$false})
    $receiptFile=[IO.File]::Open((Join-Path $local 'checkpoint-input.json'),[IO.FileMode]::CreateNew,
                                 [IO.FileAccess]::Write,[IO.FileShare]::None)
    try {
        $receiptBytes=[Text.Encoding]::UTF8.GetBytes($receiptText);$receiptFile.Write($receiptBytes,0,$receiptBytes.Length)
    } finally {$receiptFile.Dispose()}
}
if($RequireApprovedCheckpointInputs -and $NetworkRole -ceq 'host' -and (Test-Path -LiteralPath (Join-Path $root 'visual-preview-manifest.json'))) {
    # A different/incomplete development bundle can still run the fixed
    # preview; it cannot later be accepted as an exact offline continuation.
    try {
        . (Join-Path $PSScriptRoot 'host-checkpoint.ps1')
        $origin=Get-CoopOfflinePackage $root
        if($origin.build -ceq $BuildDirectory) {
            Write-CoopRunJson (Join-Path $local 'host-origin-build.json') @{schema=1;source=$origin.source;runtime=$origin.runtime;launcher=$origin.launcher}
        }
    } catch {}
}
if($RequireClosedHostCheckpoint) {
    Assert-CoopOfflineOriginalsAbsent $offlineOriginals
    $actualBuild=Get-CoopOfflinePackage $root
    Confirm-CoopHostOriginBuild $root $TestProfileFrom $actualBuild
    if($actualBuild.build -cne $BuildDirectory -or (Test-Path -LiteralPath (Join-Path $local 'coop-session.ini'))) {
        throw 'Continuation must retain the exact packaged engine helpers and no peer configuration'
    }
    $deployed=Get-CoopDeployedControlProfile $root $stamp
    Test-CoopControlTree $deployed $closedExpected -WindowAdjusted -MaxEntryBytes 16777216
    $originDigest=$closedExpected.source_manifest_sha256
    if((Get-CoopFrozenManifestHash $root $TestProfileFrom) -cne $originDigest){throw 'The source checkpoint changed during preparation'}
    Write-CoopRunJson (Join-Path $local 'host-origin-build.json') @{schema=1;source=$actualBuild.source;runtime=$actualBuild.runtime;launcher=$actualBuild.launcher}
    Write-CoopRunJson (Join-Path $local 'offline-host-launch.json') @{schema=1;from_run=$TestProfileFrom;input_manifest_sha256=$originDigest;
        verified_nonvideo_files=6;role='isolated-host-offline';network_admitted=$false;game_load_verified=$false}
}
& $launcher $exe $dll $log @extra | ForEach-Object {
    if($_ -match '^probe_loaded pid=\d+ log_written=1$') {
        Write-CoopSessionPhase $SessionInfoPath 'game_running' $stamp
    }
    $_
} | Tee-Object -FilePath (Join-Path $local 'launcher-output.txt')
$launchExit = $LASTEXITCODE
Write-CoopSessionPhase $SessionInfoPath 'verifying_profile' $stamp
$profileAfter = Get-OriginalProfileHashes
$profileAfter | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $local 'original-profile-after.json')
$profileChanges = @(@($profileBefore.Keys) + @($profileAfter.Keys) | Sort-Object -Unique | Where-Object {
    $profileBefore[$_] -ne $profileAfter[$_]
})
[pscustomobject]@{WaitedForExit=[bool]$WaitForExit; ChangedFiles=$profileChanges.Count} |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $local 'original-profile-comparison.json')
$launcherText = Get-Content -LiteralPath (Join-Path $local 'launcher-output.txt') -Raw
Get-CoopLaunchResult -LauncherOutput $launcherText -LauncherExit $launchExit `
    -WaitedForExit ([bool]$WaitForExit) -OriginalProfileChanges $profileChanges.Count |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $local 'launch-result.json')
if ($profileChanges.Count) { throw (New-CoopSessionFailure 'original_profile_changed' "Original profile changed; inspect private backups in $local. No automatic restore performed.") }
if ($launchExit -ne 0) { throw (New-CoopSessionFailure 'game_launch_or_exit_failed' "Probe failed; private evidence in $local") }
if (!(Test-Path -LiteralPath $log)) { throw 'Launcher succeeded without probe log' }
# A regular host may close after the game has written progress beyond the
# fixed control seed. Preserve only its own, closed, redirected checkpoint.
# An unsupported layout (or no checkpoint) must not fail an otherwise clean
# visual launch and must never be represented as a saved/loaded campaign.
if($WaitForExit -and (($RequireApprovedCheckpointInputs -and $NetworkRole -ceq 'host') -or
    ($RequireClosedHostCheckpoint -and $NetworkRole -ceq 'off'))) {
    try {
        . (Join-Path $PSScriptRoot 'host-checkpoint.ps1')
        $hostCheckpoint=Save-CoopHostCheckpoint $root $stamp $controlSet
    } catch {$hostCheckpoint='not_preserved'}
    try {Write-CoopRunJson (Join-Path $local 'host-continuation-status.json') ([ordered]@{
        schema=1;status=$hostCheckpoint;shared_with_guest=$false;game_load_verified=$false})} catch {}
    Write-Output "Private host checkpoint: $hostCheckpoint. No guest transfer or game-load verification."
}
Get-Content -LiteralPath $log -Tail 25
Write-Output "Private evidence: $local"
Write-Output 'Diagnostic code only. A log entry must prove each callback; no co-op support is implied.'
