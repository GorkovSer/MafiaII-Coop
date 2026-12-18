# Synthetic save-shaped bytes only; parses and invokes the two exact launcher
# blocks with disposable roots. Does not inspect running games or real profiles.
$ErrorActionPreference='Stop'
$sourceRoot=Split-Path $PSScriptRoot -Parent
. (Join-Path $PSScriptRoot 'launcher-files.ps1')
function Assert([bool]$value,[string]$why){if(!$value){throw $why}}
function ExpectRefusal([scriptblock]$Action,[string]$why) {
    $failed=$false;try{& $Action | Out-Null}catch {$failed=$true}
    Assert $failed $why
}
function ParsedFile([string]$Path) {
    $tokens=$errors=$null
    $ast=[Management.Automation.Language.Parser]::ParseFile($Path,[ref]$tokens,[ref]$errors)
    if($errors.Count){throw 'Production script failed to parse'};return $ast
}
$runAst=ParsedFile (Join-Path $PSScriptRoot 'start-probe.ps1')
$copyBlock=@($runAst.FindAll({param($n) $n -is [Management.Automation.Language.IfStatementAst] -and
    $n.Extent.Text.StartsWith('if($RequireApprovedCheckpointInputs)') -and
    $n.Extent.Text.Contains('Copy-CoopApprovedControl $root')},$true))
$receiptBlock=@($runAst.FindAll({param($n) $n -is [Management.Automation.Language.IfStatementAst] -and
    $n.Extent.Text.StartsWith('if($RequireApprovedCheckpointInputs)') -and
    $n.Extent.Text.Contains("'checkpoint-input.json'")},$true))
Assert ($copyBlock.Count -eq 1 -and $receiptBlock.Count -eq 1) 'Cannot locate both production checkpoints'
$copy=[scriptblock]::Create($copyBlock[0].Extent.Text);$receipt=[scriptblock]::Create($receiptBlock[0].Extent.Text)
$launchAst=ParsedFile (Join-Path $PSScriptRoot 'start-visual-session.ps1')
$mark=@($launchAst.FindAll({param($n) $n -is [Management.Automation.Language.AssignmentStatementAst] -and
    $n.Extent.Text -ceq '$launch.RequireApprovedCheckpointInputs=$true'},$true))
