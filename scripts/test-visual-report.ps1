$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$cases=Join-Path $root ('work/report-tests/'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $cases -Force | Out-Null
function Report([string]$name,[string]$text) {
    $dir=Join-Path $cases $name
    New-Item -ItemType Directory -Path $dir | Out-Null
    [IO.File]::WriteAllText((Join-Path $dir 'probe.log'),$text)
    return (& (Join-Path $PSScriptRoot 'visual-session-report.ps1') -SessionDirectory $dir | ConvertFrom-Json)
}
$empty=Report empty ''
if(@($empty.network_timeline).Count -ne 0 -or $empty.network_events_without_tick -ne 0) {throw 'Empty log reported invented events'}
$old=Report legacy "network=timeout thread=1 sent=3 received=2`r`n"
if($old.network_events.timeout -ne 1 -or $old.network_events_without_tick -ne 1 -or
    $null -ne $old.network_timeline[0].tick_ms -or $null -ne $old.network_timeline[0].utc_ms) {throw 'Legacy timestamps were invented'}
$new=Report timed "network=ready_guest thread=1 sent=0 received=0 ms=500 utc_ms=1795850000000`r`nnetwork=timeout thread=1 sent=3 received=2 ms=10500 utc_ms=1795850010000`r`n"
if($new.network_events_without_tick -ne 0 -or $new.network_timeline[1].tick_ms -ne 10500 -or
    $new.network_timeline[1].utc_ms -ne 1795850010000 -or $new.network_timeline[1].received -ne 2 -or
    $new.network_timeline[0].event -ne 'ready_guest' -or $null -ne $new.launch_result) {throw 'Timed events were parsed incorrectly or running exit invented'}
$lines=1..300 | ForEach-Object {"network=retry_connecting thread=1 sent=0 received=0 ms=$_ utc_ms=$($_+1795850000000)"}
$bounded=Report bounded ($lines -join "`r`n")
if($bounded.network_events.retry_connecting -ne 300 -or $bounded.network_timeline_dropped -ne 44 -or
    @($bounded.network_timeline).Count -ne 256 -or $bounded.network_timeline[0].tick_ms -ne 45 -or
    $bounded.network_timeline[-1].tick_ms -ne 300) {throw 'Bounded timeline lost counts or ordering'}
Write-Output 'PASS empty/legacy/timed/bounded network timeline; no invented exit or timestamp evidence'
$absent=$empty.load_cycle_diagnostics
if($null -ne $absent.last_valid_starts -or $null -ne $absent.observed_counter_nondecreasing -or
   $absent.world_identity_verified -or $absent.proves_script_ready) {throw 'Absent load diagnostics invented authority or a counter'}
$cycle=Report loadcycles "script_progress ms=1 event=32 epoch=0 load_starts=1 load_phase=1 world_verified=0`nscript_progress ms=2 event=33 epoch=1 load_starts=1 load_phase=2 world_verified=0`nscript_progress ms=3 event=32 epoch=1 load_starts=2 load_phase=1 world_verified=0`nscript_progress ms=4 event=33 epoch=1 load_starts=2 load_phase=2 world_verified=0`n"
$d=$cycle.load_cycle_diagnostics
if($d.rows_with_cycle_fields -ne 4 -or $d.first_valid_starts -ne 1 -or $d.last_valid_starts -ne 2 -or
   $d.last_valid_phase -ne 2 -or $d.observed_counter_nondecreasing -ne $true -or
   $d.world_identity_verified -or $d.proves_script_ready) {throw 'Load-cycle summary confused local evidence with readiness'}
$legacy=Report legacycycle "script_progress ms=1 event=33 epoch=1 loaded=1`n"
if($legacy.load_cycle_diagnostics.rows_without_cycle_fields -ne 1 -or
   $null -ne $legacy.load_cycle_diagnostics.last_valid_starts) {throw 'Legacy load counter was invented'}
$rewind=Report rewind "script_progress load_starts=2 load_phase=1`nscript_progress load_starts=1 load_phase=2`n"
if($rewind.load_cycle_diagnostics.observed_counter_nondecreasing -ne $false) {throw 'Rewinding counter accepted'}
$mixed=Report mixed "script_progress load_starts=1 load_phase=1`nscript_progress old_format=1`nscript_progress load_starts=2 load_phase=2`n"
if($null -ne $mixed.load_cycle_diagnostics.observed_counter_nondecreasing) {throw 'Incomplete history was declared consistent'}
$invalid=Report invalidcycle "script_progress load_starts=4294967296 load_phase=1`nscript_progress load_starts=1 load_phase=5`nscript_progress load_starts=1`nscript_progress load_starts=oops load_phase=1`n"
if($invalid.load_cycle_diagnostics.invalid_cycle_rows -ne 4 -or
   $null -ne $invalid.load_cycle_diagnostics.last_valid_starts) {throw 'Malformed load diagnostics accepted'}
$maximum=Report maxcycle "script_progress load_starts=4294967295 load_phase=2`nscript_progress load_starts=4294967295 load_phase=4`n"
if($maximum.load_cycle_diagnostics.last_valid_starts -ne [uint32]::MaxValue -or
   $maximum.load_cycle_diagnostics.last_valid_phase -ne 4) {throw 'Exhausted counter was truncated'}
$duplicate=Report duplicatecycle "script_progress load_starts=1 load_starts=2 load_phase=1`nscript_progress load_starts=1 load_phase=1 load_phase=2`n"
if($duplicate.load_cycle_diagnostics.invalid_cycle_rows -ne 2 -or
   $null -ne $duplicate.load_cycle_diagnostics.last_valid_starts) {throw 'Ambiguous duplicate cycle fields accepted'}
$blank=Report blankcycle "script_progress load_starts= load_phase=`nscript_progress load_starts=1 load_starts= load_phase=1`n"
if($blank.load_cycle_diagnostics.invalid_cycle_rows -ne 2 -or
   $blank.load_cycle_diagnostics.rows_without_cycle_fields -ne 0 -or
   $null -ne $blank.load_cycle_diagnostics.last_valid_starts) {throw 'Empty or empty-duplicate fields accepted as legacy/valid'}
Write-Output 'PASS absent/legacy/reload/rewind/mixed/malformed/exhausted load diagnostics; no readiness authority'
# Both peers can have a live diagnostic process and HELLO without any in-game load.
foreach($role in @('host','guest')) {
    $menu=Report "menu-$role" "status=loaded_inside_process`r`nnetwork=ready_$role thread=1 sent=0 received=0`r`nscript_progress ms=1 event=3 epoch=0 load_starts=0 load_phase=0 world_verified=0`r`n"
    $local=$menu.local_load_evidence
    if($menu.last_network_event -ne "ready_$role" -or
       $menu.load_cycle_diagnostics.last_valid_starts -ne 0 -or
       $local.latest_observation -ne 'no_local_load_observed' -or
       $local.load_started_rows -ne 0 -or $local.load_finished_rows -ne 0 -or
       $local.player_sample_rows -ne 0 -or $local.proves_paired_scene -or
       $menu.proves_two_game_clients) {throw 'Menu-only handshake confused with an entered scene'}
}
$start="observer=load_started value=1 thread=1 detail=0`n"
$finish="observer=load_finished value=1 thread=1 detail=0`n"
$oldClose="observer=mission_close value=1 thread=1 detail=0`n"
$actor="player_sample ms=3 epoch=1 guid=42 xyz=1.00000,2.00000,3.00000 model_valid=0 model=0.00000,0.00000,0.00000 heading_valid=0 heading=0.000000`n"
$loaded=Report loadedlocal ($start+$oldClose+$finish+$actor)
if($loaded.local_load_evidence.latest_observation -ne 'local_player_after_load' -or
   $loaded.local_load_evidence.load_started_rows -ne 1 -or
   $loaded.local_load_evidence.load_finished_rows -ne 1 -or
   $loaded.local_load_evidence.player_sample_rows -ne 1 -or
   $loaded.local_load_evidence.proves_paired_scene) {throw 'Local load evidence missed or overclaimed'}
$again=Report replaylocal ($start+$finish+$actor+$start+$actor)
if($again.local_load_evidence.latest_observation -ne 'load_started' -or
   $again.local_load_evidence.load_started_rows -ne 2 -or
   $again.local_load_evidence.player_sample_rows -ne 2) {throw 'Stale actor evidence finished a replay load'}
$split=Report partiallocal ($start+$finish+$actor.TrimEnd([char]10))
if($split.local_load_evidence.latest_observation -ne 'load_finished_awaiting_player' -or
   $split.local_load_evidence.player_sample_rows -ne 0) {throw 'Incomplete player row was counted'}
$ended=Report endedlocal ($start+$finish+$actor+$oldClose)
if($ended.local_load_evidence.latest_observation -ne 'scene_ended') {throw 'Closed scene reused prior actor evidence'}
$nostart=Report nostartlocal ($finish+$actor)
if($nostart.local_load_evidence.latest_observation -ne 'load_finished_without_observed_start') {throw 'A missing begin callback was inferred'}
$crossThread=Report crossthread ($start+($finish.Replace('thread=1','thread=2'))+$actor)
if($crossThread.local_load_evidence.latest_observation -ne 'load_finished_in_other_thread' -or
   $crossThread.local_load_evidence.load_finished_rows -ne 1 -or
   $crossThread.local_load_evidence.player_sample_rows -ne 1) {throw 'Foreign-thread callback paired with start'}
$badActors=@(
    "player_sample ms=3 epoch=0 guid=42 xyz=garbage model_valid=10`n",
    $actor.Replace('epoch=1','epoch=0'),
    $actor.Replace('epoch=1','epoch=4294967296'),
    $actor.Replace('guid=42','guid=0'),
    $actor.Replace('model_valid=0','model_valid=10'),
    $actor.Replace('heading_valid=0','heading_valid=2'),
    $actor.Replace('1.00000','NaN'),
    $actor.Replace('1.00000','9999999999999999999999999999999999999999999.00000'),
    $actor.Replace(' heading_valid=0 heading=0.000000',''),
    $actor.Replace(' heading=0.000000',' heading=0.000000 unexpected=1')
)
$malformed=Report malformedActor ($start+$finish+($badActors -join ''))
if($malformed.local_load_evidence.latest_observation -ne 'load_finished_awaiting_player' -or
   $malformed.local_load_evidence.player_sample_rows -ne 0) {throw 'Malformed or non-finite actor evidence accepted'}
Write-Output 'PASS menu-only handshake versus ordered local load/player; replay/close/partial rows fail closed; no paired-scene claim'
Write-Output "Fixtures=$cases"
