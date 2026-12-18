param([Parameter(Mandatory=$true)][string]$Toolchain, [string]$OutputDirectory = 'build/probe', [switch]$KeepPrivateSymbols)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$cc = Join-Path $Toolchain 'bin/i686-w64-mingw32-clang.exe'
if (!(Test-Path -LiteralPath $cc)) { throw 'LLVM-MinGW i686 compiler missing' }
$version = & $cc --version
if ($LASTEXITCODE -ne 0 -or $version[0] -notmatch 'clang version 23\.1\.5') {
    throw 'Expected pinned LLVM-MinGW 20261104 / clang 23.1.5'
}
$out = Join-Path $root $OutputDirectory
New-Item -ItemType Directory -Path $out -Force | Out-Null
. (Join-Path $PSScriptRoot 'build-provenance.ps1')
$buildRecord=Start-CoopBuildProvenance -Root $root -OutputDirectory $out -Kind runtime -KeepPrivateSymbols:$KeepPrivateSymbols
# Preserve optional developer symbols in a separate build folder; the shipped
# files retain their import/export directories without private PE debug data.
$playerLink=@(); if(!$KeepPrivateSymbols){$playerLink=@('-Wl,--strip-all','-Wl,--build-id=none')}
# Do not use wall-clock build time as an input to PE/COFF runtime hashes.
$common = @('-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-static', '-Wl,--no-insert-timestamp')
$missionSources=@(foreach($name in @('mission_state','mission_wire','mission_replica','mission_inbox','mission_pump','mission_outbox','mission_send_policy','mission_fence')) {
    Join-Path $root ('src/coop/'+$name+'.c')
})
foreach($name in @('test_mission_state','test_mission_batch','test_mission_host_backpressure','test_mission_wire','test_mission_replica','test_mission_inbox','test_mission_inbox_threads','test_mission_pump','test_mission_outbox','test_mission_baseline','test_mission_send_policy','test_mission_fence','test_mission_wire_fuzz')) {
    & $cc @common (Join-Path $root ('tests/'+$name+'.c')) @missionSources -o (Join-Path $out ($name+'.exe'))
    if($LASTEXITCODE -ne 0){throw "$name fixture build failed"}
}
& (Join-Path $PSScriptRoot 'build-enet.ps1') -Toolchain $Toolchain -OutputDirectory $OutputDirectory
$worldSource=Join-Path $root 'src/net/world_sync.c'
$netSources=@((Join-Path $root 'src/net/wire.c'),(Join-Path $root 'src/net/session.c'),$worldSource)
$registrySource=Join-Path $root 'src/game/entity_registry.c'
$entityMapSource=Join-Path $root 'src/game/entity_map.c'
$commandSource=Join-Path $root 'src/game/command_queue.c'
$progressSource=Join-Path $root 'src/game/script_progress.c'
$questSource=Join-Path $root 'src/game/quest_observation.c'
$questNameSource=Join-Path $root 'src/game/quest_name.c'
$questTransitionSource=Join-Path $root 'src/game/quest_transition.c'
$questDiagnosticsSource=Join-Path $root 'src/game/quest_diagnostics.c'
$saveLoadSource=Join-Path $root 'src/game/save_load_evidence.c'
& $cc @common -DCOOP_SAVE_LOAD_EVIDENCE_TEST (Join-Path $root 'tests/test_save_load_evidence.c') $saveLoadSource -o (Join-Path $out 'test_save_load_evidence.exe')
if($LASTEXITCODE -ne 0){throw 'Save-load evidence fixture build failed'}
$chainSource=Join-Path $root 'src/game/restore_chain.c'
$restoreSource=Join-Path $root 'src/game/restore_evidence.c'
$chainDeps=@($chainSource,$questNameSource,$questTransitionSource,$questSource,$progressSource)
& $cc @common (Join-Path $root 'tests/test_restore_chain.c') @chainDeps -o (Join-Path $out 'test_restore_chain.exe')
if($LASTEXITCODE -ne 0){throw 'Restore chain fixture build failed'}
& $cc @common -DCOOP_RESTORE_EVIDENCE_TEST (Join-Path $root 'tests/test_restore_evidence.c') $restoreSource @chainDeps -o (Join-Path $out 'test_restore_evidence.exe')
if($LASTEXITCODE -ne 0){throw 'Restore evidence fixture build failed'}
$loadCycleSource=Join-Path $root 'src/game/load_cycle.c'
$joeLocalSource=Join-Path $root 'src/game/joe_local_preview.c'
& $cc @common (Join-Path $root 'tests/test_joe_local_preview.c') $joeLocalSource $loadCycleSource $questNameSource -o (Join-Path $out 'test_joe_local_preview.exe')
if($LASTEXITCODE -ne 0){throw 'Local Joe observer fixture build failed'}
$remoteSource=Join-Path $root 'src/net/remote_snapshot.c'
$actorSource=Join-Path $root 'src/game/remote_actor.c'
$timelineSource=Join-Path $root 'src/net/remote_timeline.c'
$moveSource=Join-Path $root 'src/game/move_command.c'
$aiSource=Join-Path $root 'src/game/human_ai.c'
$playerControlSource=Join-Path $root 'src/game/player_control.c'
$scriptMoveSource=Join-Path $root 'src/game/script_move.c'
$scriptStateSource=Join-Path $root 'src/game/script_move_state.c'
$netLink=@('-I',(Join-Path $root 'third_party/enet/include'),(Join-Path $out 'enet.a'),'-lws2_32','-lwinmm','-lbcrypt')
& $cc @common (Join-Path $root 'tests/test_mission_enet.c') @missionSources (Join-Path $root 'src/coop/mission_enet.c') (Join-Path $root 'src/coop/joe_attempt.c') @chainDeps -o (Join-Path $out 'test_mission_enet.exe') @netLink
if($LASTEXITCODE -ne 0){throw 'Mission ENet adapter fixture build failed'}
& $cc @common -shared (Join-Path $root 'src/probe/probe.c') '-Wl,--kill-at' -o (Join-Path $out 'coop_probe.dll')
if ($LASTEXITCODE -ne 0) { throw 'Probe DLL build failed' }
& $cc @common @playerLink -DCOOP_OBSERVER -shared (Join-Path $root 'src/probe/probe.c') (Join-Path $root 'src/probe/observer.c') $saveLoadSource $restoreSource $chainSource (Join-Path $root 'src/probe/instance_test.c') (Join-Path $root 'src/probe/background_test.c') (Join-Path $root 'src/probe/profile.c') (Join-Path $root 'src/game/telemetry.c') (Join-Path $root 'src/game/story_test.c') (Join-Path $root 'src/game/model_test.c') (Join-Path $root 'src/game/human_test.c') (Join-Path $root 'src/game/visual_test.c') $registrySource $entityMapSource $commandSource $progressSource $loadCycleSource $joeLocalSource $questSource $questNameSource $questTransitionSource $questDiagnosticsSource $actorSource $timelineSource $moveSource $aiSource $playerControlSource $scriptMoveSource $scriptStateSource (Join-Path $root 'src/net/game_bridge.c') $remoteSource @netSources '-Wl,--kill-at' -o (Join-Path $out 'coop_observer.dll') -ladvapi32 @netLink
if ($LASTEXITCODE -ne 0) { throw 'Event observer DLL build failed' }
& $cc @common (Join-Path $root 'tests/test_instance_test.c') -o (Join-Path $out 'test_instance_test.exe')
if($LASTEXITCODE -ne 0){throw 'Instance import fixture build failed'}
& $cc @common -DCOOP_PROFILE_TEST -shared (Join-Path $root 'src/probe/probe.c') (Join-Path $root 'src/probe/profile.c') '-Wl,--kill-at' -o (Join-Path $out 'coop_profile_probe.dll')
if ($LASTEXITCODE -ne 0) { throw 'Profile redirect test DLL build failed' }
& $cc @common -mwindows (Join-Path $root 'tests/profile_host.c') -o (Join-Path $out 'profile_host.exe') -lshell32
if ($LASTEXITCODE -ne 0) { throw 'Profile test host build failed' }
& $cc @common @playerLink -municode (Join-Path $root 'src/launcher/probe_launcher.c') (Join-Path $root 'src/launcher/window.c') (Join-Path $root 'src/launcher/user_process.c') -o (Join-Path $out 'probe_launcher.exe') -luser32 -lpsapi -ladvapi32
if ($LASTEXITCODE -ne 0) { throw 'Launcher build failed' }
& $cc @common -mwindows (Join-Path $root 'tests/probe_host.c') -o (Join-Path $out 'probe_host.exe')
if ($LASTEXITCODE -ne 0) { throw 'Probe test host build failed' }
& $cc @common (Join-Path $root 'tests/test_wire.c') (Join-Path $root 'src/net/wire.c') $worldSource -o (Join-Path $out 'test_wire.exe')
if ($LASTEXITCODE -ne 0) {throw 'Wire test build failed'}
& $cc @common (Join-Path $root 'tests/test_world_sync.c') $worldSource -o (Join-Path $out 'test_world_sync.exe')
if ($LASTEXITCODE -ne 0) {throw 'World agreement fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_remote_actor.c') $actorSource $remoteSource $timelineSource (Join-Path $root 'src/net/wire.c') $worldSource -o (Join-Path $out 'test_remote_actor.exe')
if ($LASTEXITCODE -ne 0) {throw 'Remote actor fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_replication_foundation.c') $actorSource $entityMapSource $timelineSource $remoteSource (Join-Path $root 'src/net/wire.c') $worldSource -o (Join-Path $out 'test_replication_foundation.exe')
if ($LASTEXITCODE -ne 0) {throw 'Replication foundation fixture build failed'}
& $cc @common -DCOOP_TELEMETRY_TEST -DCOOP_QUEST_DIAGNOSTICS_TEST (Join-Path $root 'tests/telemetry_host.c') (Join-Path $root 'tests/telemetry_joe_fixture.c') (Join-Path $root 'src/game/telemetry.c') $progressSource $loadCycleSource $joeLocalSource $questSource $questNameSource $questTransitionSource $questDiagnosticsSource $playerControlSource -o (Join-Path $out 'telemetry_host.exe')
if ($LASTEXITCODE -ne 0) {throw 'Telemetry fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_script_progress.c') $progressSource -o (Join-Path $out 'test_script_progress.exe')
if ($LASTEXITCODE -ne 0) {throw 'Script progress fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_load_cycle.c') $loadCycleSource -o (Join-Path $out 'test_load_cycle.exe')
if ($LASTEXITCODE -ne 0) {throw 'Load cycle fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_quest_observation.c') (Join-Path $root 'src/game/quest_observation.c') -o (Join-Path $out 'test_quest_observation.exe')
if ($LASTEXITCODE -ne 0) {throw 'Quest observation fixture build failed'}
& $cc @common -DCOOP_QUEST_DIAGNOSTICS_TEST (Join-Path $root 'tests/test_quest_diagnostics.c') $questSource $questNameSource $questTransitionSource $questDiagnosticsSource -o (Join-Path $out 'test_quest_diagnostics.exe')
if($LASTEXITCODE -ne 0){throw 'Quest diagnostics fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_quest_name.c') $questNameSource -o (Join-Path $out 'test_quest_name.exe')
if($LASTEXITCODE -ne 0){throw 'Quest name fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_quest_transition.c') (Join-Path $root 'src/game/quest_transition.c') $questNameSource -o (Join-Path $out 'test_quest_transition.exe')
if($LASTEXITCODE -ne 0){throw 'Quest transition evidence fixture build failed'}
& $cc @common -municode (Join-Path $root 'src/tools/questcheck.c') $questSource $questNameSource -o (Join-Path $out 'coop_questcheck.exe') -ladvapi32
if($LASTEXITCODE -ne 0){throw 'Quest diagnostic utility build failed'}
& $cc @common (Join-Path $root 'tests/test_entity_registry.c') $registrySource -o (Join-Path $out 'test_entity_registry.exe')
if ($LASTEXITCODE -ne 0) {throw 'Entity registry fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_command_queue.c') $commandSource -o (Join-Path $out 'test_command_queue.exe')
if ($LASTEXITCODE -ne 0) {throw 'Command queue fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_move_reentry.c') $moveSource $commandSource -o (Join-Path $out 'test_move_reentry.exe')
if ($LASTEXITCODE -ne 0) { throw 'Move reentry fixture build failed' }
& $cc @common (Join-Path $root 'tests/test_script_move_state.c') $scriptStateSource -o (Join-Path $out 'test_script_move_state.exe')
if ($LASTEXITCODE -ne 0) { throw 'Script movement state fixture build failed' }
& $cc @common (Join-Path $root 'tests/test_script_move_reentry.c') $scriptMoveSource $scriptStateSource $aiSource -o (Join-Path $out 'test_script_move_reentry.exe')
if ($LASTEXITCODE -ne 0) { throw 'Script movement reentry fixture build failed' }
& $cc @common -mwindows (Join-Path $root 'tests/input_host.c') -o (Join-Path $out 'input_host.exe') -ldinput8 -ldxguid -luser32
if ($LASTEXITCODE -ne 0) {throw 'Optional input diagnostic build failed'}
& $cc @common -municode (Join-Path $root 'src/tools/native_input.c') -o (Join-Path $out 'coop_input.exe') -ladvapi32 -luser32
if ($LASTEXITCODE -ne 0) {throw 'Native menu input helper build failed'}
& $cc @common (Join-Path $root 'tests/session_peer.c') @netSources -o (Join-Path $out 'session_peer.exe') @netLink
if ($LASTEXITCODE -ne 0) {throw 'Session fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_host_view_order.c') @netSources -o (Join-Path $out 'test_host_view_order.exe') @netLink
if($LASTEXITCODE -ne 0){throw 'Host spectator ordering fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_session_handshake_order.c') @netSources -o (Join-Path $out 'test_session_handshake_order.exe') @netLink
if($LASTEXITCODE -ne 0){throw 'Handshake ordering fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_session_busy.c') @netSources -o (Join-Path $out 'test_session_busy.exe') @netLink
if($LASTEXITCODE -ne 0){throw 'Session busy recovery fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_session_retry.c') @netSources -o (Join-Path $out 'test_session_retry.exe') @netLink
if ($LASTEXITCODE -ne 0) {throw 'Session retry fixture build failed'}
& $cc @common -municode (Join-Path $root 'tests/network_bridge_host.c') (Join-Path $root 'src/net/game_bridge.c') $remoteSource @netSources -o (Join-Path $out 'network_bridge_host.exe') @netLink
if ($LASTEXITCODE -ne 0) {throw 'Network thread fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_remote_snapshot.c') $remoteSource @netSources -o (Join-Path $out 'test_remote_snapshot.exe') @netLink
if ($LASTEXITCODE -ne 0) {throw 'Remote validity fixture build failed'}
& $cc @common (Join-Path $root 'src/tools/netcheck.c') @netSources -o (Join-Path $out 'coop_netcheck.exe') @netLink
if ($LASTEXITCODE -ne 0) {throw 'Passive network diagnostic build failed'}
& $cc @common -municode (Join-Path $root 'tests/visual_bridge_host.c') (Join-Path $root 'src/net/game_bridge.c') (Join-Path $root 'src/game/visual_test.c') $registrySource $timelineSource $remoteSource @netSources -o (Join-Path $out 'visual_bridge_host.exe') @netLink
if ($LASTEXITCODE -ne 0) {throw 'Visual scope fixture build failed'}
& $cc @common (Join-Path $root 'tests/test_bridge_clock.c') $remoteSource @netSources -o (Join-Path $out 'test_bridge_clock.exe') @netLink
if ($LASTEXITCODE -ne 0) {throw 'Bridge clock fixture build failed'}
& $cc @common '-I' (Join-Path $root 'src/net') (Join-Path $root 'tests/joe_view_peer.c') @netSources -o (Join-Path $out 'joe_view_peer.exe') @netLink
if ($LASTEXITCODE -ne 0) {throw 'Synthetic Joe spectator peer fixture build failed'}
& $cc @common (Join-Path $root 'tests/visual_peer.c') @netSources -o (Join-Path $out 'visual_peer.exe') @netLink
if ($LASTEXITCODE -ne 0) {throw 'Visual synthetic peer build failed'}
& $cc @common -municode -DCOOP_VISUAL_EVENT_TEST (Join-Path $root 'tests/visual_events_host.c') (Join-Path $root 'src/game/visual_test.c') $registrySource $timelineSource $remoteSource (Join-Path $root 'src/net/wire.c') $worldSource -o (Join-Path $out 'visual_events_host.exe')
if ($LASTEXITCODE -ne 0) {throw 'Visual event fixture build failed'}
Complete-CoopBuildProvenance -Root $root -OutputDirectory $out -Record $buildRecord -Artifacts @('coop_observer.dll','probe_launcher.exe')
Get-FileHash -LiteralPath (Join-Path $out 'coop_probe.dll'),(Join-Path $out 'probe_launcher.exe'),(Join-Path $out 'probe_host.exe') | Format-Table
