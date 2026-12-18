$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'launcher-status.ps1')
$fixture=Join-Path $root ('work/launcher-status-tests/'+[Guid]::NewGuid().ToString('N'))
$run=Join-Path $fixture 'run'
$session=Join-Path $fixture 'work/probe-sessions/20261128-000000-001'
New-Item -ItemType Directory -Path $run,$session -Force | Out-Null
$state=New-CoopLiveState
Read-CoopLiveState $fixture $run $state
if((Get-CoopLiveCode $state) -ne 'starting'){throw 'Invented startup state'}
'{"schema":1,"session_id":"20261128-000000-001"}' | Set-Content (Join-Path $run session-info.json)
$log=Join-Path $session probe.log
[IO.File]::WriteAllText($log,'')
function Feed([string]$text,[string]$expected) {
    [IO.File]::AppendAllText($log,$text)
    Read-CoopLiveState $fixture $run $state
    if((Get-CoopLiveCode $state) -ne $expected){throw "Unexpected state, expected $expected got $(Get-CoopLiveCode $state)"}
}
Feed "network=listening thread=1`n" waiting_guest
Feed "network=ready_host thread=1`n" connected_loading
Feed "visual_test=network_bound value=1`n" connected_loading
Feed "observer=load_finished value=1`n" waiting_scene
Feed "network=remote_active thread=1`n" waiting_scene
Feed 'visual_test=network_bound value=1' waiting_scene
Feed "`n" avatar_visible
Feed "observer=game_paused value=1`n" paused
Feed "observer=game_unpaused value=1`nvisual_test=network_bound value=2`n" avatar_visible
Feed "network=disconnected thread=1`n" guest_left
Feed "network=ready_guest thread=1`n" waiting_scene
# A late bind from the previous peer must not resurrect it on a fresh HELLO.
Feed "visual_test=network_bound value=1`n" waiting_scene
Feed "network=remote_active thread=1`nvisual_test=network_bound value=3`n" avatar_visible
Feed "network=reject_busy thread=1`n" avatar_visible
Feed "network=retry_busy thread=1`n" host_busy
Feed "network=ready_guest thread=1`nnetwork=remote_active thread=1`nvisual_test=network_bound value=3`n" avatar_visible
Feed "network=remote_expired thread=1`n" waiting_scene
Feed "network=retry_refused thread=1`n" refused
Feed "network=disconnected thread=1`n" refused
Feed "network=retry_busy thread=1`n" refused
Feed "network=ready_guest thread=1`nnetwork=remote_active thread=1`nvisual_test=network_bound value=4`n" avatar_visible
Feed "visual_test=lost_identity_no_release value=4`n" waiting_scene
Feed "visual_test=network_bound value=5`n" avatar_visible
Feed "network=retry_wait thread=1`nnetwork=ready_guest thread=1`n" waiting_scene
Feed "network=remote_active thread=1`nvisual_test=network_bound value=6`n" avatar_visible
Feed "network=stopped thread=1`nobserver=game_paused value=1`n" stopped
Feed "network=ready_guest thread=1`nobserver=game_unpaused value=1`n" waiting_scene
Feed "network=ready_guest thread=1`nvisual_test=scene_approval_ended value=32`nvisual_test=network_bound value=4`n" scene_ended
# A scene retry withdraws visual permission. That fact does not erase later
# transport facts: the guest must know that the host left, even after replay.
Feed "network=host_closed thread=1`nnetwork=disconnected thread=1`nnetwork=retry_wait thread=1`n" host_closed
Feed "network=timeout thread=1`nnetwork=retry_connecting thread=1`n" host_closed
Feed "network=ready_guest thread=1`nnetwork=remote_active thread=1`nvisual_test=network_bound value=5`n" scene_ended
if(!$state.scene_ended -or $state.avatar){throw 'A replacement connection reopened the old visual scope'}
Feed "network=disconnected thread=1`nnetwork=retry_wait thread=1`n" reconnecting
Feed "network=retry_refused thread=1`nnetwork=disconnected thread=1`n" refused
Feed "network=stopped thread=1`n" stopped
$state=New-CoopLiveState
[IO.File]::WriteAllText($log,'')
Feed "network=ready_host thread=1`nvisual_test=scene_approval_ended value=32`n" scene_ended
Feed "network=disconnected thread=1`n" guest_left
Feed "network=ready_host thread=1`n" scene_ended
if(!$state.scene_ended -or $state.avatar){throw 'Host reconnect reopened old visual scope'}
Write-Output 'PASS after replay: host left, guest left, refusal/stop and healthy reconnect keep their distinct meanings'
# Disconnect reasons survive the generic cleanup/backoff records. A new
# handshake clears them; stale bind rows cannot claim a visible avatar.
$state=New-CoopLiveState
[IO.File]::WriteAllText($log,'')
Feed "network=connecting thread=1`nnetwork=timeout thread=1`nnetwork=retry_wait thread=1`n" waiting_host
Feed "network=retry_busy thread=1`nnetwork=disconnected thread=1`nnetwork=retry_wait thread=1`n" host_busy
Feed "network=retry_connecting thread=1`nnetwork=ready_guest thread=1`n" connected_loading
Feed "observer=game_paused value=1`nobserver=load_started value=1`n" loading_checkpoint
Feed "player_sample value=1`n" loading_checkpoint
Feed "observer=load_finished value=1`nobserver=game_unpaused value=1`n" waiting_scene
Feed "network=remote_active thread=1`n" waiting_scene
Feed "visual_test=network_bound value=1`n" avatar_visible
Feed "network=remote_inactive thread=1`nvisual_test=network_bound value=1`n" waiting_scene
Feed "network=remote_active thread=1`nvisual_test=network_bound value=2`n" avatar_visible
Feed "network=host_closed thread=1`nnetwork=disconnected thread=1`nnetwork=retry_wait thread=1`n" host_closed
Feed "network=timeout thread=1`nvisual_test=network_bound value=2`n" host_closed
Feed "network=ready_guest thread=1`n" waiting_scene
Feed "network=timeout thread=1`nnetwork=retry_wait thread=1`n" reconnecting
Feed "network=ready_host thread=1`nnetwork=remote_active thread=1`nvisual_test=network_bound value=1`n" avatar_visible
Feed "network=foreign_peer_refused thread=1`n" avatar_visible
Feed "network=disconnected thread=1`nvisual_test=network_bound value=1`n" guest_left
Feed "network=ready_host thread=1`n" waiting_scene
Feed "visual_test=network_bound value=1`n" waiting_scene
Feed "network=build_unreadable thread=1`n" build_unreadable
Feed "visual_test=scene_approval_ended value=32`n" build_unreadable
if(!$state.scene_ended -or $state.avatar){throw 'Network setup failure must not undo scene withdrawal'}
# A local startup failure is not a peer/version rejection. Ordinary cleanup
# and avatar rows must not replace it with a remote status or restore visibility.
$state=New-CoopLiveState
[IO.File]::WriteAllText($log,'')
Feed "network=start_failed thread=1`n" start_failed
Feed "network=disconnected thread=1`nnetwork=retry_wait thread=1`n" start_failed
Feed "player_sample value=1`nnetwork=remote_active thread=1`nvisual_test=network_bound value=1`n" start_failed
Feed "network=ready_guest thread=1`nvisual_test=network_bound value=1`n" waiting_scene
Feed "network=remote_active thread=1`nvisual_test=network_bound value=2`n" avatar_visible
Feed "network=retry_refused thread=1`nnetwork=disconnected thread=1`n" refused
# Verify the actual launcher case without loading WinForms or touching a game.
$tokens=$null;$errors=$null
$source=[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'coop-launcher.ps1'),[Text.Encoding]::UTF8)
$ast=[Management.Automation.Language.Parser]::ParseInput($source,[ref]$tokens,[ref]$errors)
if($errors.Count){throw 'Launcher source did not parse'}
$switches=@($ast.FindAll({
    param($node)
    $node -is [Management.Automation.Language.SwitchStatementAst] -and $node.Condition.Extent.Text -eq '$liveCode'
},$true))
if($switches.Count -ne 1){throw 'Launcher live status switch was not found'}
$local=@($switches[0].Clauses | Where-Object {$_.Item1.Value -eq 'start_failed'})
$remote=@($switches[0].Clauses | Where-Object {$_.Item1.Value -eq 'refused'})
if($local.Count -ne 1 -or $remote.Count -ne 1){throw 'Missing distinct local and peer failure messages'}
if($local[0].Item2.Extent.Text -notmatch 'IP.*UDP.*28960' -or $local[0].Item2.Extent.Text -match 'ZIP' -or
    $remote[0].Item2.Extent.Text -notmatch 'ZIP'){throw 'Local setup guidance was conflated with peer refusal'}