Assert ($mark.Count -eq 1) 'The regular launcher would bypass checkpoint verification'
$root=Join-Path ([IO.Path]::GetTempPath()) ('coop-synthetic-control-'+[guid]::NewGuid().ToString('N'))
$slot='100000000000000001';$RequireApprovedCheckpointInputs=$true;$TestProfileFrom='20000101-000000-001'
try {
    $data=Join-Path $root 'testdata';[IO.Directory]::CreateDirectory($data)|Out-Null
    $runs=Join-Path $root 'work/probe-sessions';$seed=Join-Path $runs $TestProfileFrom
    $profileSource=Join-Path $seed 'profile-localappdata/2K Games/Mafia II'
    $members=@{'Data/vfs.bin'='fixture-vfs';'Saves/last.dat'=$slot;'Saves/videoconfig.cfg'='0 0 1280 720 0 1 1 1'}
    $members["Saves/$slot/profile.dat"]='fixture-profile';$members["Saves/$slot/sav1.dat"]='checkpoint one'
    $members["Saves/$slot/sav100.dat"]='fixture-100';$members["Saves/$slot/sav200.dat"]='fixture-200'
    Add-Type -AssemblyName System.IO.Compression
    $archive=Join-Path $data 'story-save.zip';$f=[IO.File]::Open($archive,[IO.FileMode]::CreateNew)
    try {
        $z=[IO.Compression.ZipArchive]::new($f,[IO.Compression.ZipArchiveMode]::Create,$true)
        try {foreach($k in $members.Keys) {
            [byte[]]$bytes=[Text.Encoding]::ASCII.GetBytes($members[$k])
            $e=$z.CreateEntry("Mafia II/$k");$o=$e.Open()
            try{$o.Write($bytes,0,$bytes.Length)}finally{$o.Dispose()}
            $dest=Join-Path $profileSource $k;[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))|Out-Null
            [IO.File]::WriteAllBytes($dest,$bytes)
        }}finally{$z.Dispose()}
    }finally{$f.Dispose()}
    $sha=(Get-FileHash -LiteralPath $archive).Hash.ToLowerInvariant()
    @{schema=1;file='story-save.zip';file_count=7;sha256=$sha}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $data 'story-save.json')
    @{schema=1;archive_sha256=$sha;original_profile_written=$false}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $seed 'save-install.json')
    $stamp='20000101-000000-002';$local=Join-Path $runs $stamp;[IO.Directory]::CreateDirectory($local)|Out-Null
    $profileParent=Join-Path $local 'profile-localappdata/2K Games'
    . $copy
    $final=Join-Path $profileParent 'Mafia II'
    Assert (Test-Path -LiteralPath (Join-Path $final "Saves/$slot/sav1.dat")) 'Validated data was not staged'
    ExpectRefusal {. $copy} 'A ready destination must never be overwritten'
    # The game-facing video configuration is allowed to change, no checkpoint byte is.
    [IO.File]::WriteAllText((Join-Path $final 'Saves/videoconfig.cfg'),'0 0 900 600 0 0 0 0')
    . $receipt
    $record=Read-CoopRunJson (Join-Path $local 'checkpoint-input.json')
    Assert ($record.approved_checkpoint_inputs_verified -eq $true -and $record.verified_nonvideo_files -eq 6 -and
      $record.engine_load_verified -eq $false -and $record.shared_attempt_verified -eq $false) 'Invalid evidence scope'
    Assert ($record.PSObject.Properties.Name.Count -eq 5) 'Receipt unexpectedly reveals user/profile data'
    ExpectRefusal {. $receipt} 'A pre-existing success receipt was overwritten'
    [IO.File]::Delete((Join-Path $local 'checkpoint-input.json'))
    [IO.File]::WriteAllText((Join-Path $final "Saves/$slot/sav1.dat"),'checkpoint two')
    ExpectRefusal {. $receipt} 'A last-minute mixed checkpoint was accepted'
    Assert (!(Test-Path -LiteralPath (Join-Path $local 'checkpoint-input.json'))) 'A failed recheck recorded success'
    $stamp='20000101-000000-003';$local=Join-Path $runs $stamp;[IO.Directory]::CreateDirectory($local)|Out-Null
    $profileParent=Join-Path $local 'profile-localappdata/2K Games'
    $inputSave=Join-Path $profileSource "Saves/$slot/sav1.dat"
    [IO.File]::WriteAllText($inputSave,'checkpoint two')
    ExpectRefusal {. $copy} 'Same-length different checkpoint passed a valid installer marker'
    Assert (!(Test-Path -LiteralPath (Join-Path $profileParent 'Mafia II')) -and
        @(Get-ChildItem -LiteralPath $profileParent -Force -ErrorAction SilentlyContinue).Count -eq 0) 'Failed copy exposed a partial profile'
    [IO.File]::WriteAllText($inputSave,'checkpoint one')
    $selection=Join-Path $profileSource 'Saves/last.dat'
    [IO.File]::WriteAllText($selection,'200000000000000002')
    ExpectRefusal {. $copy} 'A changed selection passed';[IO.File]::WriteAllText($selection,$slot)
    $extra=Join-Path $profileSource "Saves/$slot/sav2.dat";[IO.File]::WriteAllText($extra,'extra')
    ExpectRefusal {. $copy} 'An extra save passed';[IO.File]::Delete($extra)
    # An independently generated symlink, when supported, points only inside temp.
    $moved=$inputSave+'.test';[IO.File]::Move($inputSave,$moved);$other=Join-Path $root 'ordinary'
    [IO.File]::Move($moved,$other);$linked=$false
    try {New-Item -ItemType SymbolicLink -Path $inputSave -Target $other -ErrorAction Stop|Out-Null;$linked=$true}catch{}
    if($linked){ExpectRefusal {. $copy} 'Linked bytes outside owned profile were followed';[IO.File]::Delete($inputSave)}
    [IO.File]::Move($other,$inputSave)
    ExpectRefusal {Copy-CoopApprovedControl $root '../invalid' $stamp $controlSet} 'Arbitrary path accepted'
    . $copy;. $receipt
    Write-Output "PASS actual approved-copy/prelaunch blocks: positive, final input recheck, changed seed/selection/extra refused, atomic cleanup, no overwrite; linked-refusal-tested=$linked. No game or personal profiles."
} finally {if(Test-Path -LiteralPath $root){Remove-Item -LiteralPath $root -Recurse -Force}}
