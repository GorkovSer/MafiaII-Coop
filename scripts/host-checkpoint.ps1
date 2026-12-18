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
function Read-CoopFrozenManifest([string]$Root,[string]$Run) {
    $dir=Get-CoopControlRun $Root $Run
    $folder=Join-Path $dir 'closed-host-checkpoint';Assert-CoopControlItem $folder $true
    $p=Join-Path $folder 'manifest.json';Assert-CoopControlItem $p $false
    $f=[IO.File]::Open($p,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {[byte[]]$b=Read-CoopControlBytes $f $f.Length 8192} finally {$f.Dispose()}
    $offset=0;if($b.Length -ge 3 -and $b[0] -eq 239 -and $b[1] -eq 187 -and $b[2] -eq 191){$offset=3}
    $json=[Text.UTF8Encoding]::new($false,$true).GetString($b,$offset,$b.Length-$offset)
    if(!$json.TrimStart().StartsWith('{')){throw 'Invalid frozen manifest'}
    $m=ConvertFrom-Json -InputObject $json -ErrorAction Stop
    if($m -isnot [Management.Automation.PSCustomObject]){throw 'Invalid frozen checkpoint object'}
    return [pscustomobject]@{value=$m;sha=(Get-CoopControlDigest $b)}
}

function Get-CoopFrozenManifestHash([string]$Root,[string]$Run) {
    return (Read-CoopFrozenManifest $Root $Run).sha
}

function Confirm-CoopClosedHost([string]$Root,[string]$Run,$Seen=$null) {
    if($null -eq $Seen){$Seen=@{}}
    if($Seen.Count -ge 128 -or $Seen.ContainsKey($Run)){throw 'Loop or unsupported depth in closed-host history'}
    $Seen[$Run]=$true
    $dir=Get-CoopControlRun $Root $Run
    $pr=Join-Path $dir 'checkpoint-input.json'
    $done=Join-Path $dir 'launch-result.json'
    $ini=Join-Path $dir 'coop-session.ini'
    $log=Join-Path $dir 'probe.log'
    $offline=Join-Path $dir 'offline-host-launch.json'
    $fromOffline=Test-Path -LiteralPath $offline
    if($fromOffline -eq (Test-Path -LiteralPath $pr)){throw 'Missing or conflicting closed-host origin'}
    foreach($p in @($done,$log)){Assert-CoopControlItem $p $false}
    if($fromOffline) {
        if(Test-Path -LiteralPath $ini){throw 'Network config in an offline-only ancestor'}
        Assert-CoopControlItem $offline $false
        $origin=Read-CoopRunJson $offline
        if($origin.schema -ne 1 -or $origin.role -cne 'isolated-host-offline' -or
           [string]$origin.from_run -cnotmatch '\A[0-9]{8}-[0-9]{6}-[0-9]{3}\z' -or
           [string]$origin.input_manifest_sha256 -cnotmatch '\A[0-9a-f]{64}\z' -or $origin.verified_nonvideo_files -ne 6 -or
           $origin.network_admitted -isnot [bool] -or $origin.network_admitted -or
           $origin.game_load_verified -isnot [bool] -or $origin.game_load_verified){throw 'Invalid offline host origin'}
        $parent=Confirm-CoopClosedHost $Root ([string]$origin.from_run) $Seen
        if((Get-CoopFrozenManifestHash $Root $origin.from_run) -cne $origin.input_manifest_sha256){throw 'The preceding host checkpoint differs from the one supplied to the game'}
        $build=Join-Path $dir 'host-origin-build.json';Assert-CoopControlItem $build $false
        $id=Read-CoopRunJson $build
        if($id.schema -ne 1 -or [string]$id.source -cnotmatch '\A[0-9a-f]{40}\z' -or
           [string]$id.runtime -cnotmatch '\A[0-9a-f]{64}\z' -or [string]$id.launcher -cnotmatch '\A[0-9a-f]{64}\z'){throw 'No runtime binding for offline host'}
        Confirm-CoopHostOriginBuild $Root $origin.from_run $id
    } else {
        foreach($p in @($pr,$ini)){Assert-CoopControlItem $p $false}
        $r=Read-CoopRunJson $pr
        if($r.schema -ne 1 -or $r.approved_checkpoint_inputs_verified -isnot [bool] -or !$r.approved_checkpoint_inputs_verified -or
           $r.verified_nonvideo_files -ne 6 -or $r.engine_load_verified -isnot [bool] -or $r.engine_load_verified -or
           $r.shared_attempt_verified -isnot [bool] -or $r.shared_attempt_verified){throw 'Missing known initial isolated input'}
    }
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
    if(!$fromOffline) {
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
        if($fromOffline) {
            if($part -match '(?m)^network='){throw 'An offline ancestor started a network worker'}
        } elseif($hostListen.Count -ne 1 -or $part -match '(?m)^network=(connecting|ready_guest) '){throw 'No matching host listening startup'}
        if($ids.Count -ne 1 -or $ids[0].Groups[1].Value -cne [string]$r.child_identity.pid -or
           $redirect.Count -ne 1 -or $redirect[0].Groups[1].Value -cne '1' -or $redirect[0].Index -lt $ids[0].Index) {
            throw 'No matching redirected child startup'
        }
    } finally {$file.Dispose()}
    return $dir
}

function Test-CoopHostEnvelope([byte[]]$Bytes,[uint32]$ExpectedSlot) {
    # Same non-security GSAV corruption check as the existing offline auditor.
    # Even a matching envelope is NOT a verified checkpoint/mission/load.
    if($null -eq ('CoopIsolatedCheckpointGuard' -as [type])){
        Add-Type -TypeDefinition @'
public static class CoopIsolatedCheckpointGuard {
    static uint Word(byte[] b, int p) {return (uint)(b[p]|(b[p+1]<<8)|(b[p+2]<<16)|(b[p+3]<<24));}
    public static bool Envelope(byte[] b, uint slot) {
        if(b==null || b.Length<52 || b.Length>16777216 || b[0]!=71 || b[1]!=83 || b[2]!=65 || b[3]!=86) return false;
        uint v=Word(b,4); if((v!=24 && v!=25) || Word(b,b.Length-4)!=4 || Word(b,40)!=slot) return false;
        uint h=5381; unchecked {for(int i=0;i<b.Length-8;i++) h=h*33+(uint)(int)(sbyte)b[i];}
        return h==Word(b,b.Length-8);
    }
}
'@
    }
    return [CoopIsolatedCheckpointGuard]::Envelope($Bytes,$ExpectedSlot)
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
        if($rel -cmatch '/sav(1|100|200)\.dat$') {
            # A valid GSAV copied from a different member is not this slot.
            # This discriminates files, never chapters or native attempts.
            if(!(Test-CoopHostEnvelope $b ([uint32]$Matches[1]))){throw 'Unsupported or incomplete isolated save envelope'}
            if($hash -cne $Control.files[$rel].digest){$changed=$true}
        }
        $files[$rel]=[pscustomobject]@{size=$b.Length;digest=$hash}
    }
    return [pscustomobject]@{slot=$slot;files=$files;save_changed=$changed}
}

