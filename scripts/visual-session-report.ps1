param([Parameter(Mandatory=$true)][string]$SessionDirectory,
      [ValidateRange(0,60)][int]$WaitForExitSeconds=0)
$ErrorActionPreference='Stop'
# Read-only evidence summary. A running session has no exit/profile verdict yet.
$directory=(Resolve-Path -LiteralPath $SessionDirectory).Path
$resultPath=Join-Path $directory 'launch-result.json'
$exitResult=$null
$wait=[Diagnostics.Stopwatch]::StartNew()
do {
    if(Test-Path -LiteralPath $resultPath) {
        try {$exitResult=Get-Content -LiteralPath $resultPath -Raw | ConvertFrom-Json}
        catch {if($WaitForExitSeconds -eq 0) {throw}}
        if($null -ne $exitResult -and $exitResult.waited_for_exit -eq $true) {break}
    }
    if($wait.Elapsed.TotalSeconds -ge $WaitForExitSeconds) {break}
    Start-Sleep -Milliseconds 50
} while($true)
$log=Join-Path $directory 'probe.log'
if((Get-Item -LiteralPath $log).Length -gt 8MB) {throw 'Probe log exceeds the bounded report size'}
$text=[IO.File]::ReadAllText($log)
$events=[regex]::Matches($text,'(?m)^visual_test=(\w+) value=(\d+) ms=(\d+) thread=\d+\r?$')
$counts=@{}
$ownership=@{}
foreach($event in $events) {
    $name=$event.Groups[1].Value; $id=$event.Groups[2].Value
    if(!$counts.ContainsKey($name)) {$counts[$name]=0}
    $counts[$name]++
    if($name -in @('creation_registry_confirmed','release_requested','release_returned','removal_registry_confirmed')) {
        if(!$ownership.ContainsKey($id)) {$ownership[$id]=@{created=0;requested=0;returned=0;absent=0}}
        $field=switch($name) {
            creation_registry_confirmed {'created'}
            release_requested {'requested'}
            release_returned {'returned'}
            removal_registry_confirmed {'absent'}
        }
        $ownership[$id][$field]++
    }
}
$samples=[regex]::Matches($text,'(?m)^visual_sample ms=(\d+) phase=\d+ xyz=([^\r\n]+)\r?$')
$span=if($samples.Count -ge 2) {
    [long]$samples[$samples.Count-1].Groups[1].Value-[long]$samples[0].Groups[1].Value
} else {$null}
$balanced=$null
if($null -ne $exitResult -and $exitResult.waited_for_exit -eq $true) {
    $balanced=$ownership.Count -gt 0
    foreach($entry in $ownership.Values) {
        if($entry.created -ne $entry.requested -or $entry.created -ne $entry.returned -or
           $entry.created -ne $entry.absent) {$balanced=$false}
    }
}
$network=[regex]::Matches($text,'(?m)^network=(\w+) [^\r\n]*')
$networkState=if($network.Count) {$network[$network.Count-1].Groups[1].Value} else {$null}
$networkCounts=@{}
foreach($event in $network) {
    $name=$event.Groups[1].Value
    if(!$networkCounts.ContainsKey($name)) {$networkCounts[$name]=0}
    $networkCounts[$name]++
}
$timeline=New-Object 'System.Collections.Generic.List[object]'
$timedEvents=0
foreach($event in $network) {
    $line=$event.Value
    $tick=$null;$utc=$null;$sent=$null;$received=$null
    if($line -match ' ms=(\d+)(?: |$)') {$tick=[long]$Matches[1];$timedEvents++}
    if($line -match ' utc_ms=(\d+)(?: |$)') {$utc=[long]$Matches[1]}
    if($line -match ' sent=(\d+)(?: |$)') {$sent=[long]$Matches[1]}
    if($line -match ' received=(\d+)(?: |$)') {$received=[long]$Matches[1]}
    $timeline.Add([pscustomobject]@{event=$event.Groups[1].Value;tick_ms=$tick;
        utc_ms=$utc;sent=$sent;received=$received})
}
# Preserve old logs honestly: no timestamps inferred from adjacent player samples.
$timelineDropped=[Math]::Max(0,$timeline.Count-256)
$timeline=@($timeline | Select-Object -Last 256)
# Optional diagnostics from newer runtime logs. Missing/partial rows never
# become an invented zero or a claim of complete load/script readiness.
$cycleRows=[regex]::Matches($text,'(?m)^script_progress [^\r\n]*')
$cycleValid=0;$cycleMissing=0;$cycleInvalid=0;$cycleOrdered=$true
$cycleFirst=$null;$cycleLast=$null;$cyclePhase=$null
foreach($row in $cycleRows) {
    $startFields=[regex]::Matches($row.Value,'(?<!\S)load_starts=([^ ]*)(?= |$)')
    $phaseFields=[regex]::Matches($row.Value,'(?<!\S)load_phase=([^ ]*)(?= |$)')
    if(!$startFields.Count -and !$phaseFields.Count) {$cycleMissing++;continue}
    if($startFields.Count -ne 1 -or $phaseFields.Count -ne 1) {$cycleInvalid++;continue}
    $starts=$startFields[0];$phase=$phaseFields[0]
    [uint32]$startValue=0;[uint32]$phaseValue=0
    if(!$starts.Success -or !$phase.Success -or
       $starts.Groups[1].Value -notmatch '^\d+$' -or $phase.Groups[1].Value -notmatch '^\d+$' -or
       ![uint32]::TryParse($starts.Groups[1].Value,[ref]$startValue) -or
       ![uint32]::TryParse($phase.Groups[1].Value,[ref]$phaseValue) -or $phaseValue -gt 4) {
        $cycleInvalid++;continue
    }
    if($null -ne $cycleLast -and $startValue -lt $cycleLast) {$cycleOrdered=$false}
    if($null -eq $cycleFirst) {$cycleFirst=$startValue}
    $cycleLast=$startValue;$cyclePhase=$phaseValue;$cycleValid++
}
$cycleOrderVerdict=if(!$cycleOrdered) {$false}
    elseif($cycleValid -ge 2 -and !$cycleMissing -and !$cycleInvalid) {$true}
    else {$null}
