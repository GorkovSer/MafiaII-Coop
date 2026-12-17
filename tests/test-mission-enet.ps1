param([Parameter(Mandatory=$true)][string]$Toolchain,
    [string]$OutputDirectory='build/mission-enet')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$cc=Join-Path $Toolchain 'bin/i686-w64-mingw32-clang.exe'
$version=& $cc --version
if($LASTEXITCODE -ne 0 -or $version[0] -notmatch 'clang version 23\.1\.5'){throw 'Pinned clang23.1.5 required'}
& (Join-Path $root 'scripts/build-enet.ps1') -Toolchain $Toolchain -OutputDirectory $OutputDirectory
$out=Join-Path $root $OutputDirectory
$sources=@(foreach($name in @('mission_state','mission_wire','mission_replica','mission_inbox','mission_pump','mission_outbox','mission_enet','mission_send_policy','mission_fence')) {
    Join-Path $root ('src/coop/'+$name+'.c')
})
$sources+=Join-Path $root 'src/coop/joe_attempt.c'
foreach($name in @('restore_chain','quest_name','quest_transition','quest_observation','script_progress')){
    $sources+=Join-Path $root ("src/game/$name.c")
}
foreach($optimization in @('-O0','-O2')) {
    $exe=Join-Path $out ('test_mission_enet'+$optimization+'.exe')
    & $cc -std=c11 -Wall -Wextra -Werror -static $optimization `
        (Join-Path $PSScriptRoot 'test_mission_enet.c') @sources `
        -I (Join-Path $root 'third_party/enet/include') (Join-Path $out 'enet.a') -lws2_32 -lwinmm -o $exe
    if($LASTEXITCODE -ne 0){throw 'Mission ENet fixture build failed'}
    & $exe
    if($LASTEXITCODE -ne 0){throw 'Mission ENet fixture failed'}
    & $exe --joe
    if($LASTEXITCODE -ne 0){throw 'Joe host journal fixture failed'}
}
Write-Output 'Loopback UDP and synthetic gates only; no Mafia, negotiated live session or two-PC acceptance.'
