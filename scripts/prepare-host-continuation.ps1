param([Parameter(Mandatory=$true)][ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]{3}$')][string]$FromRun)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'launcher-files.ps1')
. (Join-Path $PSScriptRoot 'host-checkpoint.ps1')
$control=Get-CoopApprovedControlSet $root
$null=Confirm-CoopClosedHost $root $FromRun
# Prepare data only. This command neither starts a game nor connects with or
# supplies data to a guest. Its output is NOT a fixed-scene control admission.
$id=Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$base=Join-Path $root 'work/probe-sessions'
$run=Join-Path $base $id
New-Item -ItemType Directory -Path $run -ErrorAction Stop|Out-Null
$verified=Copy-CoopClosedHostCheckpoint $root $FromRun $id $control
if($verified.files.Count -ne 7){throw 'Preparation did not produce the required closed-host set'}
Write-CoopRunJson (Join-Path $run 'host-continuation-ready.json') ([ordered]@{schema=1;
    isolated_files_verified=7;network_admitted=$false;game_started=$false;game_load_verified=$false})
Write-Output "Prepared isolated host checkpoint: $id. No game was started, no data went to a guest."
