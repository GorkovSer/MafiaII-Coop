param([Parameter(Mandatory=$true)][string]$PreviewRoot,
      [string]$GameDirectory='C:\Games\Mafia II Classic')
$ErrorActionPreference='Stop'
# Preparation only: verifies the real isolated launch plan without starting Mafia.
if(Get-Process mafia2 -ErrorAction SilentlyContinue){throw 'Run preparation checks with no game open'}
$entry=Join-Path $PreviewRoot 'scripts/start-visual-session.ps1'
foreach($mode in @('default','fixed','adaptive','AdApTiVe')) {
    $options=@{Role='host';Address='127.0.0.1';GameDirectory=$GameDirectory;PrepareOnly=$true;SecondScreen=$true}
    if($mode -ne 'default'){$options.AvatarInterpolation=$mode}
    $plan=& $entry @options
    $expected=if($mode -eq 'default'){'fixed'}else{$mode.ToLowerInvariant()}
    if($plan.game_started -or $plan.original_profile_written -or
       $plan.arguments.AvatarInterpolation -cne $expected -or
       !$plan.arguments.VisualNetwork -or !$plan.arguments.Windowed -or !$plan.arguments.SecondScreen) {
        throw "Unsafe or incorrect isolated launch plan: $mode"
    }
}
# Old requests and the ordinary GUI leave quest diagnostics OFF. Explicit
# opt-in only selects the bounded read-only path, never SAVE/restore hooks.
if($plan.arguments.ContainsKey('EnableHostJoeSpectator') -or $plan.arguments.ContainsKey('QuestObservationKey') -or $plan.arguments.ContainsKey('QuestObservationSamples') -or $plan.arguments.ContainsKey('QuestObservationName')){throw 'Implicit local Joe observer'}
$joe=& $entry -Role host -Address 127.0.0.1 -GameDirectory $GameDirectory -PrepareOnly -ObserveLocalJoe
if($joe.arguments.ContainsKey('EnableHostJoeSpectator') -or $joe.game_started -or $joe.original_profile_written -or !$joe.arguments.Observer -or !$joe.arguments.VisualNetwork -or
   !$joe.arguments.TestProfileFrom -or $joe.arguments.QuestObservationKey -ne 2 -or $joe.arguments.QuestObservationSamples -ne 1200 -or
   $joe.arguments.QuestObservationName -cne '0251010003' -or $joe.arguments.SaveLoadObservation -or $joe.arguments.RestoreChainObservation){throw 'Unexpected local observation plan'}
foreach($role in @('host','guest')){
    $peer=& $entry -Role $role -Address 127.0.0.1 -GameDirectory $GameDirectory -PrepareOnly -EnableHostJoeSpectator
    if(!$peer.arguments.EnableHostJoeSpectator -or $peer.arguments.QuestObservationKey -ne 2 -or
       $peer.arguments.QuestObservationName -cne '0251010003' -or $peer.game_started -or $peer.original_profile_written){throw 'Explicit spectator opt-in missing or unsafe'}
}
foreach($bad in @('','unknown',"fixed`nadaptive")) {
    $refused=$false
    try {& $entry -Role host -Address 127.0.0.1 -AvatarInterpolation $bad -PrepareOnly | Out-Null}
    catch [System.Management.Automation.ParameterBindingException] {$refused=$true}
    if(!$refused){throw 'Invalid presentation mode accepted'}
}
$refused=$false
try {& (Join-Path $PreviewRoot 'scripts/start-probe.ps1') -GameDirectory $GameDirectory -AvatarInterpolation adaptive}
catch {if($_.Exception.Message -like 'Adaptive avatar presentation requires*'){$refused=$true}else{throw}}
if(!$refused){throw 'Adaptive accepted outside visual diagnostic mode'}
if(Get-Process mafia2 -ErrorAction SilentlyContinue){throw 'Preparation unexpectedly launched Mafia'}
Write-Output 'PASS fixed default, explicit/case-normalized adaptive plan, invalid modes and non-visual refusal; no game launched'