function Test-CoopChangedSinceInput([string]$Root,[string]$Run,$Set) {
    $dir=Get-CoopControlRun $Root $Run;$offline=Join-Path $dir 'offline-host-launch.json'
    if(!(Test-Path -LiteralPath $offline)){return [bool]$Set.save_changed}
    Assert-CoopControlItem $offline $false;$from=Read-CoopRunJson $offline
    $pair=Read-CoopFrozenManifest $Root $from.from_run
    if($pair.sha -cne $from.input_manifest_sha256){throw 'Lost predecessor input'}
    $stored=$pair.value;$changed=$false
    foreach($n in @(1,100,200)){
        $name="Saves/$($Set.slot)/sav$n.dat"
        $v=@($stored.files | Where-Object {$_.name -ceq $name})
        if($v.Count -ne 1 -or [string]$v[0].sha256 -cnotmatch '\A[0-9a-f]{64}\z'){throw 'Incomplete preceding save slot'}
        if($v[0].sha256 -cne $Set.files[$name].digest){$changed=$true}
    }
    return $changed
}

function Save-CoopHostCheckpoint([string]$Root,[string]$Run,$Control) {
    $runDir=Confirm-CoopClosedHost $Root $Run
    $src=Get-CoopDeployedControlProfile $Root $Run
    $final=Join-Path $runDir 'closed-host-checkpoint'
    if(Test-Path -LiteralPath $final){throw 'Existing checkpoint is immutable'}
    $expected=Get-CoopPostExitInputs $src $Control
    # Refuse unfamiliar extra/absent files, even if the supported saves did not change.
    Test-CoopControlTree $src $expected -MaxEntryBytes 16777216
    if(!(Test-CoopChangedSinceInput $Root $Run $expected)){return 'no_changed_save'}
    $origin=if(Test-Path -LiteralPath (Join-Path $runDir 'offline-host-launch.json')){'closed-isolated-offline-host'}else{'closed-isolated-control-host'}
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
            origin=$origin;archive_sent=$false;game_load_verified=$false;files=$entries})
        [IO.Directory]::Move($temp,$final)
        return 'preserved'
    } finally {if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Recurse -Force}}
}

