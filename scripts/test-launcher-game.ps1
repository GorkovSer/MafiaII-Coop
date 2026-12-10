$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'launcher-game.ps1')
$fixture=Join-Path $root ('work/game-discovery-tests/'+[Guid]::NewGuid().ToString('N'))
$game=Join-Path $fixture 'Games/Mafia II Classic'
$pc=Join-Path $game pc
New-Item -ItemType Directory -Path $pc -Force | Out-Null
$exe=Join-Path $pc mafia2.exe
[IO.File]::WriteAllText($exe,'fixture; never executed')
foreach($inputPath in @($game,$pc,($pc+'\'),$exe,('"'+$exe+'"'),('  '+$game+'  '))) {
    if((Resolve-CoopGameDirectory $inputPath) -ne $game){throw "Root normalization failed: $inputPath"}
}
foreach($inputPath in @('',(Join-Path $fixture missing),(Join-Path $pc 'other.exe'))) {
    if($null -ne (Resolve-CoopGameDirectory $inputPath)){throw 'Non-game path accepted'}
}
$alternate=Join-Path $fixture 'Games/Mafia II Steam layout'
$alternatePc=Join-Path $alternate pc
New-Item -ItemType Directory -Path $alternatePc -Force | Out-Null
$alternateExe=Join-Path $alternatePc 'mafia2_ori.exe'
[IO.File]::WriteAllText($alternateExe,'fixture; never executed')
foreach($inputPath in @($alternate,$alternatePc,$alternateExe,('"'+$alternateExe+'"'))) {
    if((Resolve-CoopGameDirectory $inputPath) -ne $alternate){throw "Steam filename normalization failed: $inputPath"}
}
if(Get-CoopGameImage $game){throw 'Unpinned synthetic EXE was accepted as a game build'}
$gogPin=@($script:CoopGameImages | Where-Object id -eq 'classic-gog')[0]
$steamPin=@($script:CoopGameImages | Where-Object id -eq 'classic-steam')[0]
$gog=(Get-CoopGameBuildByHash $gogPin.sha256)
$steam=(Get-CoopGameBuildByHash $steamPin.sha256)
if($gog.id -ne 'classic-gog' -or $gog.distribution -ne 'GOG' -or
   $steam.id -ne 'classic-steam' -or $steam.distribution -ne 'Steam' -or
   (Get-CoopGameBuildByHash ('0'*64))){throw 'Game-image registry lookup failed'}
$fake=Join-Path $fixture unrelated
New-Item -ItemType Directory -Path $fake | Out-Null
[IO.File]::WriteAllText((Join-Path $fake mafia2.exe),'not in pc')
if($null -ne (Resolve-CoopGameDirectory (Join-Path $fake mafia2.exe))){throw 'Wrong executable layout accepted'}
$found=@(Find-CoopGameDirectories -Candidates @($game,$pc,$exe,(Join-Path $fixture missing)))
if($found.Count -ne 1 -or $found[0] -ne $game){throw 'Discovery did not deduplicate or ignored missing candidate'}
$steam=Join-Path $fixture Steam
New-Item -ItemType Directory -Path (Join-Path $steam steamapps) -Force | Out-Null
$library=Join-Path $fixture 'Other library'
$encoded=$library.Replace('\','\\')
[IO.File]::WriteAllText((Join-Path $steam 'steamapps/libraryfolders.vdf'),('"libraryfolders" { "1" { "path" "'+$encoded+'" } }'))
$libraries=@(Get-CoopSteamLibraryRoots $steam)
if($libraries.Count -ne 2 -or $libraries[1] -ne $library){throw 'Steam library path not decoded'}
Write-Output 'PASS root/pc/exe/quoted/trailing paths, Steam _ori filename, unknown-hash refusal, registry lookup, candidate deduplication and Steam library paths'
Write-Output "Fixtures=$fixture"
