$ErrorActionPreference='Stop'
$entry=Join-Path (Split-Path $PSScriptRoot -Parent) 'scripts/start-probe.ps1'
$base=@{GameDirectory='?:/not-a-game'}
$cases=@(
    @{args=@{EnableHostJoeSpectator=$true};message='Host Joe spectator requires an isolated visual-network session'},
    @{args=@{EnableHostJoeSpectator=$true;Observer=$true;VisualNetwork=$true;TestProfileFrom='20000101-000000-000';QuestObservationKey=2};message='Host Joe spectator requires an isolated visual-network session'},
    @{args=@{EnableHostJoeSpectator=$true;Observer=$true;VisualNetwork=$true;NetworkRole='guest';TestProfileFrom='20000101-000000-000';QuestObservationKey=3};message='Host Joe spectator requires an isolated visual-network session'},
    @{args=@{RestoreChainObservation=$true};message='Restore observation requires isolated observer'},
    @{args=@{RestoreChainObservation=$true;RestoreRequestObservation=$true};message='Select one restore observation point'},
    @{args=@{RestoreChainObservation=$true;RestoreObservation=$true};message='Select one restore observation point'},
    @{args=@{RestoreChainObservation=$true;Observer=$true;TestProfileFrom='20000101-000000-000';NetworkRole='host'};message='Restore observation requires isolated observer'},
    @{args=@{RestoreChainObservation=$true;Observer=$true;TestProfileFrom='20000101-000000-000';NetworkRole='guest'};message='Restore observation requires isolated observer'},
    @{args=@{RestoreRequestObservation=$true};message='Restore observation requires isolated observer'},
    @{args=@{RestoreRequestObservation=$true;RestoreObservation=$true};message='Select one restore observation point'},
    @{args=@{RestoreRequestObservation=$true;Observer=$true;TestProfileFrom='20000101-000000-000';NetworkRole='guest'};message='Restore observation requires isolated observer'},
    @{args=@{RestoreObservation=$true};message='Restore observation requires isolated observer'},
    @{args=@{RestoreObservation=$true;Observer=$true};message='Restore observation requires isolated observer'},
    @{args=@{RestoreObservation=$true;TestProfileFrom='20000101-000000-000'};message='Restore observation requires isolated observer'},
    @{args=@{RestoreObservation=$true;Observer=$true;TestProfileFrom='20000101-000000-000';NetworkRole='host'};message='Restore observation requires isolated observer'},
    @{args=@{RestoreObservation=$true;Observer=$true;TestProfileFrom='20000101-000000-000';ContinueMainStory=$true};message='Restore observation requires isolated observer'},
    @{args=@{SaveLoadObservation=$true};message='Save-load observation requires an isolated observer profile'},
    @{args=@{SaveLoadObservation=$true;Observer=$true};message='Save-load observation requires an isolated observer profile'},
    @{args=@{SaveLoadObservation=$true;TestProfileFrom='20000101-000000-000'};message='Save-load observation requires an isolated observer profile'},
    @{args=@{QuestObservationDeferred=$true};message='Deferred observation requires QuestObservationKey'},
    @{args=@{QuestObservationSamples=1200};message='A custom observation budget requires QuestObservationKey'},
    @{args=@{QuestObservationName='0251010003'};message='A named observation requires QuestObservationKey'},
    @{args=@{QuestObservationKey=2};message='Quest observation requires an isolated observer profile'},
    @{args=@{QuestObservationKey=2;Observer=$true};message='Quest observation requires an isolated observer profile'},
    @{args=@{QuestObservationKey=2;TestProfileFrom='20000101-000000-000'};message='Quest observation requires an isolated observer profile'}
)
foreach($case in $cases) {
    $options=@{};foreach($key in $base.Keys){$options[$key]=$base[$key]}
    foreach($key in $case.args.Keys){$options[$key]=$case.args[$key]}
    $errorSeen=$null
    try {& $entry @options | Out-Null} catch {$errorSeen=$_}
    if(!$errorSeen -or $errorSeen.Exception.Message -notlike ('*'+$case.message+'*')) {
        throw 'Required diagnostic guard did not refuse before game/file access'
    }
}
foreach($name in @('',"name`n[network]",'name=value','name value',('a'*129),[string][char]0x0410)) {
    $errorSeen=$null
    try {& $entry @base -QuestObservationName $name | Out-Null} catch {$errorSeen=$_}
    if(!$errorSeen -or $errorSeen -isnot [Management.Automation.ErrorRecord] -or
       $errorSeen.Exception -isnot [Management.Automation.ParameterBindingException]) {
        throw 'Unsafe name was not refused by parameter validation'
    }
}
foreach($limit in @(0,1201,4294967295,-1,'invalid')) {
    $errorSeen=$null
    try {& $entry @base -QuestObservationSamples $limit | Out-Null} catch {$errorSeen=$_}
    if(!$errorSeen -or $errorSeen.Exception -isnot [Management.Automation.ParameterBindingException]) {
        throw 'Out-of-range observation budget was not refused by parameter validation'
    }
}
Write-Output 'PASS quest launch options: key/profile prerequisites and bounded identifier validation before game access'
