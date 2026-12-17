param([string]$BuildDirectory='build/visual-network-20261124')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe=Join-Path (Join-Path $root $BuildDirectory) 'visual_bridge_host.exe'
$caseRoot=Join-Path $root ('work/visual-network-tests/'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $caseRoot -Force | Out-Null
$port=Get-Random -Minimum 32000 -Maximum 45000
$key=('0'*63)+'1'
function New-VisualCase([string]$name,[string]$role,[string]$sceneKey,[int]$flag=1) {
    $dir=Join-Path $caseRoot $name
    New-Item -ItemType Directory -Path $dir -Force | Out-Null
    $log=Join-Path $dir 'probe.log'; [IO.File]::WriteAllText($log,'')
    [IO.File]::WriteAllText((Join-Path $dir 'coop-session.ini'),
        "[network]`r`nrole=$role`r`naddress=127.0.0.1`r`nport=$port`r`nvisual_only=$flag`r`nscene_key=$sceneKey`r`n")
    return $log
}
$eventsLog=New-VisualCase 'event-policy' 'host' $key
& (Join-Path (Join-Path $root $BuildDirectory) 'visual_events_host.exe') $eventsLog
if($LASTEXITCODE -ne 0) {throw 'Visual event policy fixture failed'}
$exitLog=New-VisualCase 'normal-exit' 'host' $key
& (Join-Path (Join-Path $root $BuildDirectory) 'visual_events_host.exe') $exitLog exit
if($LASTEXITCODE -ne 0) {throw 'Visual teardown without shutdown fixture failed'}
foreach($bad in @('',('0'*63),('g'*64),('0'*64))) {
    $badLog=New-VisualCase ('bad-'+[Guid]::NewGuid().ToString('N')) 'host' $bad
    & $exe $badLog 0 2
    if($LASTEXITCODE -ne 0) {throw 'Invalid scene key was not refused'}
}
$badLog=New-VisualCase 'bad-flag' 'host' $key 2
& $exe $badLog 0 2
if($LASTEXITCODE -ne 0) {throw 'Invalid visual mode flag was not refused'}
foreach($match in @($true,$false)) {
    $prefix=if($match){'matching'}else{'mismatching'}
    $guestKey=if($match){$key}else{('0'*63)+'2'}
    $logs=@((New-VisualCase "$prefix-host" 'host' $key),(New-VisualCase "$prefix-guest" 'guest' $guestKey))
    $expected=if($match){1}else{0}
    $processes=@()
    for($i=0;$i -lt 2;$i++) {
        # Allow the guest to service a real host departure before its own exit.
        $duration=if($match -and $i -eq 1){6200}else{5000}
        $processes+=Start-Process -FilePath $exe -ArgumentList @(('"'+$logs[$i]+'"'),"$duration","$expected") `
            -WindowStyle Hidden -PassThru -RedirectStandardOutput (Join-Path $caseRoot "$prefix-$i.txt") `
            -RedirectStandardError (Join-Path $caseRoot "$prefix-$i.err")
    }
    foreach($process in $processes) {$process.WaitForExit(); if($process.ExitCode -ne 0){throw "Visual scope fixture failed: $prefix"}}
    foreach($log in $logs) {
        $events=@(Get-Content -LiteralPath $log | Where-Object {$_ -like 'network=*'})
        if(!$events.Count -or @($events | Where-Object {$_ -notmatch ' ms=\d+ utc_ms=\d+$'}).Count) {
            throw 'Network evidence is missing monotonic/UTC timestamps'
        }
    }
    if($match) {
        $guestEvents=@(Get-Content -LiteralPath $logs[1] | Where-Object {$_ -like 'network=*'} |
            ForEach-Object {($_ -split ' ')[0]})
        if(@($guestEvents | Where-Object {$_ -eq 'network=host_closed'}).Count -ne 1 -or
           ($guestEvents -join ' ') -notmatch 'network=host_closed network=disconnected network=retry_wait' -or
           $guestEvents[-1] -ne 'network=stopped') {throw 'Missing clean host close or guest backoff'}
        foreach($log in $logs) {
            $trace=Get-Content -LiteralPath $log -Raw
            if($trace -notmatch '(?ms)^visual_test=scene_approval_ended .*?^network=stopped ') {
                throw 'Network stopped before the approved scene was withdrawn'
            }
        }
        Write-Output 'PASS game_done without shutdown closed the host and notified the visual guest exactly once'
    }
    for($i=0;$i -lt 2;$i++) {Get-Content (Join-Path $caseRoot "$prefix-$i.txt")}
    $port++
}
# The synthetic bridge only reads its sibling's bytes; it never loads a DLL.
# Missing bytes must refuse startup; a different runtime with the same nominal
# module version, EXE and scene must fail HELLO, not merely hide the avatar.
$other=Join-Path $caseRoot 'other'
[void][IO.Directory]::CreateDirectory($other)
$copy=Join-Path $other 'visual_bridge_host.exe'
Copy-Item -LiteralPath $exe -Destination $copy
$missing=New-VisualCase 'missing-runtime' 'guest' $key
& $copy $missing 0 2
if($LASTEXITCODE -or !(Select-String -LiteralPath $missing -Pattern '^network=build_unreadable ')){
    throw 'Missing test module bytes not refused'
}
[IO.File]::WriteAllBytes((Join-Path $other 'coop_observer.dll'),[byte[]]@(1,2,3,4))
$hostLog=New-VisualCase 'build-host' 'host' $key
$guestLog=New-VisualCase 'build-guest' 'guest' $key
$a=Start-Process -FilePath $exe -ArgumentList @(('"'+$hostLog+'"'),'3800','3') -WindowStyle Hidden -PassThru
$b=Start-Process -FilePath $copy -ArgumentList @(('"'+$guestLog+'"'),'3300','3') -WindowStyle Hidden -PassThru
foreach($process in @($a,$b)){
    if(!$process.WaitForExit(9000) -or $process.ExitCode -ne 0){throw 'Different builds reached ready'}
}
if(!(Select-String -LiteralPath $hostLog -Pattern '^network=reject_compatibility ') -or
   !(Select-String -LiteralPath $guestLog -Pattern '^network=retry_refused ') -or
    (Select-String -LiteralPath $guestLog -Pattern '^network=(ready_guest|retry_connecting) ')){
    throw 'Mismatched build rejection was not conclusive'
}
Write-Output 'PASS missing runtime fails closed and unequal runtime bytes reject before readiness'
Write-Output 'PASS visual scene match/mismatch, withdrawal, physical authority isolation and stopped-zero'
Write-Output 'Synthetic loopback fixtures only; no Mafia process or two-PC acceptance.'
