# Two separate synthetic log directories, no game, network, profile, or wall clock.
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$fixture=Join-Path ([IO.Path]::GetTempPath()) ('coop-joe-report-'+[Guid]::NewGuid().ToString('N'))
function Read-Fixture([string]$Name,[string]$Text) {
    $session=Join-Path $fixture $Name
    [void][IO.Directory]::CreateDirectory($session)
    [IO.File]::WriteAllText((Join-Path $session 'probe.log'),$Text)
    return (& (Join-Path $root 'scripts/visual-session-report.ps1') -SessionDirectory $session | ConvertFrom-Json).joe_local_observation
}
function Joe([string]$Status,[string]$Load,[string]$Tick) {
    return "joe_local_observation status=$Status load_starts=$Load observer_only=1 shared_attempt_verified=0 guest_applied=0 ms=$Tick`r`n"
}
function Assert($Value,[string]$Message) {if(!$Value){throw $Message}}
try {
    $h=Read-Fixture host ((Joe active 1 2700000)+(Joe done 1 2700500)+(Joe done 1 2701000)+(Joe withdrawn 1 2701000)+(Joe active 2 2702000))
    $g=Read-Fixture guest ((Joe active 7 1520)+(Joe active 7 2020)+(Joe withdrawn 7 2101))
    Assert ($null -ne $h -and $null -ne $g) 'Missing historical local observer summaries'
    Assert (@($h.loads).Count -eq 2 -and $h.loads[0].active_rows -eq 1 -and $h.loads[0].done_rows -eq 2 -and
            $h.loads[0].withdrawn_rows -eq 1 -and $h.loads[1].local_load_starts -eq 2 -and $h.loads[1].done_rows -eq 0) 'Host history or replay mixed'
    Assert (@($g.loads).Count -eq 1 -and $g.loads[0].local_load_starts -eq 7 -and $g.loads[0].active_rows -eq 2 -and
            $g.loads[0].done_rows -eq 0) 'Guest local active observations confused with host result'
    foreach($r in @($h,$g)) {
        Assert ($r.historical_heartbeats_only -eq $true -and $r.shared_attempt_verified -eq $false -and
                $r.guest_applied -eq $false) 'Observer rows promoted to shared truth'
        Assert (($r | ConvertTo-Json -Depth 5) -notmatch '2700000|2700500|2701000|1520|2020') 'Exposed absolute local clocks'
    }
    $none=Read-Fixture old "network=ready_guest thread=7 sent=0 received=0 ms=70 utc_ms=2000`r`n"
    Assert (@($none.loads).Count -eq 0 -and !$none.ignored_partial_tail) 'Old build invented a local result'
    $broken=(Joe failed 4 91).Replace('guest_applied=0','guest_applied=1')+
            (Joe done 4 92).Replace('observer_only=1','observer_only=1 observer_only=1')+
            (Joe failed 4 93).Replace('shared_attempt_verified=0','shared_attempt_verified=1')+
            (Joe done 4294967296 94)+(Joe active 4 18446744073709551616)+(Joe done 0 50)+
            (Joe active 4 90)+(Joe failed 4 80)+(Joe done 3 100)+(Joe failed 5 120)+(Joe done 5 620).TrimEnd()
    $invalid=Read-Fixture bad $broken
    Assert ($invalid.invalid_rows -eq 8 -and $invalid.ignored_partial_tail -and $invalid.loads[0].done_rows -eq 0 -and
            $invalid.loads[0].failed_rows -eq 0 -and $invalid.loads[1].failed_rows -eq 1) 'Malformed, out-of-order or partial heartbeats were trusted'
    $rows=(1..20|ForEach-Object {Joe active $_ ($_*500)}) -join ''
    $capped=Read-Fixture capped $rows
    Assert ($capped.omitted_load_groups -eq 4 -and @($capped.loads).Count -eq 16 -and $capped.loads[0].local_load_starts -eq 5) 'Unbounded/truncated load history misreported'
    'PASS separate local reports: independent clocks, heartbeats not completions, replay, old, malformed and partial rows, bounded history'
} finally {
    if([IO.Directory]::Exists($fixture)) {Remove-Item -LiteralPath $fixture -Recurse -Force}
}
