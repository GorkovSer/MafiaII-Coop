$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'launch-result.ps1')
$right='probe_child_identity pid=42 creation=134425440000000001'
$ready='probe_loaded pid=42 log_written=1'
function Result([string[]]$Rows){
    Get-CoopLaunchResult -LauncherOutput ($Rows -join [Environment]::NewLine) -LauncherExit 0 `
        -WaitedForExit $true -OriginalProfileChanges 0
}
$r=Result @($right,$ready,'child_exit=0') | ConvertTo-Json -Depth 4 | ConvertFrom-Json
if($r.schema -ne 1 -or $r.child_exit_code -ne 0 -or $r.child_identity.pid -ne 42 -or
    $r.child_identity.creation -isnot [string] -or $r.child_identity.creation -cne '134425440000000001'){
    throw 'Owned launch identity did not round-trip'
}
$cases=@(
    @{name='legacy'; rows=@($ready)},
    @{name='no readiness'; rows=@($right)},
    @{name='wrong PID'; rows=@('probe_child_identity pid=43 creation=134425440000000001',$ready)},
    @{name='wrong order'; rows=@($ready,$right)},
    @{name='duplicate identity'; rows=@($right,$right,$ready)},
    @{name='malformed additional identity'; rows=@($right,'probe_child_identity broken',$ready)},
    @{name='duplicate ready'; rows=@($right,$ready,$ready)},
    @{name='malformed additional ready'; rows=@($right,$ready,'probe_loaded broken')},
    @{name='zero creation'; rows=@('probe_child_identity pid=42 creation=0',$ready)},
    @{name='creation overflow'; rows=@('probe_child_identity pid=42 creation=18446744073709551616',$ready)},
    @{name='PID overflow'; rows=@('probe_child_identity pid=4294967296 creation=134425440000000001','probe_loaded pid=4294967296 log_written=1')}
)
foreach($case in $cases){
    $r=Result ($case.rows+@('child_exit=0'))
    if($null -ne $r.child_identity -or $r.child_exit_code -ne 0){throw ('Bad result for '+$case.name)}
}
Write-Output 'PASS owned-launch identity: exact pair, legacy compatibility and fail-closed refusal'