# Joining an already loaded scene can still rely on the initial player sample.
$state=New-CoopLiveState
[IO.File]::WriteAllText($log,'')
Feed "network=ready_guest thread=1`nplayer_sample value=1`n" waiting_scene
Feed "network=remote_active thread=1`nvisual_test=network_bound value=1`n" avatar_visible
Feed "observer=load_started value=1`nplayer_sample value=1`nvisual_test=network_bound value=1`n" loading_checkpoint
Feed "visual_test=scene_approval_ended value=32`n" scene_ended
# A partial line cannot be acted on, and unrelated files are never discovered.
if(!$state.scene_ended){throw 'Scene withdrawal lost'}
$state=New-CoopLiveState
'{"schema":1,"session_id":"../../outside"}' | Set-Content (Join-Path $run session-info.json)
$refused=$false
try {Read-CoopLiveState $fixture $run $state} catch {$refused=$true}
if(!$refused){throw 'Invalid session link accepted'}
$good=@{launch_result=@{waited_for_exit=$true;child_exit_code=0;launcher_exit=0;original_profile_changed_files=0};
    visual_events=@{creation_registry_confirmed=1};model_lifetimes_balanced_after_exit=$true}
if(!(Get-CoopExitSummary $good).avatar_created){throw 'Verified avatar evidence lost'}
foreach($field in @('child_exit_code','launcher_exit','original_profile_changed_files','waited_for_exit')) {
    $bad=$good | ConvertTo-Json -Depth 5 | ConvertFrom-Json
    $bad.launch_result.$field=$null
    $refused=$false;try {Get-CoopExitSummary $bad | Out-Null} catch {$refused=$true}
    if(!$refused){throw "Missing $field accepted as success"}
}
$good.model_lifetimes_balanced_after_exit=$false
$refused=$false;try {Get-CoopExitSummary $good | Out-Null} catch {$refused=$true}
if(!$refused){throw 'Leaked avatar evidence accepted'}
$good.visual_events=@{}
if((Get-CoopExitSummary $good).avatar_created){throw 'No-avatar exit invented a visual success'}
# Exercise the real report -> launcher path. A deletion without a documented
# creation is an incomplete lifetime, unlike a run that never had an avatar.
Write-CoopRunJson (Join-Path $session 'launch-result.json') $good.launch_result
foreach($case in @(
    @{events=@();clean=$true;created=$false},
    @{events=@('network_bound');clean=$true;created=$false},
    @{events=@('release_requested');clean=$false},
    @{events=@('release_returned');clean=$false},
    @{events=@('removal_registry_confirmed');clean=$false},
    @{events=@('creation_registry_confirmed','release_requested','release_returned','removal_registry_confirmed');clean=$true;created=$true}
)) {
    $rows=@(foreach($name in $case.events){"visual_test=$name value=52 ms=123 thread=1"})
    [IO.File]::WriteAllText($log,($rows -join "`r`n")+"`r`n",[Text.Encoding]::ASCII)
    $evidence=(& (Join-Path $PSScriptRoot 'visual-session-report.ps1') -SessionDirectory $session) | ConvertFrom-Json
    $accepted=$true;$summary=$null
    try {$summary=Get-CoopExitSummary $evidence} catch {$accepted=$false}
    if($accepted -ne $case.clean -or ($accepted -and $summary.avatar_created -ne $case.created)) {
        throw "Incorrect real report/launcher exit verdict: $($case.events -join ',')"
    }
}
Write-Output 'PASS report -> launcher: no avatar, complete lifetime, unpaired teardown'
function New-StatusCase([string]$Name,[string]$Text) {
    $caseRoot=Join-Path $fixture $Name
    $caseRun=Join-Path $caseRoot 'run'
    $caseSession=Join-Path $caseRoot 'work/probe-sessions/20261128-000000-001'
    [void][IO.Directory]::CreateDirectory($caseRun)
    [void][IO.Directory]::CreateDirectory($caseSession)
    Write-CoopRunJson (Join-Path $caseRun 'session-info.json') @{schema=1;session_id='20261128-000000-001'}
    $caseLog=Join-Path $caseSession 'probe.log'
    [IO.File]::WriteAllText($caseLog,$Text,[Text.Encoding]::ASCII)
    return [pscustomobject]@{root=$caseRoot;run=$caseRun;log=$caseLog;state=(New-CoopLiveState)}
}
# A reopened launcher must not present an old avatar event as current while
# later disconnect events are still beyond the bounded read window.
$prefix="network=ready_guest thread=1`nobserver=load_finished value=1`nnetwork=remote_active thread=1`nvisual_test=network_bound value=1`n"
$case=New-StatusCase 'backlog' ($prefix+(('x'*100+"`n")*1000)+"network=disconnected thread=1`n")
Read-CoopLiveState $case.root $case.run $case.state
if((Get-CoopLiveCode $case.state) -ne 'reading_log'){throw 'Old avatar status exposed during backlog catch-up'}
for($attempt=0;$attempt -lt 10 -and $case.state.catching_up;$attempt++) {
    Read-CoopLiveState $case.root $case.run $case.state
}
if((Get-CoopLiveCode $case.state) -ne 'reconnecting'){throw 'Final disconnect event lost after catch-up'}
# Reject the entire malformed batch without advancing past it or applying
# earlier events in that same batch; repeated polls must also refuse it.
foreach($terminated in @($false,$true)) {
    $text=$prefix+('x'*4097)
    if($terminated){$text+="`n"}
    $case=New-StatusCase ('oversize-'+$terminated) $text
    for($attempt=0;$attempt -lt 2;$attempt++) {
        $rejected=$false
        try {Read-CoopLiveState $case.root $case.run $case.state} catch {$rejected=$true}
        if(!$rejected -or $case.state.offset -ne 0 -or $case.state.carry -ne '' -or
            $case.state.avatar -or $case.state.network -ne 'starting'){throw 'Malformed batch partially committed or skipped'}
    }
}
$case=New-StatusCase 'exact-line-limit' (('x'*4096)+"`nnetwork=listening thread=1`n")
Read-CoopLiveState $case.root $case.run $case.state
if((Get-CoopLiveCode $case.state) -ne 'waiting_guest'){throw 'Valid exact-limit line rejected'}
Write-CoopRunJson (Join-Path $run 'session-info.json') @{schema=1;session_id='20261128-000000-001'}

