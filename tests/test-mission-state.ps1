# Future checks only: do not invoke during the user's code-only work period.
param([Parameter(Mandatory=$true)][string]$Toolchain,
    [string]$OutputDirectory='build/mission-state')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$cc=Join-Path $Toolchain 'bin/i686-w64-mingw32-clang.exe'
$version=& $cc --version
if($LASTEXITCODE -ne 0 -or $version[0] -notmatch 'clang version 23\.1\.5'){throw 'Pinned clang23.1.5 required'}
$out=Join-Path $root $OutputDirectory
[void][IO.Directory]::CreateDirectory($out)
foreach($optimization in @('-O0','-O2')) {
    foreach($name in @('test_mission_state','test_mission_batch','test_mission_host_backpressure','test_mission_wire','test_mission_replica','test_mission_inbox','test_mission_inbox_threads','test_mission_pump','test_mission_outbox','test_mission_baseline','test_mission_send_policy','test_mission_fence','test_mission_wire_fuzz')) {
        $exe=Join-Path $out ($name+$optimization+'.exe')
        & $cc -std=c11 -Wall -Wextra -Werror -static $optimization (Join-Path $PSScriptRoot ($name+'.c')) `
            (Join-Path $root 'src/coop/mission_state.c') (Join-Path $root 'src/coop/mission_wire.c') `
            (Join-Path $root 'src/coop/mission_replica.c') (Join-Path $root 'src/coop/mission_inbox.c') `
            (Join-Path $root 'src/coop/mission_pump.c') (Join-Path $root 'src/coop/mission_outbox.c') `
            (Join-Path $root 'src/coop/mission_send_policy.c') (Join-Path $root 'src/coop/mission_fence.c') -o $exe
        if($LASTEXITCODE -ne 0){throw "$name build failed"}
        & $exe
        if($LASTEXITCODE -ne 0){throw "$name scenarios failed"}
    }
}
Write-Output 'Synthetic mission-state/codec checks only; no campaign or transport acceptance.'