$cycleSummary=[pscustomobject]@{
    rows_with_cycle_fields=$cycleValid
    rows_without_cycle_fields=$cycleMissing
    invalid_cycle_rows=$cycleInvalid
    first_valid_starts=$cycleFirst
    last_valid_starts=$cycleLast
    last_valid_phase=$cyclePhase
    observed_counter_nondecreasing=$cycleOrderVerdict
    world_identity_verified=$false
    proves_script_ready=$false
}
# Local callback evidence, never a peer/mission/physical world grant. Only
# complete rows are considered, so a live writer's final partial row stays unknown.
# Match the producer's complete row (including flags and model/heading values).
$coord='(?<number>-?(?:0|[1-9][0-9]*)\.[0-9]{5})'
$xyz="$coord,$coord,$coord"
$head='(?<number>-?(?:0|[1-9][0-9]*)\.[0-9]{6})'
$actor="player_sample ms=(?<tick>[0-9]+) epoch=(?<epoch>[1-9][0-9]*) guid=(?<guid>[1-9][0-9]*) xyz=$xyz model_valid=[01] model=$xyz heading_valid=[01] heading=$head"
$lifecycle='observer=(?<event>load_started|load_finished|mission_before_close|mission_close|game_done|shutdown) value=[0-9]+ thread=(?<thread>[1-9][0-9]*) detail=[0-9]+'
$callbacks=[regex]::Matches($text,"(?m)^(?:$lifecycle|$actor)\r?\n")
$localStarts=0;$localFinishes=0;$localSamples=0
$startThread=[uint32]0
$localStage='no_local_load_observed'
foreach($callback in $callbacks) {
    $event=$callback.Groups['event'].Value
    $thread=[uint32]0
    if($event -and ![uint32]::TryParse($callback.Groups['thread'].Value,[ref]$thread)){continue}
    switch($event) {
        'load_started' {$localStarts++;$startThread=$thread;$localStage='load_started'}
        'load_finished' {
            $localFinishes++
            if($localStage -ne 'load_started') {$localStage='load_finished_without_observed_start'}
            # A cross-thread finish is real evidence, but may not be for the
            # same begin. This conservatively undercounts local pairing.
            elseif($thread -ne $startThread) {$localStage='load_finished_in_other_thread'}
            else {$localStage='load_finished_awaiting_player'}
        }
        'shutdown' {$localStage='scene_ended'}
        '' {
            $tick=[uint64]0;$epoch=[uint32]0;$guid=[uint32]0
            if(![uint64]::TryParse($callback.Groups['tick'].Value,[ref]$tick) -or
               ![uint32]::TryParse($callback.Groups['epoch'].Value,[ref]$epoch) -or
               ![uint32]::TryParse($callback.Groups['guid'].Value,[ref]$guid)){break}
            $finite=$true
            foreach($number in $callback.Groups['number'].Captures) {
                $value=[single]0
                if(![single]::TryParse($number.Value,[Globalization.NumberStyles]::Float,
                    [Globalization.CultureInfo]::InvariantCulture,[ref]$value) -or
                    [single]::IsNaN($value) -or [single]::IsInfinity($value)) {$finite=$false;break}
            }
            if(!$finite){break}
            $localSamples++
            if($localStage -eq 'load_finished_awaiting_player') {$localStage='local_player_after_load'}
        }
        default {
            # The old scene can close as part of a load already in progress.
            if($localStage -ne 'load_started') {$localStage='scene_ended'}
        }
    }
}
$localLoadEvidence=[pscustomobject]@{
    latest_observation=$localStage
    load_started_rows=$localStarts
    load_finished_rows=$localFinishes
    player_sample_rows=$localSamples
    proves_paired_scene=$false
}
# Historical native observations in THIS log. These are heartbeats, not
# completions. Keep retries separated; clocks and load numbers on two PCs
# are unrelated. Never infer a current HUD state, shared attempt or game apply.
$joeLoads=New-Object 'System.Collections.Generic.List[object]'
$joeCurrent=$null;$joeLastTick=[uint64]0;$joeInvalid=0;$joeDropped=0;$joePartial=$false
$joePattern='^joe_local_observation status=(active|done|failed|withdrawn) load_starts=([1-9][0-9]{0,9}) observer_only=1 shared_attempt_verified=0 guest_applied=0 ms=(0|[1-9][0-9]{0,19})\z'
foreach($row in [regex]::Matches($text,'(?m)^joe_local_observation[^\n]*(?:\n|\z)')) {
    if(!$row.Value.EndsWith("`n")) {$joePartial=$true;continue}
    $line=$row.Value.Substring(0,$row.Value.Length-1)
    if($line.EndsWith("`r")) {$line=$line.Substring(0,$line.Length-1)}
    if($line -cnotmatch $joePattern) {$joeInvalid++;continue}
    $status=$Matches[1];$load=[uint32]0;$tick=[uint64]0
    if(![uint32]::TryParse($Matches[2],[ref]$load) -or ![uint64]::TryParse($Matches[3],[ref]$tick) -or
       (!$tick -and $status -ne 'withdrawn') -or ($joeCurrent -and ($load -lt $joeCurrent.local_load_starts -or
       $tick -lt $joeLastTick -or ($tick -eq $joeLastTick -and $status -ne 'withdrawn')))) {$joeInvalid++;continue}
    if(!$joeCurrent -or $load -ne $joeCurrent.local_load_starts) {
        if($joeLoads.Count -eq 16) {$joeLoads.RemoveAt(0);$joeDropped++}
        $joeCurrent=[pscustomobject]@{local_load_starts=$load;active_rows=0;done_rows=0;failed_rows=0;withdrawn_rows=0}
        $joeLoads.Add($joeCurrent)
    }
    $field=$status+'_rows';$joeCurrent.$field++;$joeLastTick=$tick
}
$joeHistory=[pscustomobject]@{historical_heartbeats_only=$true;loads=$joeLoads.ToArray();
    omitted_load_groups=$joeDropped;invalid_rows=$joeInvalid;ignored_partial_tail=$joePartial;
    shared_attempt_verified=$false;guest_applied=$false}
[pscustomobject]@{
    schema=1
    evidence_only=$true
    visual_samples=$samples.Count
    visual_sample_span_ms=$span
    visual_events=$counts
    model_lifetimes=$ownership
    model_lifetimes_balanced_after_exit=$balanced
    last_network_event=$networkState
    network_events=$networkCounts
    network_timeline=$timeline
    network_timeline_dropped=$timelineDropped
    network_events_without_tick=($network.Count-$timedEvents)
    network_clock_note='tick_ms is local monotonic time; utc_ms requires synchronized PC clocks; null means unavailable'
    load_cycle_diagnostics=$cycleSummary
    local_load_evidence=$localLoadEvidence
    joe_local_observation=$joeHistory
    launch_result=$exitResult
    exit_evidence_wait_timed_out=($WaitForExitSeconds -gt 0 -and
        ($null -eq $exitResult -or $exitResult.waited_for_exit -ne $true))
    requires_visual_observation=$true
    proves_two_game_clients=$false
} | ConvertTo-Json -Depth 6