# A local guest-side refusal (e.g. invalid WELCOME/world identity) can close
# retries without a separate retry_refused event. It must not resurrect the
# old avatar on late visual/remote rows; only a fresh handshake can restore it.
foreach($rejection in @('reject_welcome','reject_identity','reject_world','reject_wire','reject_phase')) {
    $state=New-CoopLiveState
    [IO.File]::WriteAllText($log,'')
    Feed "network=ready_guest thread=1`nobserver=load_finished value=1`nnetwork=remote_active thread=1`nvisual_test=network_bound value=1`n" avatar_visible
    Feed ("network="+$rejection+" thread=1`n") refused
    Feed "network=remote_active thread=1`nvisual_test=network_bound value=1`n" refused
    if($state.avatar){throw "Refusal $rejection resurrected an avatar"}
    Feed "network=ready_guest thread=1`n" waiting_scene
    Feed "visual_test=network_bound value=1`n" waiting_scene
    Feed "network=remote_active thread=1`nvisual_test=network_bound value=2`n" avatar_visible
}
# A host refusing an incompatible newcomer must show the refusal, but accept a
# later compatible handshake without requiring a relaunch or a stale pose.
$state=New-CoopLiveState
[IO.File]::WriteAllText($log,'')
Feed "network=listening thread=1`nobserver=load_finished value=1`nnetwork=reject_compatibility thread=1`n" refused
Feed "network=remote_active thread=1`nvisual_test=network_bound value=1`n" refused
Feed "network=ready_host thread=1`nvisual_test=network_bound value=1`n" waiting_scene
Feed "network=remote_active thread=1`nvisual_test=network_bound value=2`n" avatar_visible

