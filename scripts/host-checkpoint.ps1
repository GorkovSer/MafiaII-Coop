# Private host-only checkpoint preservation. No networking, generic archive
# expansion, arbitrary path arguments or personal-profile lookup.
. (Join-Path $PSScriptRoot 'launch-result.ps1')
function Read-CoopHostLauncherText([string]$Path) {
    Assert-CoopControlItem $Path $false
    $in=[IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        if(!$in.Length -or $in.Length -gt 65536){throw 'Invalid owned launcher output extent'}
        [byte[]]$v=Read-CoopControlBytes $in $in.Length 65536
    } finally {$in.Dispose()}
    if($v.Length -ge 2 -and $v[0] -eq 255 -and $v[1] -eq 254) {
        if(($v.Length-2)%2){throw 'Truncated UTF-16 owned launcher output'}
        return [Text.UnicodeEncoding]::new($false,$false,$true).GetString($v,2,$v.Length-2)
    }
    $off=0;if($v.Length -ge 3 -and $v[0] -eq 239 -and $v[1] -eq 187 -and $v[2] -eq 191){$off=3}
    return [Text.UTF8Encoding]::new($false,$true).GetString($v,$off,$v.Length-$off)
}
function Confirm-CoopClosedHost([string]$Root,[string]$Run) {
    $dir=Get-CoopControlRun $Root $Run
    $pr=Join-Path $dir 'checkpoint-input.json'
    $done=Join-Path $dir 'launch-result.json'
    $ini=Join-Path $dir 'coop-session.ini'
    $log=Join-Path $dir 'probe.log'
    foreach($p in @($pr,$done,$ini,$log)){Assert-CoopControlItem $p $false}
    $r=Read-CoopRunJson $pr
    if($r.schema -ne 1 -or $r.approved_checkpoint_inputs_verified -isnot [bool] -or !$r.approved_checkpoint_inputs_verified -or
       $r.verified_nonvideo_files -ne 6 -or $r.engine_load_verified -isnot [bool] -or $r.engine_load_verified -or
       $r.shared_attempt_verified -isnot [bool] -or $r.shared_attempt_verified){throw 'Missing known initial isolated input'}
    $r=Read-CoopRunJson $done
    foreach($name in @('launcher_exit','child_exit_code','original_profile_changed_files')){
        if(($r.$name -isnot [long] -and $r.$name -isnot [int]) -or $r.$name -ne 0){throw 'No clean owned host exit'}
    }
    if($r.schema -ne 1 -or $r.waited_for_exit -isnot [bool] -or !$r.waited_for_exit -or
       [string]$r.child_identity.pid -cnotmatch '\A[1-9][0-9]{0,9}\z' -or
       [string]$r.child_identity.creation -cnotmatch '\A[1-9][0-9]{0,19}\z'){throw 'Unbound child exit'}
    # Cross-check the writer's copied JSON result with the launcher's distinct
    # bounded native output. A stale result from a reused PID is not this run.
    $stdout=Read-CoopHostLauncherText (Join-Path $dir 'launcher-output.txt')
    if(!$stdout.EndsWith("`n",[StringComparison]::Ordinal)){throw 'Truncated owned process output'}
    $owned=Get-CoopLaunchIdentity $stdout
    $exitLines=[regex]::Matches($stdout,'(?m)^child_exit[^\r\n]*')
    $loaded=[regex]::Match($stdout,'(?m)^probe_loaded [^\r\n]+')
    if(!$owned -or [string]$owned.pid -cne [string]$r.child_identity.pid -or
       [string]$owned.creation -cne [string]$r.child_identity.creation -or
       $exitLines.Count -ne 1 -or $exitLines[0].Value -cne 'child_exit=0' -or
       !$loaded.Success -or $exitLines[0].Index -le $loaded.Index){throw 'Native owned process or exit differs from its summary'}
    $config=[IO.File]::Open($ini,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        if($config.Length -lt 1 -or $config.Length -gt 4096){throw 'Unrecognized role settings'}
        $reader=[IO.StreamReader]::new($config,[Text.Encoding]::ASCII)
        try {$lines=@($reader.ReadToEnd() -split '\r?\n' | Where-Object {$_})}finally {$reader.Dispose()}
    } finally {$config.Dispose()}
    if($lines[0] -cne '[network]' -or @($lines|Where-Object {$_ -match '^\['}).Count -ne 1 -or
       @($lines | Where-Object {$_ -match '^\s*role\s*='}).Count -ne 1 -or $lines -cnotcontains 'role=host' -or
       @($lines|Where-Object {$_ -match '^\s*visual_only\s*='}).Count -ne 1 -or $lines -cnotcontains 'visual_only=1'){
        throw 'This is not a closed isolated fixed-preview host'
    }
    # Do not read/save unrelated gameplay. These two lines are produced once
    # by the normal child. Refuse if not both found in its bounded startup prefix.
    $file=[IO.File]::Open($log,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        $limit=[int][Math]::Min([long]131072,$file.Length);$bytes=New-Object byte[] $limit
        $read=0;while($read -lt $limit){$n=$file.Read($bytes,$read,$limit-$read);if(!$n){break};$read+=$n}
        $part=[Text.Encoding]::UTF8.GetString($bytes,0,$read)
        $ids=[regex]::Matches($part,'(?m)^process_id=([^\r\n]+)\r?\n')
        $redirect=[regex]::Matches($part,'(?m)^profile_local_appdata_redirected=([^\r\n]+)\r?\n')
        $hostListen=[regex]::Matches($part,'(?m)^network=listening thread=[1-9][0-9]* sent=[0-9]+ received=[0-9]+ ms=[0-9]+ utc_ms=[0-9]+\r?\n')
        if($hostListen.Count -ne 1 -or $part -match '(?m)^network=(connecting|ready_guest) '){throw 'No matching host listening startup'}
        if($ids.Count -ne 1 -or $ids[0].Groups[1].Value -cne [string]$r.child_identity.pid -or
           $redirect.Count -ne 1 -or $redirect[0].Groups[1].Value -cne '1' -or $redirect[0].Index -lt $ids[0].Index) {
            throw 'No matching redirected child startup'
        }
    } finally {$file.Dispose()}
    return $dir
}

