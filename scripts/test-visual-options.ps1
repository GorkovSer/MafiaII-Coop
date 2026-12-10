param([Parameter(Mandatory=$true)][string]$PreviewRoot,
      [string]$GameDirectory='C:\Games\Mafia II Classic')
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'launcher-game.ps1')
# Preparation only: verifies the real isolated launch plan without starting Mafia.
if(@(Get-CoopGameProcesses).Count){throw 'Run preparation checks with no game open'}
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
if(@(Get-CoopGameProcesses).Count){throw 'Preparation unexpectedly launched Mafia'}
Write-Output 'PASS fixed default, explicit/case-normalized adaptive plan, invalid modes and non-visual refusal; no game launched'
