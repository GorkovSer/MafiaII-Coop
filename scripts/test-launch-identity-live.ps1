# The producer is a Python fixture. This never opens a game/process window.
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'launch-result.ps1')
. (Join-Path $PSScriptRoot 'launcher-files.ps1')
$fixture=Join-Path ([IO.Path]::GetTempPath()) ('coop-live-identity-'+[Guid]::NewGuid().ToString('N'))
[void](New-Item -ItemType Directory -Path $fixture)
$job=$null
try {
    $python=Get-Command python3 -ErrorAction SilentlyContinue
    if(!$python){$python=Get-Command python -ErrorAction Stop}
    $link=Join-Path $fixture 'session-info.json'
    $phasePath=Join-Path $fixture 'session-state.json'
    $session='20261217-183012-025'
    $probeRoot=Join-Path $fixture ('work/probe-sessions/'+$session)
    [void](New-Item -ItemType Directory -Path $probeRoot)
    $output=Join-Path $probeRoot 'launcher-output.txt'
    $config=Join-Path $probeRoot 'coop-session.ini'
    $probe=Join-Path $probeRoot 'probe.log'
    $release=Join-Path $fixture 'release'
    $fake=Join-Path $fixture 'fake.py'
    @'
import pathlib, sys, time
print("probe_child_identity pid=42 creation=134425440000000001", flush=True)
print("probe_loaded pid=42 log_written=1", flush=True)
stop = time.monotonic() + 20
while not pathlib.Path(sys.argv[1]).exists():
    if time.monotonic() >= stop:
        raise SystemExit(3)
    time.sleep(.025)
print("child_exit=0", flush=True)
'@ | Set-Content -LiteralPath $fake -Encoding utf8
    $notBefore=[DateTime]::UtcNow
    Write-CoopRunJson $link @{schema=1;session_id=$session}
    Set-Content -LiteralPath $config -Encoding ascii -Value @('[network]','role=guest','visual_only=1')
    Set-Content -LiteralPath $probe -Encoding ascii -Value @('process_id=42','profile_local_appdata_redirected=1')
    function Read-FixtureIdentity([string]$ExpectedSession,[string]$ExpectedRole,[datetime]$NotBefore) {
        if(!(Test-Path -LiteralPath $phasePath) -or !(Test-Path -LiteralPath $output)){return $null}
        $info=Read-CoopRunJson $link
        $phase=Read-CoopRunJson $phasePath
        $updated=[DateTimeOffset]::MinValue
        if($phase.updated_utc -is [datetime]){$updated=[DateTimeOffset]$phase.updated_utc}
        elseif($phase.updated_utc -is [string]){[void][DateTimeOffset]::TryParse($phase.updated_utc,[ref]$updated)}
        if($info.schema -ne 1 -or $phase.schema -ne 1 -or
            $info.session_id -cne $ExpectedSession -or $phase.session_id -cne $ExpectedSession -or
            $phase.phase -cne 'game_running' -or
            $updated.UtcDateTime -lt $NotBefore){
            return $null
        }
        $roles=@(Get-Content -LiteralPath $config | Where-Object { $_ -match '^role=' })
        $probeRows=@(Get-Content -LiteralPath $probe)
        $pids=@($probeRows | Where-Object { $_ -match '^process_id=' })
        $isolated=@($probeRows | Where-Object { $_ -match '^profile_local_appdata_redirected=' })
        $identity=Get-CoopLaunchIdentity ((Get-Content -LiteralPath $output -Raw) + '')
        if(!$identity -or $roles.Count -ne 1 -or $roles[0] -cne "role=$ExpectedRole" -or
            $pids.Count -ne 1 -or $pids[0] -cne "process_id=$($identity.pid)" -or
            $isolated.Count -ne 1 -or $isolated[0] -cne 'profile_local_appdata_redirected=1'){
            return $null
        }
        return $identity
    }
    $job=Start-Job -ArgumentList $python.Source,$fake,$release,$link,$session,$output,(Join-Path $PSScriptRoot 'launcher-files.ps1') -ScriptBlock {
        param($python,$fake,$release,$link,$session,$output,$functions)
        $ErrorActionPreference='Stop'
        . $functions
        & $python -u $fake $release | ForEach-Object {
            if($_ -match '^probe_loaded pid=\d+ log_written=1$'){
                Write-CoopSessionPhase $link 'game_running' $session
            }
            $_
        } | Tee-Object -FilePath $output
        if($LASTEXITCODE -ne 0){throw 'Fake producer exited with failure'}
    }
    $live=$null
    $until=[Diagnostics.Stopwatch]::StartNew()
    while(!$live -and $until.Elapsed.TotalSeconds -lt 10 -and $job.State -in @('Running','NotStarted')) {
        $live=Read-FixtureIdentity $session 'guest' $notBefore
        if(!$live){Start-Sleep -Milliseconds 50}
    }
    if(!$live -or $job.State -ne 'Running' -or (Test-Path -LiteralPath $release) -or
        $live.pid -ne 42 -or $live.creation -cne '134425440000000001' -or
        (Get-Content -LiteralPath $output -Raw) -match '(?m)^child_exit='){
        Write-Output "state=$($job.State) streams=$($job.ChildJobs[0].Error -join ';')"
        foreach($path in @($output,$phasePath,$link)){if(Test-Path -LiteralPath $path){Write-Output (Get-Content -LiteralPath $path -Raw)}}
        throw 'Bound identity was not visible before the fixture exited'
    }
    if((Read-FixtureIdentity '20261217-183012-026' 'guest' $notBefore) -or
        (Read-FixtureIdentity $session 'host' $notBefore) -or
        (Read-FixtureIdentity $session 'guest' ([DateTime]::UtcNow.AddMinutes(1)))){
        throw 'Foreign/stale run was accepted'
    }
    Set-Content -LiteralPath $probe -Encoding ascii -Value @('process_id=43','profile_local_appdata_redirected=1')
    if(Read-FixtureIdentity $session 'guest' $notBefore){throw 'Different probe PID was accepted'}
    Set-Content -LiteralPath $probe -Encoding ascii -Value 'process_id=42'
    if(Read-FixtureIdentity $session 'guest' $notBefore){throw 'Missing isolated profile evidence was accepted'}
    Set-Content -LiteralPath $release -Encoding ascii -Value 'release'
    [void](Wait-Job -Job $job -Timeout 10)
    $null=Receive-Job -Job $job -ErrorAction Stop
    if($job.State -ne 'Completed' -or (Get-Content -LiteralPath $output -Raw) -notmatch '(?m)^child_exit=0\r?$'){
        throw 'Fixture did not exit normally after proof'
    }
    Write-Output 'PASS synthetic stdout before exit; foreign/stale role/session/PID/profile rejected'
} finally {
    if($job){
        if($job.State -eq 'Running'){Set-Content -LiteralPath $release -Value 'release'; [void](Wait-Job -Job $job -Timeout 5)}
        Remove-Job -Job $job -Force
    }
    Remove-Item -LiteralPath $fixture -Recurse -Force
}
