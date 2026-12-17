param([string]$Installer=(Join-Path (Split-Path $PSScriptRoot -Parent) 'scripts/install-test-save.ps1'))
$ErrorActionPreference='Stop'
$fixture=Join-Path ([IO.Path]::GetTempPath()) ('coop-save-install-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $fixture | Out-Null
$script:passes=0
function Assert($Condition,[string]$Message){if(!$Condition){throw $Message};$script:passes++}
function Get-Process {param([string]$Name) return $null}
function Get-Date {param([string]$Format) return '20000101-010203-004'}
try {
    $root=Join-Path $fixture 'repo'
    New-Item -ItemType Directory -Path (Join-Path $root 'scripts'),(Join-Path $root 'testdata') | Out-Null
    Copy-Item -LiteralPath $Installer -Destination (Join-Path $root 'scripts/install-test-save.ps1')
    $seed=Join-Path $fixture 'seed'
    $id='123456789012345678'
    $saves=Join-Path $seed "Mafia II/Saves/$id"
    New-Item -ItemType Directory -Path $saves | Out-Null
    [IO.File]::WriteAllText((Join-Path $seed 'Mafia II/Saves/last.dat'),$id)
    [IO.File]::WriteAllText((Join-Path $saves 'sav1.dat'),'fixture save')
    [IO.File]::WriteAllText((Join-Path $saves 'profile.dat'),'fixture profile')
    $bundle=Join-Path $root 'testdata/story-save.zip'
    Compress-Archive -Path (Join-Path $seed 'Mafia II') -DestinationPath $bundle
    $hash=(Get-FileHash -LiteralPath $bundle -Algorithm SHA256).Hash.ToLowerInvariant()
    @{schema=1;sha256=$hash;file_count=3}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $root 'testdata/story-save.json')
    $run=Join-Path $root 'scripts/install-test-save.ps1'
    $personal=Join-Path $fixture 'personal-profile'
    New-Item -ItemType Directory -Path $personal|Out-Null
    [IO.File]::WriteAllText((Join-Path $personal 'keep.dat'),'personal sentinel')
    $before=(Get-FileHash -LiteralPath (Join-Path $personal 'keep.dat')).Hash

    $out=Join-Path $fixture 'success'
    $result=@(& $run -OutputRoot $out)
    $final=Join-Path $out '20000101-010203-004'
    Assert (Test-Path -LiteralPath (Join-Path $final "profile-localappdata/2K Games/Mafia II/Saves/$id/sav1.dat")) 'Completed profile missing'
    Assert (Test-Path -LiteralPath (Join-Path $final 'save-install.json')) 'Completion metadata missing'
    Assert (@(Get-ChildItem -LiteralPath $out -Force).Count -eq 1) 'Unexpected staging remains on success'
    Assert ([bool]($result -match 'TestProfileFrom=20000101-010203-004')) 'No success ID returned'
    $caught=$false;try{& $run -OutputRoot $out|Out-Null}catch{$caught=$true}
    Assert $caught 'Existing destination was overwritten'
    Assert ((Get-Content -LiteralPath (Join-Path $final "profile-localappdata/2K Games/Mafia II/Saves/$id/sav1.dat") -Raw) -eq 'fixture save') 'Existing seed changed'

    # A failed extractor can leave bytes, but never a selectable final seed.
    function Expand-Archive {param([string]$LiteralPath,[string]$DestinationPath)
        New-Item -ItemType Directory -Path $DestinationPath -Force|Out-Null
        [IO.File]::WriteAllText((Join-Path $DestinationPath 'partial.dat'),'partial')
        throw 'Simulated extraction failure'
    }
    $out=Join-Path $fixture 'extract-failure'
    $caught=$false;try{& $run -OutputRoot $out|Out-Null}catch{$caught=$true}
    Assert $caught 'Extraction failure hidden'
    Assert (!(Test-Path -LiteralPath (Join-Path $out '20000101-010203-004'))) 'Failed extraction published final seed'
    Assert (@(Get-ChildItem -LiteralPath $out -Force).Count -eq 0) 'Failed extraction staging remains'
    Remove-Item Function:\Expand-Archive

    # A complete extraction whose manifest does not match is also unpublished.
    @{schema=1;sha256=$hash;file_count=4}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $root 'testdata/story-save.json')
    $out=Join-Path $fixture 'validation-failure'
    $caught=$false;try{& $run -OutputRoot $out|Out-Null}catch{$caught=$true}
    Assert $caught 'Validation failure hidden'
    Assert (!(Test-Path -LiteralPath (Join-Path $out '20000101-010203-004'))) 'Invalid profile published'
    Assert (@(Get-ChildItem -LiteralPath $out -Force).Count -eq 0) 'Invalid profile staging remains'

    # Simulate another valid session winning the same ID during extraction.
    @{schema=1;sha256=$hash;file_count=3}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $root 'testdata/story-save.json')
    $script:collisionRoot=Join-Path $fixture 'late-collision'
    function Expand-Archive {param([string]$LiteralPath,[string]$DestinationPath)
        Microsoft.PowerShell.Archive\Expand-Archive -LiteralPath $LiteralPath -DestinationPath $DestinationPath
        $output=Split-Path (Split-Path (Split-Path $DestinationPath -Parent) -Parent) -Parent
        $winner=Join-Path $output '20000101-010203-004'
        New-Item -ItemType Directory -Path $winner|Out-Null
        [IO.File]::WriteAllText((Join-Path $winner 'winner.dat'),'other session')
    }
    $caught=$false;try{& $run -OutputRoot $script:collisionRoot|Out-Null}catch{$caught=$true}
    Assert $caught 'Late destination collision not refused'
    $winner=Join-Path $script:collisionRoot '20000101-010203-004'
    Assert ((Get-Content -LiteralPath (Join-Path $winner 'winner.dat') -Raw) -eq 'other session') 'Late collision changed another session'
    Assert (@(Get-ChildItem -LiteralPath $winner -Force).Count -eq 1) 'Moved staging inside existing destination'
    Assert (@(Get-ChildItem -LiteralPath $script:collisionRoot -Force).Count -eq 1) 'Late collision staging remains'
    Assert ((Get-FileHash -LiteralPath (Join-Path $personal 'keep.dat')).Hash -eq $before) 'Personal sentinel changed'
    Write-Output "save installer atomic publication: $script:passes PASS"
} finally {
    # This uniquely named fixture is owned by this invocation only.
    if(Test-Path -LiteralPath $fixture){Remove-Item -LiteralPath $fixture -Recurse -Force}
}
