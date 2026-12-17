$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'owned-game-launch-guard.ps1')

$image='C:\Test Game\pc\mafia2.exe'
$creation='134000000000000001'
function Require([bool]$condition,[string]$label){if(!$condition){throw $label}}
Require (Test-CoopOwnedLaunch 120 $image $creation 120 $image $creation) 'exact launch'
Require (!(Test-CoopOwnedLaunch 120 $image $creation 121 $image $creation)) 'different PID'
Require (!(Test-CoopOwnedLaunch 120 $image $creation 120 $image '134000000000000002')) 'reused PID'
Require (!(Test-CoopOwnedLaunch 120 $image $creation 120 'C:\Other Install\pc\mafia2.exe' $creation)) 'wrong image'
Require (!(Test-CoopOwnedLaunch 120 '' $creation 120 $image $creation)) 'missing path'
Require (!(Test-CoopOwnedLaunch 120 $image '' 120 $image $creation)) 'missing expected FILETIME'
Require (!(Test-CoopOwnedLaunch 120 $image $creation 120 $image '')) 'missing observed FILETIME'
Require (!(Test-CoopOwnedLaunch 120 $image '00' 120 $image '00')) 'zero or noncanonical FILETIME'
Require (!(Test-CoopOwnedLaunch 120 $image '18446744073709551616' 120 $image '18446744073709551616')) 'overflow FILETIME'
Require (!(Test-CoopOwnedLaunch 120 'C:\Test Game\..\pc\mafia2.exe' $creation 120 'C:\Test Game\..\pc\mafia2.exe' $creation)) 'traversal path'
Require (!(Test-CoopOwnedLaunch 120 'pc\mafia2.exe' $creation 120 'pc\mafia2.exe' $creation)) 'relative path'

# Exercise refusal from real entry points without compilation, process or audio.
$refused=$false
try { & (Join-Path $PSScriptRoot 'mute-owned-game.ps1') -GamePid 120 }
catch { if($_.Exception.Message -notlike 'Refused: provide*'){throw};$refused=$true }
Require $refused 'PID-only invocation must refuse'
$refused=$false
try { & (Join-Path $PSScriptRoot 'watch-owned-game-audio.ps1') -PreviewRoot 'unused' -RunDirectory 'unused' }
catch { if($_.Exception.Message -notlike 'Refused: watcher lacks*'){throw};$refused=$true }
Require $refused 'automatic watcher must refuse before preflight'
Require (!('CoopAudioMute' -as [type])) 'tests must not initialize Core Audio or compile the interop'
Write-Output 'PASS owned launch guard: exact identity only; missing, mismatched and reused PID refuse; no audio'