function Copy-CoopClosedHostCheckpoint([string]$Root,[string]$FromRun,[string]$ToRun,$Control) {
    if($FromRun -ceq $ToRun){throw 'Refusing to overwrite the earlier host'}
    $src=Confirm-CoopClosedHost $Root $FromRun;$dst=Get-CoopControlRun $Root $ToRun
    $source=Join-Path $src 'closed-host-checkpoint';Assert-CoopControlItem $source $true
    $sourceManifest=Read-CoopFrozenManifest $Root $FromRun
    $m=$sourceManifest.value
    $origin=if(Test-Path -LiteralPath (Join-Path $src 'offline-host-launch.json')){'closed-isolated-offline-host'}else{'closed-isolated-control-host'}
    if($m.schema -ne 1 -or $m.source_run -cne $FromRun -or $m.origin -cne $origin -or
       $m.archive_sent -isnot [bool] -or $m.archive_sent -or $m.game_load_verified -isnot [bool] -or $m.game_load_verified -or
       @($m.files).Count -ne $Control.files.Count){throw 'Unsupported isolated checkpoint manifest'}
    $expected=[pscustomobject]@{slot=$Control.slot;files=@{};source_manifest_sha256=$sourceManifest.sha}
    foreach($e in $m.files) {
        $path=[string]$e.name
        if(@($Control.files.Keys) -cnotcontains $path -or $expected.files.ContainsKey($path) -or
           ($e.bytes -isnot [long] -and $e.bytes -isnot [int]) -or $e.bytes -lt 1 -or $e.bytes -gt 16MB -or
           [string]$e.sha256 -cnotmatch '\A[a-f0-9]{64}\z'){throw 'Unexpected isolated checkpoint manifest item'}
        $expected.files[$path]=[pscustomobject]@{size=$e.bytes;digest=$e.sha256}
    }
    $copy=Join-Path $source 'profile'
    $actual=Get-CoopPostExitInputs $copy $Control
    if(!(Test-CoopChangedSinceInput $Root $FromRun $actual)){throw 'The preserved host has no changed save'}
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

function Get-CoopOfflinePackage([string]$Root) {
    $manifest=Join-Path $Root 'visual-preview-manifest.json';Assert-CoopControlItem $manifest $false
    $m=Read-CoopRunJson $manifest 131072
    if($m.schema -ne 1 -or $m.protocol -ne 3 -or $m.module_version -ne 6 -or $m.mode -cne 'visual-only-preview' -or
       [string]$m.source_commit -cnotmatch '\A[0-9a-f]{40}\z' -or
       [string]$m.build_directory -cnotmatch '\Abuild/[a-zA-Z0-9_-]{1,80}\z' -or
       @($m.files).Count -gt 256){throw 'An exact packaged preview is required for starting'}
    $required=@('scripts/start-probe.ps1','scripts/launcher-files.ps1','scripts/host-checkpoint.ps1','scripts/launch-result.ps1',
        'scripts/prepare-host-continuation.ps1','testdata/story-save.json','testdata/story-save.zip',
        ($m.build_directory+'/probe_launcher.exe'),($m.build_directory+'/coop_observer.dll'))
    foreach($name in $required) {
        $entry=@($m.files | Where-Object {$_.path -ceq $name})
        if($entry.Count -ne 1 -or ($entry[0].bytes -isnot [long] -and $entry[0].bytes -isnot [int]) -or
           $entry[0].bytes -lt 1 -or $entry[0].bytes -gt 32MB -or
           [string]$entry[0].sha256 -cnotmatch '\A[0-9a-f]{64}\z'){throw 'Missing or ambiguous continuation package member'}
        $p=$Root;$parts=$name.Split('/')
        for($k=0;$k -lt $parts.Length;$k++) {
            $p=Join-Path $p $parts[$k];Assert-CoopControlItem $p ($k -lt $parts.Length-1)
        }
        $inputStream=[IO.File]::Open($p,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        try {
            if($inputStream.Length -ne $entry[0].bytes){throw 'Changed continuation package member'}
            $sha=[Security.Cryptography.SHA256]::Create()
            try {$h=[BitConverter]::ToString($sha.ComputeHash($inputStream)).Replace('-','').ToLowerInvariant()}
            finally {$sha.Dispose()}
            if($h -cne $entry[0].sha256){throw 'Changed continuation package member'}
        } finally {$inputStream.Dispose()}
    }
    $runtime=@($m.files|Where-Object {$_.path -ceq ($m.build_directory+'/coop_observer.dll')})[0].sha256
    $launcher=@($m.files|Where-Object {$_.path -ceq ($m.build_directory+'/probe_launcher.exe')})[0].sha256
    return [pscustomobject]@{source=[string]$m.source_commit;build=[string]$m.build_directory;runtime=$runtime;launcher=$launcher}
}

# Read metadata only. "Absent" is deliberately restricted to the two ordinary
# not-found results; inaccessible or ambiguous paths are not clean accounts.
function Get-CoopOfflinePathState([string]$Path) {
    try {$attr=[IO.File]::GetAttributes($Path)}
    catch [IO.FileNotFoundException] {return 'absent'}
    catch [IO.DirectoryNotFoundException] {return 'absent'}
    if($attr -band [IO.FileAttributes]::ReparsePoint){return 'redirected'}
    if($attr -band [IO.FileAttributes]::Directory){return 'directory'}
    return 'file'
}

function Assert-CoopOfflineOriginalsAbsent([string[]]$Candidates) {
    if($Candidates.Count -ne 3){throw 'Cannot establish a clean test account'}
    foreach($p in $Candidates) {
        if([string]::IsNullOrWhiteSpace($p) -or ![IO.Path]::IsPathRooted($p)){throw 'Cannot establish profile location'}
        $full=[IO.Path]::GetFullPath($p)
        $root=[IO.Path]::GetPathRoot($full)
        if($full.Length -le $root.Length -or $p.Replace([IO.Path]::AltDirectorySeparatorChar,[IO.Path]::DirectorySeparatorChar) -cne $full -or
           (Get-CoopOfflinePathState $root) -cne 'directory'){throw 'Cannot establish an ordinary local profile root'}
        $cursor=$root;$missing=$false
        # Never query a descendant until every preceding component has been
        # observed as an ordinary directory. No directory enumeration or file
        # reads, including at a missing, linked, or inaccessible component.
        foreach($part in $full.Substring($root.Length).Split([IO.Path]::DirectorySeparatorChar)) {
            if(!$part -or $part -eq '.' -or $part -eq '..'){throw 'Ambiguous profile path component'}
            $cursor=[IO.Path]::Combine($cursor,$part)
            $state=Get-CoopOfflinePathState $cursor
            if($state -ceq 'absent'){$missing=$true;break}
            if($state -cne 'directory'){throw 'Offline test refuses a redirected, non-directory or ambiguous profile location'}
        }
        if(!$missing){throw 'This offline test requires an account without personal Mafia II profiles; no personal files were read'}
    }
}

function Get-CoopCleanOfflinePaths {
    if([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT){throw 'The offline game launch requires Windows'}
    # Obtain known-folder path strings without asking the shell to verify or
    # create their targets before our own component-by-component preflight.
    $noVerify=[Environment+SpecialFolderOption]::DoNotVerify
    $bases=@([Environment]::GetFolderPath('LocalApplicationData',$noVerify),[Environment]::GetFolderPath('ApplicationData',$noVerify),
             [Environment]::GetFolderPath('MyDocuments',$noVerify))
    # Never follow a redirected network folder to look inside it. The guard
    # only checks whether the three exact game roots exist; not their contents.
    foreach($base in $bases){
        if([string]::IsNullOrWhiteSpace($base) -or $base -cnotmatch '\A[A-Za-z]:[\\/]' -or
           [IO.DriveInfo]::new([IO.Path]::GetPathRoot($base)).DriveType -ne [IO.DriveType]::Fixed) {
            throw 'A clean local Windows test account is required'
        }
    }
    if([IO.Path]::GetFullPath($env:LOCALAPPDATA) -ine [IO.Path]::GetFullPath($bases[0]) -or
       [IO.Path]::GetFullPath($env:APPDATA) -ine [IO.Path]::GetFullPath($bases[1])){throw 'Ambiguous local profile locations'}
    $paths=@([IO.Path]::Combine($bases[0],'2K Games','Mafia II'),[IO.Path]::Combine($bases[1],'2K Games','Mafia II'),
              [IO.Path]::Combine($bases[2],'My Games','Mafia II'))
    Assert-CoopOfflineOriginalsAbsent $paths
    return $paths
}
function Assert-CoopOfflineTestAccount {
    $null=Get-CoopCleanOfflinePaths
}

function Confirm-CoopHostOriginBuild([string]$Root,[string]$Run,$Package) {
    $r=Get-CoopControlRun $Root $Run;$p=Join-Path $r 'host-origin-build.json';Assert-CoopControlItem $p $false
    $m=Read-CoopRunJson $p
    if($m.schema -ne 1 -or $m.source -cne $Package.source -or $m.runtime -cne $Package.runtime -or
       $m.launcher -cne $Package.launcher){throw 'This host was not started with this exact packaged runtime'}
}
