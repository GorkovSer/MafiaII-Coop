# Developer fixture. Uses fake native payloads (never executed), no game, no network.
param([string]$SourceRoot=(Split-Path $PSScriptRoot -Parent))
$ErrorActionPreference='Stop'
$repo=(Resolve-Path -LiteralPath $SourceRoot).Path
$fixture=Join-Path ([IO.Path]::GetTempPath()) ('coop-preview-qa-'+[Guid]::NewGuid().ToString('N'))
function Assert-True($Value,[string]$Reason) {if(!$Value) {throw $Reason}}
function Invoke-WithStagingNoise([string]$Root,[switch]$Tamper) {
    # Deterministically simulate an unrelated file left by another local tool.
    function Copy-Item([string]$LiteralPath,[string]$Destination) {
        Microsoft.PowerShell.Management\Copy-Item -LiteralPath $LiteralPath -Destination $Destination
        if($Tamper -and [IO.Path]::GetFileName($Destination) -ceq 'coop-launcher.ps1') {
            $bytes=[IO.File]::ReadAllBytes($Destination);$bytes[0]=$bytes[0] -bxor 1
            [IO.File]::WriteAllBytes($Destination,$bytes)
        }
        if([IO.Path]::GetFileName($Destination) -ceq 'MafiaII-Coop.exe') {
            [IO.File]::WriteAllText((Join-Path (Split-Path $Destination -Parent) 'unexpected-qa-note.txt'),'synthetic noise')
        }
    }
    & (Join-Path $Root 'scripts/package-visual-mvp.ps1') -BuildDirectory build/qa-runtime -FrontendDirectory build/qa-frontend
}
try {
    & git clone --quiet --no-hardlinks -- $repo $fixture
    Assert-True ($LASTEXITCODE -eq 0) 'Cannot create private fixture checkout'
    # Exercise working changes as well as committed source; the fixture's
    # private commit is necessary because the real packager requires clean Git.
    foreach($file in @('scripts/package-visual-mvp.ps1','scripts/package-archive.ps1')) {
        if(Test-Path -LiteralPath (Join-Path $repo $file)) {
            Copy-Item -LiteralPath (Join-Path $repo $file) -Destination (Join-Path $fixture $file)
            & git -C $fixture add -- $file
            Assert-True ($LASTEXITCODE -eq 0) 'Cannot stage fixture script'
        }
    }
    # No real test profile is needed to exercise archive selection or manifest hashes.
    [IO.File]::WriteAllText((Join-Path $fixture 'testdata/story-save.zip'),'synthetic seed placeholder; not a profile')
    & git -C $fixture add -- testdata/story-save.zip
    Assert-True ($LASTEXITCODE -eq 0) 'Cannot stage synthetic seed'
    & git -C $fixture -c user.name=Fixture -c user.email=fixture@example.invalid commit --allow-empty --quiet -m 'Private QA fixture'
    Assert-True ($LASTEXITCODE -eq 0) 'Cannot seal fixture source'
    $commit=(& git -C $fixture rev-parse HEAD).Trim()
    . (Join-Path $fixture 'scripts/build-provenance.ps1')
    foreach($kind in @('runtime','frontend')) {
        $out=Join-Path $fixture "build/qa-$kind"
        [void][IO.Directory]::CreateDirectory($out)
        $artifacts=if($kind -eq 'runtime') {@('probe_launcher.exe','coop_observer.dll')} else {@('MafiaII-Coop.exe')}
        foreach($name in $artifacts) {[IO.File]::WriteAllText((Join-Path $out $name),"synthetic $name")}
        $record=Start-CoopBuildProvenance $fixture $out $kind
        Complete-CoopBuildProvenance $fixture $out $record @($artifacts)
    }
    $private=& (Join-Path $fixture 'scripts/package-visual-mvp.ps1') -PrivateBuildOnly -BuildDirectory build/qa-runtime -FrontendDirectory build/qa-frontend -OutputDirectory dist/private-check
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive=[IO.Compression.ZipFile]::OpenRead($private.archive)
    try {
        $prefix='MafiaII-Coop-visual-preview/'
        $manifestName=$prefix+'visual-preview-manifest.json'
        $reader=[IO.StreamReader]::new($archive.GetEntry($manifestName).Open())
        try {$privateManifest=$reader.ReadToEnd()|ConvertFrom-Json}finally{$reader.Dispose()}
        Assert-True (($null -ne $privateManifest.PSObject.Properties['test_profile_included']) -and
            $privateManifest.test_profile_included -ceq $false -and $privateManifest.launcher_validation -ceq 'private-build-only') 'Unmarked private archive'
        Assert-True ($null -eq $archive.GetEntry($prefix+'testdata/story-save.zip') -and
            @($archive.Entries|Where-Object {$_.FullName -match '\.(zip|dat|dmp|log)$'}).Count -eq 0) 'Private archive included profile or run data'
        Assert-True ($null -ne $archive.GetEntry($prefix+'MafiaII-Coop.exe')) 'Private GUI missing'
    } finally {$archive.Dispose()}
    'PASS: private build-only ZIP contains the GUI but no bundled save, nested archive, raw log or dump'
    $package=Invoke-WithStagingNoise $fixture
    Assert-True (Test-Path -LiteralPath (Join-Path $package.stage 'unexpected-qa-note.txt')) 'Missing negative control'
    Assert-True ($package.source_commit -ceq $commit) 'Package source mismatch'
    Assert-True ($package.sha256 -ceq (Get-FileHash -LiteralPath $package.archive).Hash.ToLowerInvariant()) 'ZIP SHA mismatch'
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $prefix='MafiaII-Coop-visual-preview/'
    $zip=[IO.Compression.ZipFile]::OpenRead($package.archive)
    try {
        $all=@($zip.Entries|Where-Object {$_.Name})
        $manifest=$zip.GetEntry($prefix+'visual-preview-manifest.json')
        $r=[IO.StreamReader]::new($manifest.Open())
        try {$m=$r.ReadToEnd()|ConvertFrom-Json} finally {$r.Dispose()}
        Assert-True ($m.source_commit -ceq $commit) 'Archived manifest source mismatch'
        Assert-True ($all.Count -eq @($m.files).Count+1) 'Archive entries differ from explicit manifest'
        foreach($f in $m.files) {
            $entry=$zip.GetEntry($prefix+$f.path)
            Assert-True ($entry -and $entry.Length -eq $f.bytes) 'Missing member or size mismatch'
            $member=$entry.Open()
            try {$hash=(Get-FileHash -InputStream $member).Hash.ToLowerInvariant()} finally {$member.Dispose()}
            Assert-True ($hash -ceq $f.sha256) 'Archived member SHA mismatch'
        }
        Assert-True (!$zip.GetEntry($prefix+'unexpected-qa-note.txt')) 'Unlisted source entered ZIP'
    } finally {$zip.Dispose()}
    'PASS: full packaging entry point, explicit payload only, all bytes, commit and archive SHA verified'

    $refused=$false
    try {Invoke-WithStagingNoise $fixture -Tamper | Out-Null}
    catch {if($_.Exception.Message -ne 'Staged payload differs from intended source; package not created') {throw};$refused=$true}
    Assert-True ($refused -and @([IO.Directory]::GetFiles((Join-Path $fixture 'dist'),'*.zip')).Count -eq 1) 'Published tampered launcher script'
    'PASS: same-size alteration to a staged launcher script refused by the full packaging entry point'

    . (Join-Path $fixture 'scripts/package-archive.ps1')
    $manifestRecord=[pscustomobject]@{path='visual-preview-manifest.json';bytes=(Get-Item -LiteralPath (Join-Path $package.stage 'visual-preview-manifest.json')).Length;
        sha256=(Get-FileHash -LiteralPath (Join-Path $package.stage 'visual-preview-manifest.json')).Hash.ToLowerInvariant()}
    $dest=Join-Path $fixture 'bad-qa.zip'
    foreach($mode in @('content','length','missing','case-collision')) {
        $bad=$manifestRecord.PSObject.Copy()
        if($mode -eq 'content') {$bad.sha256='0'*64}
        if($mode -eq 'length') {$bad.bytes++}
        $records=@($bad)
        if($mode -eq 'missing') {$bad=$bad.PSObject.Copy();$bad.path='not-in-staging';$records+=@($bad)}
        if($mode -eq 'case-collision') {$bad=$bad.PSObject.Copy();$bad.path=$bad.path.ToUpperInvariant();$records+=@($bad)}
        $refused=$false
        try {New-CoopPreviewArchive $package.stage $dest $records | Out-Null} catch {$refused=$true}
        Assert-True ($refused -and !(Test-Path -LiteralPath $dest)) "Published incomplete or inconsistent ZIP: $mode"
        Assert-True (@([IO.Directory]::GetFiles($fixture,'.preview-*.partial')).Count -eq 0) 'Unreleased temp ZIP'
    }
    [IO.File]::WriteAllText($dest,'existing output')
    $refused=$false
    try {New-CoopPreviewArchive $package.stage $dest @($manifestRecord) | Out-Null} catch {$refused=$true}
    Assert-True ($refused -and [IO.File]::ReadAllText($dest) -ceq 'existing output') 'Overwrote existing destination'
    'PASS: changed content/size, missing, case collision and existing output all refuse without a final or partial ZIP'
} finally {
    if([IO.Directory]::Exists($fixture)) {Remove-Item -LiteralPath $fixture -Recurse -Force}
}
