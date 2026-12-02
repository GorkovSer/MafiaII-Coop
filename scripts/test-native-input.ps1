param([string]$BuildDirectory='build/probe')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe=Join-Path (Join-Path $root $BuildDirectory) 'coop_input.exe'
if(!(Test-Path -LiteralPath $exe -PathType Leaf)){throw 'Build the guarded input helper first'}
# This PowerShell executable is deliberately not the pinned Mafia image. Every
# accepted action must refuse it before any SendInput or foreground check.
$keys=@('up','down','left','right','enter','escape','w','a','s','d','e','m','space',
        'look_left','look_right','look_up','look_down')
$private=Join-Path $root ('work/input-refusal-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $private | Out-Null
function Invoke-Refusal([string[]]$Arguments) {
    # PS5.1 turns redirected native stderr into error records. Expected negative
    # native exits must reach the explicit code assertion instead of terminating.
    $previous=$ErrorActionPreference
    try {
        $ErrorActionPreference='Continue'
        & $exe @Arguments *> (Join-Path $private 'refusal.txt')
        $code=$LASTEXITCODE
    } finally {$ErrorActionPreference=$previous}
    return $code
}
foreach($key in $keys) {
    if((Invoke-Refusal @('key',"$PID",'1',$key)) -ne 3){throw "Unknown executable accepted or binding invalid: $key"}
}
foreach($key in @('look_left','look_right','look_up','look_down')) {
    if((Invoke-Refusal @('key',"$PID",'1',$key,'100')) -ne 2){throw 'A camera action must not accept a hold duration'}
}
foreach($hold in @('49','2001','invalid')) {
    if((Invoke-Refusal @('key',"$PID",'1','w',$hold)) -ne 2){throw 'Invalid key hold accepted'}
}
if((Invoke-Refusal @('key',"$PID",'1','unknown')) -ne 2){throw 'Unknown action accepted'}
$global:LASTEXITCODE=0
Write-Output 'PASS 17 guarded actions refuse a foreign image; camera holds, invalid key holds and unknown actions refuse before input'
