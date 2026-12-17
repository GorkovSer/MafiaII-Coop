# Exercise the production worker in a disposable root, replacing only game launch
# and report production. No game, game DLL or fixture executable is launched.
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$fixture=Join-Path $root ('work/launcher-worker-tests/'+[Guid]::NewGuid().ToString('N'))
$scripts=Join-Path $fixture 'scripts'
[void][IO.Directory]::CreateDirectory($scripts)
foreach($name in @('launcher-session.ps1','launcher-files.ps1','launcher-status.ps1',
    'launcher-guard.ps1','launcher-diagnostics.ps1')) {
    [IO.File]::Copy((Join-Path $PSScriptRoot $name),(Join-Path $scripts $name))
}
$utf8=New-Object Text.UTF8Encoding($true)
[IO.File]::WriteAllText((Join-Path $scripts 'start-visual-session.ps1'),@'
param($Role,$Address,$GameDirectory,$Port,$BuildDirectory,$SessionInfoPath,[switch]$ObserveLocalJoe,[switch]$EnableHostJoeSpectator)
if($BuildDirectory -eq 'launch_failure') {
    throw (New-CoopSessionFailure 'unsupported_game' 'Injected launch refusal')
}
if($Port -ne 28960){throw 'Worker did not enforce the fixed port'}
if([bool]$ObserveLocalJoe -ne ($BuildDirectory -in @('local_joe','both_joe'))){throw 'Optional local observation was lost or enabled by default'}
if([bool]$EnableHostJoeSpectator -ne ($BuildDirectory -in @('peer_joe','both_joe'))){throw 'Network observation missing or silently implied by local diagnostics'}
$directory=Join-Path (Split-Path $PSScriptRoot -Parent) 'work/probe-sessions/20261129-000000-001'
[void][IO.Directory]::CreateDirectory($directory)
[IO.File]::WriteAllText((Join-Path $directory 'scenario.txt'),$BuildDirectory)
Write-CoopRunJson $SessionInfoPath @{schema=1;session_id='20261129-000000-001'}
'@,$utf8)
[IO.File]::WriteAllText((Join-Path $scripts 'visual-session-report.ps1'),@'
param($SessionDirectory)
$changes=if([IO.File]::ReadAllText((Join-Path $SessionDirectory 'scenario.txt')) -eq 'bad_report'){1}else{0}
@{launch_result=@{waited_for_exit=$true;child_exit_code=0;launcher_exit=0;
    original_profile_changed_files=$changes};visual_events=@{};
    model_lifetimes_balanced_after_exit=$false} | ConvertTo-Json -Depth 4
'@,$utf8)
. (Join-Path $PSScriptRoot 'launcher-files.ps1')
. (Join-Path $PSScriptRoot 'launcher-guard.ps1')
$powershell=Join-Path $env:SystemRoot 'System32/WindowsPowerShell/v1.0/powershell.exe'
function Run-Case([string]$Name,[string]$ExpectedCode,[switch]$InvalidRequest) {
    $run=Join-Path $fixture ('work/launcher-runs/'+$Name)
    [void][IO.Directory]::CreateDirectory($run)
    $request=Join-Path $run 'request.json'
    if($InvalidRequest){[IO.File]::WriteAllText($request,'{')}
    else {
        $payload=@{schema=1;role='host';address='127.0.0.1';game_directory='fixture';build_directory=$Name;port=1234;second_screen=$true}
        if($Name -in @('local_joe','both_joe')){$payload.local_joe_preview=$true}
        if($Name -in @('peer_joe','both_joe')){$payload.host_joe_spectator=$true}
        if($Name -eq 'bad_peer_joe'){$payload.host_joe_spectator='false'}
        if($Name -eq 'bad_joe'){$payload.local_joe_preview='false'}
        Write-CoopRunJson $request $payload
    }
    & $powershell -NoLogo -NoProfile -File (Join-Path $scripts 'launcher-session.ps1') -RequestPath $request
    $exitCode=$LASTEXITCODE
    $result=Read-CoopRunJson (Join-Path $run 'result.json')
    $progress=Read-CoopRunJson (Join-Path $run 'session-state.json')
    if($ExpectedCode -eq 'finished') {
        if($exitCode -ne 0 -or $result.status -ne 'finished' -or $progress.phase -ne 'finished' -or
            $result.original_profile_changed_files -ne 0 -or $result.avatar_created -ne $false) {
            throw 'Clean synthetic worker result was not preserved'
        }
    } else {
        if($exitCode -eq 0 -or $result.status -ne 'failed' -or $result.code -ne $ExpectedCode -or
            $progress.phase -ne 'failed'){throw "Wrong worker failure for $Name"}
        if(!$result.failure_report -or ![IO.File]::Exists($result.failure_report)){throw 'Failure diagnostic missing'}
    }
    Write-Output "PASS synthetic worker $Name -> $ExpectedCode (exit=$exitCode)"
}
Run-Case 'clean' 'finished'
Run-Case 'local_joe' 'finished'
Run-Case 'peer_joe' 'finished'
Run-Case 'both_joe' 'finished'
Run-Case 'bad_peer_joe' 'invalid_request'
Run-Case 'bad_joe' 'invalid_request'
Run-Case 'invalid' 'invalid_request' -InvalidRequest
Run-Case 'launch_failure' 'unsupported_game'
Run-Case 'bad_report' 'report_failed'
$guard=$null
try {
    $guard=Enter-CoopLaunchGuard
    Run-Case 'busy' 'session_busy'
} finally {Exit-CoopLaunchGuard $guard}
# Each preceding failure must have released its guard for the next session.
Run-Case 'clean_after_failures' 'finished'
Write-Output 'Synthetic worker control flow only; game launch and reports are fixture stubs.'
Write-Output "Fixtures=$fixture"