function Test-CoopHostEnvelope([byte[]]$Bytes) {
    # Same non-security GSAV corruption check as the existing offline auditor.
    # Even a matching envelope is NOT a verified checkpoint/mission/load.
    if($null -eq ('CoopIsolatedCheckpointGuard' -as [type])){
        Add-Type -TypeDefinition @'
public static class CoopIsolatedCheckpointGuard {
    static uint Word(byte[] b, int p) {return (uint)(b[p]|(b[p+1]<<8)|(b[p+2]<<16)|(b[p+3]<<24));}
    public static bool Envelope(byte[] b) {
        if(b==null || b.Length<52 || b.Length>16777216 || b[0]!=71 || b[1]!=83 || b[2]!=65 || b[3]!=86) return false;
        uint v=Word(b,4); if((v!=24 && v!=25) || Word(b,b.Length-4)!=4) return false;
        uint h=5381; unchecked {for(int i=0;i<b.Length-8;i++) h=h*33+(uint)(int)(sbyte)b[i];}
        return h==Word(b,b.Length-8);
    }
}
'@
    }
    return [CoopIsolatedCheckpointGuard]::Envelope($Bytes)
}

function Get-CoopPostExitInputs([string]$Folder,$Control) {
    Assert-CoopControlItem $Folder $true
    $slot=$Control.slot
    foreach($part in @('Data','Saves',("Saves/"+$slot))){Assert-CoopControlItem (Join-Path $Folder $part) $true}
    $files=@{};$changed=$false;$total=[long]0
    foreach($rel in $Control.files.Keys) {
        $p=Join-Path $Folder $rel;Assert-CoopControlItem $p $false
        $s=[IO.File]::Open($p,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        try {
            if($s.Length -lt 1 -or $s.Length -gt 16MB){throw 'Unsupported isolated file extent'}
            $total+=$s.Length;if($total -gt 40MB){throw 'Isolated checkpoint budget exceeded'}
            [byte[]]$b=Read-CoopControlBytes $s $s.Length 16777216
        } finally {$s.Dispose()}
        $hash=Get-CoopControlDigest $b
        if($rel -ceq 'Saves/last.dat' -and [Text.Encoding]::ASCII.GetString($b) -cne $slot){throw 'Another save slot is selected'}
        if($rel -ceq 'Saves/videoconfig.cfg' -and ($b.Length -gt 256 -or
           [Text.Encoding]::ASCII.GetString($b).Trim() -cnotmatch '\A(?:-?[0-9]{1,6}\s+){7}-?[0-9]{1,6}\z')){throw 'Unsupported local video settings'}
        if($rel -cmatch '/sav(?:1|100|200)\.dat$') {
            if(!(Test-CoopHostEnvelope $b)){throw 'Unsupported or incomplete isolated save envelope'}
            if($hash -cne $Control.files[$rel].digest){$changed=$true}
        }
        $files[$rel]=[pscustomobject]@{size=$b.Length;digest=$hash}
    }
    return [pscustomobject]@{slot=$slot;files=$files;save_changed=$changed}
}

function Save-CoopHostCheckpoint([string]$Root,[string]$Run,$Control) {
    $runDir=Confirm-CoopClosedHost $Root $Run
    $src=Get-CoopDeployedControlProfile $Root $Run
    $final=Join-Path $runDir 'closed-host-checkpoint'
    if(Test-Path -LiteralPath $final){throw 'Existing checkpoint is immutable'}
    $expected=Get-CoopPostExitInputs $src $Control
    # Refuse unfamiliar extra/absent files, even if the supported saves did not change.
    Test-CoopControlTree $src $expected -MaxEntryBytes 16777216
    if(!$expected.save_changed){return 'no_changed_save'}
    $temp=Join-Path $runDir ('.closed-host-'+[Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $temp -ErrorAction Stop|Out-Null
    try {
        $folder=Join-Path $temp 'profile';[IO.Directory]::CreateDirectory($folder)|Out-Null
        Test-CoopControlTree $src $expected $folder -MaxEntryBytes 16777216
        Test-CoopControlTree $folder $expected -MaxEntryBytes 16777216
        $entries=@(foreach($path in @($expected.files.Keys|Sort-Object)) {
            [pscustomobject]@{name=$path;bytes=$expected.files[$path].size;sha256=$expected.files[$path].digest}
        })
        Write-CoopRunJson (Join-Path $temp 'manifest.json') ([ordered]@{schema=1;source_run=$Run;
            origin='closed-isolated-control-host';archive_sent=$false;game_load_verified=$false;files=$entries})
        [IO.Directory]::Move($temp,$final)
        return 'preserved'
    } finally {if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Recurse -Force}}
}

function Copy-CoopClosedHostCheckpoint([string]$Root,[string]$FromRun,[string]$ToRun,$Control) {
    if($FromRun -ceq $ToRun){throw 'Refusing to overwrite the earlier host'}
    $src=Confirm-CoopClosedHost $Root $FromRun;$dst=Get-CoopControlRun $Root $ToRun
    $source=Join-Path $src 'closed-host-checkpoint';Assert-CoopControlItem $source $true
    $manifest=Join-Path $source 'manifest.json';Assert-CoopControlItem $manifest $false
    $m=Read-CoopRunJson $manifest
    if($m.schema -ne 1 -or $m.source_run -cne $FromRun -or $m.origin -cne 'closed-isolated-control-host' -or
       $m.archive_sent -isnot [bool] -or $m.archive_sent -or $m.game_load_verified -isnot [bool] -or $m.game_load_verified -or
       @($m.files).Count -ne $Control.files.Count){throw 'Unsupported isolated checkpoint manifest'}
    $expected=[pscustomobject]@{slot=$Control.slot;files=@{}}
    foreach($e in $m.files) {
        $path=[string]$e.name
        if(@($Control.files.Keys) -cnotcontains $path -or $expected.files.ContainsKey($path) -or
           ($e.bytes -isnot [long] -and $e.bytes -isnot [int]) -or $e.bytes -lt 1 -or $e.bytes -gt 16MB -or
           [string]$e.sha256 -cnotmatch '\A[a-f0-9]{64}\z'){throw 'Unexpected isolated checkpoint manifest item'}
        $expected.files[$path]=[pscustomobject]@{size=$e.bytes;digest=$e.sha256}
    }
    $copy=Join-Path $source 'profile'
    $actual=Get-CoopPostExitInputs $copy $Control
    if(!$actual.save_changed){throw 'The preserved host has no changed save'}
    # Both the closed original isolated run and the separate frozen copy must
    # agree with the manifest. Merely changing a loose manifest and its peer
    # data together cannot substitute another file on the next launch.
    $original=Get-CoopDeployedControlProfile $Root $FromRun
    Test-CoopControlTree $original $expected -MaxEntryBytes 16777216
    # Re-derive every source hash; the manifest does not select any paths, IDs or actions.
    Test-CoopControlTree $copy $expected -MaxEntryBytes 16777216
    foreach($part in @('profile-localappdata','2K Games')) {
        $dst=Join-Path $dst $part
        if(!(Test-Path -LiteralPath $dst)){[IO.Directory]::CreateDirectory($dst)|Out-Null}
        Assert-CoopControlItem $dst $true
    }
    $final=Join-Path $dst 'Mafia II';if(Test-Path -LiteralPath $final){throw 'Continuation requires a fresh, empty destination'}
    $temp=Join-Path $dst ('.host-resume-'+[Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $temp -ErrorAction Stop|Out-Null
    try {
        Test-CoopControlTree $copy $expected $temp -MaxEntryBytes 16777216
        Test-CoopControlTree $temp $expected -MaxEntryBytes 16777216
        [IO.Directory]::Move($temp,$final)
    } finally {if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Recurse -Force}}
    return $expected
}