# Exact opt-in native row, not a READY/ACK/engine mutation. Use a fixed
# monotonic clock so replay/backlog cannot make an old observation look live.
$state=New-CoopLiveState
[IO.File]::WriteAllText($log,'')
function Local-Joe([string]$expected,[uint64]$now) {
    $actual=Get-CoopLocalJoeCode $state $now
    if($actual -cne $expected){throw "Expected local Joe '$expected' at $now, got '$actual'"}
}
function Joe-Row([string]$which,[uint32]$load,[uint64]$when) {
    return "joe_local_observation status=$which load_starts=$load observer_only=1 shared_attempt_verified=0 guest_applied=0 ms=$when`r`n"
}
Feed "network=listening thread=8`nobserver=load_started value=1 thread=3 detail=0`nobserver=mission_open value=1 thread=3 detail=0`n" loading_checkpoint
Feed (Joe-Row 'done' 1 500) loading_checkpoint
Local-Joe '' 500
Feed "observer=load_finished value=1 thread=3 detail=0`r`n" waiting_guest
Local-Joe '' 500
Feed (Joe-Row 'active' 1 1000) waiting_guest
Local-Joe 'active' 1000
Local-Joe 'active' 2000
Local-Joe '' 2001
Local-Joe '' 999
Feed (Joe-Row 'done' 1 1500) waiting_guest
Local-Joe 'done' 1500
Feed "network=ready_host thread=8`n" waiting_scene
Local-Joe '' 1500
Feed (Joe-Row 'done' 1 2000) waiting_scene
Local-Joe 'done' 2100
Feed "observer=game_paused value=1 thread=3 detail=0`n" paused
Local-Joe '' 2100
Feed (Joe-Row 'active' 1 2500) paused
Feed "observer=game_unpaused value=1 thread=3 detail=0`n" waiting_scene
Local-Joe '' 2500
Feed (Joe-Row 'failed' 1 3000) waiting_scene
Local-Joe 'failed' 3500
Feed "network=disconnected thread=8`n" guest_left
Local-Joe '' 3500
Feed (Joe-Row 'done' 1 3500) guest_left
Feed "network=ready_host thread=8`n" waiting_scene
Local-Joe '' 3500
Feed "observer=load_started value=2 thread=3 detail=0`nobserver=load_finished value=2 thread=3 detail=0`n" waiting_scene
Feed (Joe-Row 'done' 1 4000) waiting_scene
Local-Joe '' 4000
Feed (Joe-Row 'active' 2 4500) waiting_scene
Local-Joe 'active' 4500
$state.catching_up=$true;Local-Joe '' 4500;$state.catching_up=$false
Feed ((Joe-Row 'done' 2 5000).Replace('guest_applied=0','guest_applied=1')) waiting_scene
Local-Joe '' 5000
Feed (Joe-Row 'done' 2 5500) waiting_scene
Local-Joe 'done' 5500
Feed (Joe-Row 'withdrawn' 2 5500) waiting_scene
Local-Joe '' 5500
Feed (Joe-Row 'done' 2 5500) waiting_scene
Local-Joe '' 5500
Feed "observer=mission_close value=1 thread=3 detail=0`n" waiting_scene
Feed (Joe-Row 'done' 2 6000) waiting_scene
Local-Joe '' 6000
Feed "observer=load_started value=3 thread=3 detail=0`nobserver=load_finished value=3 thread=6 detail=0`n" waiting_scene
Feed (Joe-Row 'active' 3 6500) waiting_scene
Local-Joe '' 6500
Write-Output 'PASS local-only Joe display, paired load, monotonic TTL, disconnect/replay/pause and withdrawal'

$check=[pscustomobject]@{Checked=$true;Text='';AccessibleName=''}
Set-CoopJoePreviewRole $check $false
if($check.Checked -or $check.Text -notlike '*у хоста*' -or $check.AccessibleName -ne $check.Text){throw 'Guest opt-in default or role text'}
$check.Checked=$true
Set-CoopJoePreviewRole $check $true
if($check.Checked -or $check.Text -notlike '*Делиться с гостем*' -or $check.AccessibleName -ne $check.Text){throw 'Guest consent silently transferred to host sharing'}
Write-Output 'PASS role-specific opt-in: receiving does not consent to sending'
# Spectator rows use the guest receipt clock, not the host clock. Independent
# local status and local load count are not evidence of guest mission apply.
$state=New-CoopLiveState
[IO.File]::WriteAllText($log,'')
$ready='network=ready_guest thread=8 sent=0 received=0 ms=100 utc_ms=500001'
$id='000000001234abcd';$id2='000000000000eeee'
function Host-Scope($sessionId,$gen,$stamp){return "joe_host_scope session_id=$sessionId connection_generation=$gen ms=$stamp`r`n"}
function Host-Row($status,$load,$sessionId,$gen,$stamp,$ttl){return "joe_host_observation status=$status load_starts=$load session_id=$sessionId connection_generation=$gen spectator_only=1 shared_attempt_verified=0 guest_applied=0 ms=$stamp valid_for_ms=$ttl`r`n"}
function Host-Joe([string]$expected,[uint64]$now){$actual=Get-CoopHostJoeCode $state $now;if($actual -cne $expected){throw "Expected host observation '$expected' at $now, got '$actual'"}}
Feed "observer=load_started value=1 thread=3 detail=0`nobserver=load_finished value=1 thread=3 detail=0`n" starting
Feed ($ready+"`n") waiting_scene
Feed (Host-Row 'done' 9 $id 1 150 600) waiting_scene
Host-Joe '' 150
Feed (Host-Scope $id 1 99) waiting_scene
Feed (Host-Row 'done' 9 $id 1 160 600) waiting_scene
Host-Joe '' 160
Feed (Host-Scope $id 1 101) waiting_scene
Feed (Joe-Row 'active' 1 200) waiting_scene
Feed (Host-Row 'done' 9 $id 1 220 300) waiting_scene
Host-Joe 'done' 519; Host-Joe '' 520; Host-Joe '' 521; Host-Joe '' 219; Local-Joe 'active' 250
Feed (Host-Row 'done' 9 $id 1 220 1000) waiting_scene
Host-Joe '' 521
Feed (Host-Row 'active' 2 $id 1 240 1000) waiting_scene
Host-Joe 'done' 250
Feed (Host-Row 'active' 9 $id 1 300 800) waiting_scene
Host-Joe '' 310
Feed (Host-Row 'failed' 9 $id 1 310 800) waiting_scene
Host-Joe '' 320
Feed (Host-Row 'done' 9 $id 1 330 800) waiting_scene
Host-Joe 'done' 335
Feed (Host-Row 'active' 10 $id 1 400 800) waiting_scene
Host-Joe 'active' 401
Feed (Host-Row 'failed' 10 $id 1 500 1000) waiting_scene
Host-Joe 'failed' 510
$state.catching_up=$true;Host-Joe '' 510;$state.catching_up=$false
Feed (Host-Row 'withdrawn' 10 $id 1 500 0) waiting_scene
Feed (Host-Row 'failed' 10 $id 1 500 700) waiting_scene
Host-Joe '' 511
Feed ((Host-Row 'failed' 10 $id 1 850 500).Replace('guest_applied=0','guest_applied=1')) waiting_scene
Host-Joe '' 850
Feed (Host-Row 'failed' 10 $id 1 900 1000) waiting_scene
Host-Joe 'failed' 1050
Feed "observer=game_paused value=1 thread=3 detail=0`n" paused
Host-Joe '' 952
Feed (Host-Row 'failed' 10 $id 1 1100 800) paused
Feed "observer=game_unpaused value=1 thread=3 detail=0`n" waiting_scene
Host-Joe '' 1100
Feed (Host-Row 'failed' 10 $id 1 1200 800) waiting_scene
Host-Joe 'failed' 1230
Feed "network=disconnected thread=8`n" reconnecting
Host-Joe '' 1300
Feed ($ready.Replace('ms=100 ','ms=4000 ')+"`n") waiting_scene
Feed (Host-Scope $id 1 4000) waiting_scene
Feed (Host-Row 'done' 9 $id 1 4020 1000) waiting_scene
Host-Joe '' 4020
Feed (Host-Scope $id2 2 4001) waiting_scene
Feed (Host-Row 'done' 9 $id 1 4030 1000) waiting_scene
Host-Joe '' 4030
Feed (Host-Row 'active' 1 $id2 2 4050 1000) waiting_scene
Host-Joe 'active' 4050
Feed "observer=load_started value=2 thread=3 detail=0`n" loading_checkpoint
Host-Joe '' 4051
Feed (Host-Row 'active' 1 $id2 2 4060 500) loading_checkpoint
Feed "observer=load_finished value=2 thread=3 detail=0`n" waiting_scene
Host-Joe '' 4062
Feed (Host-Row 'active' 1 $id2 2 4150 1001) waiting_scene
Host-Joe '' 4160
Feed (Host-Row 'active' 2 $id2 2 4250 600) waiting_scene
Host-Joe 'active' 4250
Feed "network=ready_host thread=8 sent=20 received=30 ms=5000 utc_ms=510000`n" waiting_scene
Feed (Host-Scope $id 3 5001) waiting_scene
Feed (Host-Row 'active' 2 $id 3 5050 1000) waiting_scene
Host-Joe '' 5050
Write-Output 'PASS guest spectator status: linked peer/scope, host vs local, TTL, withdrawal and fresh reconnect'

Write-Output 'PASS local refusal and fresh-handshake status boundaries'

Write-Output 'PASS launch/loading/avatar/pause/expiry/reconnect/refusal/reload, partial lines, link validation and exit evidence'
Write-Output 'PASS backlog catch-up and atomic line-limit refusal'
Write-Output "Fixtures=$fixture"
