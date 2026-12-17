# Small run metadata only. Readers share delete access so atomic replacement works.
function Read-CoopRunJson([string]$Path,[int]$LimitBytes=8192) {
    if($LimitBytes -lt 1 -or $LimitBytes -gt 4194304){throw 'Invalid run metadata size limit'}
    $stream=[IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,
        ([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete))
    try {
        if($stream.Length -gt $LimitBytes){throw 'Run metadata exceeds its size limit'}
        # Bound the actual read too: another writer can grow the file after Length.
        $bytes=New-Object byte[] ($LimitBytes+1)
        $count=0
        while($count -lt $bytes.Length) {
            $read=$stream.Read($bytes,$count,$bytes.Length-$count)
            if(!$read){break}
            $count+=$read
        }
        if($count -gt $LimitBytes){throw 'Run metadata exceeds its size limit'}
        $offset=0
        if($count -ge 3 -and $bytes[0] -eq 239 -and $bytes[1] -eq 187 -and $bytes[2] -eq 191){$offset=3}
        $utf8=New-Object Text.UTF8Encoding($false,$true)
        $json=$utf8.GetString($bytes,$offset,$count-$offset)
        if([string]::IsNullOrWhiteSpace($json)){throw 'Run metadata is empty'}
        if(!$json.TrimStart().StartsWith('{')){throw 'Run metadata must be a JSON object'}
        $value=ConvertFrom-Json -InputObject $json -ErrorAction Stop
        if($null -eq $value -or $value -isnot [Management.Automation.PSCustomObject]) {
            throw 'Run metadata must be a JSON object'
        }
        return $value
    } finally {$stream.Dispose()}
}
function Write-CoopRunJson([string]$Path,$Value) {
    $temporary=$Path+'.'+[Guid]::NewGuid().ToString('N')+'.tmp'
    try {
        $json=$Value | ConvertTo-Json -Depth 6
        [IO.File]::WriteAllText($temporary,$json,(New-Object Text.UTF8Encoding($false)))
        # Windows PowerShell converts ordinary $null to an empty string here.
        # Pass a real null backup filename to .NET rather than an invalid path.
        if([IO.File]::Exists($Path)){[IO.File]::Replace($temporary,$Path,[NullString]::Value)}
        else {[IO.File]::Move($temporary,$Path)}
    } finally {
        try {if([IO.File]::Exists($temporary)){[IO.File]::Delete($temporary)}} catch {}
    }
}
function Write-CoopSessionPhase([string]$SessionInfoPath,[string]$Phase,[string]$SessionId) {
    if(!$SessionInfoPath){return}
    # A progress-file problem must not interrupt the game or profile verification.
    try {
        $path=Join-Path (Split-Path $SessionInfoPath -Parent) 'session-state.json'
        Write-CoopRunJson $path @{schema=1;phase=$Phase;session_id=$SessionId;
            updated_utc=[DateTime]::UtcNow.ToString('o')}
    } catch {}
}
function New-CoopSessionFailure([string]$Code,[string]$Message,[Exception]$Cause) {
    $failure=if($Cause){New-Object InvalidOperationException($Message,$Cause)}
        else {New-Object InvalidOperationException($Message)}
    $failure.Data['CoopFailureCode']=$Code
    return $failure
}
function Save-CoopActiveRun([string]$Root,[string]$RunDirectory,$Process) {
    $runId=Split-Path $RunDirectory -Leaf
    if($runId -notmatch '\A\d{8}-\d{6}-\d{3}-[a-f0-9]{8}\z'){throw 'Unexpected launcher run identifier'}
    Write-CoopRunJson (Join-Path $Root 'work/active-launcher-run.json') @{
        schema=1;run_id=$runId;worker_pid=$Process.Id;
        worker_start_ticks=$Process.StartTime.ToUniversalTime().Ticks.ToString([Globalization.CultureInfo]::InvariantCulture)
    }
}
function Open-CoopActiveRun([string]$Root) {
    $path=Join-Path $Root 'work/active-launcher-run.json'
    if(!(Test-Path -LiteralPath $path)){return $null}
    $active=Read-CoopRunJson $path
    if($active.schema -ne 1 -or $active.run_id -notmatch '\A\d{8}-\d{6}-\d{3}-[a-f0-9]{8}\z' -or
        [string]$active.worker_start_ticks -notmatch '\A\d{1,19}\z' -or
        [string]$active.worker_pid -notmatch '\A[1-9]\d{0,9}\z'){throw 'Invalid active launcher reference'}
    $process=$null
    try {
        $process=Get-Process -Id ([int]$active.worker_pid) -ErrorAction SilentlyContinue
        if(!$process){return $null}
        $actual=$process.StartTime.ToUniversalTime().Ticks.ToString([Globalization.CultureInfo]::InvariantCulture)
        if($actual -cne [string]$active.worker_start_ticks -or $process.HasExited) {
            $process.Dispose();return $null
        }
        $allowed=@((Join-Path $env:SystemRoot 'System32/WindowsPowerShell/v1.0/powershell.exe'),
            (Join-Path $env:SystemRoot 'SysWOW64/WindowsPowerShell/v1.0/powershell.exe'))
        if($allowed -notcontains $process.Path){$process.Dispose();return $null}
        # Retain the handle so ExitCode remains available after an attached worker exits.
        $process.EnableRaisingEvents=$true
        $directory=Join-Path $Root ('work/launcher-runs/'+$active.run_id)
        $request=Read-CoopRunJson (Join-Path $directory 'request.json')
        if($request.schema -ne 1 -or $request.role -notin @('host','guest')){throw 'Invalid active run request'}
        return [pscustomobject]@{process=$process;directory=$directory;request=$request}
    } catch {if($process){$process.Dispose()};throw}
}
# Independent per-run selections. Old request files may have only the local
# checkbox. Receiving locally does not consent to sharing with another player.
function Get-CoopJoeSelection($Request) {
    if($null -ne $request.PSObject.Properties['local_joe_preview'] -and $request.local_joe_preview -isnot [bool]) {throw 'Invalid local observation selection'}
    if($null -ne $request.PSObject.Properties['host_joe_spectator'] -and $request.host_joe_spectator -isnot [bool]) {throw 'Invalid network observation selection'}
    return @{local=($request.local_joe_preview -eq $true);peer=($request.host_joe_spectator -eq $true)}
}
function Get-CoopJoeLaunchArguments([bool]$ObserveLocalJoe,[bool]$EnableHostJoeSpectator) {
    $launch=@{}
    if($ObserveLocalJoe -or $EnableHostJoeSpectator){
        $launch.QuestObservationKey=[uint32]2;$launch.QuestObservationSamples=[uint32]1200
        # Preserve the ordinary named/transition evidence consumed by the private pair audit.
        # A matching label is not an authorization to act on a shared objective.
        $launch.QuestObservationName='0251010003'
    }
    # Never infer sharing from QuestObservationKey or the original local checkbox.
    if($EnableHostJoeSpectator){$launch.EnableHostJoeSpectator=$true}
    return $launch
}
# The validated launcher/probe and a portable data-only fixture use the same
# INI builder. It does not write files, look up a process, or send anything.
function Get-CoopSessionNetworkIni([ValidateSet('host','guest')][string]$NetworkRole,[string]$Address,
        [ValidateRange(1,65535)][int]$Port,[bool]$VisualNetwork,
        [ValidatePattern('^[A-Za-z0-9_.-]{1,64}$')][string]$VisualScene,
        [ValidateSet('fixed','adaptive')][string]$AvatarInterpolation,[bool]$EnableHostJoeSpectator) {
    $parsedAddress=$null
    if($Address -notmatch '^(0|[1-9]\d{0,2})(\.(0|[1-9]\d{0,2})){3}$' -or
       ![Net.IPAddress]::TryParse($Address,[ref]$parsedAddress) -or
       $parsedAddress.AddressFamily -ne [Net.Sockets.AddressFamily]::InterNetwork) {
        throw 'A literal IPv4 address is required'
    }
    $visualSettings=''
    if($VisualNetwork) {
        # This is explicit operator agreement on a scene label, NOT automatic
        # mission/save detection. Its capability cannot authorize physical actors.
        $sceneHasher=[Security.Cryptography.SHA256]::Create()
        try {$sceneDigest=$sceneHasher.ComputeHash([Text.Encoding]::UTF8.GetBytes("MafiaII-Coop visual-only scene approval/v1`n$VisualScene"))}
        finally {$sceneHasher.Dispose()}
        $sceneKey=([BitConverter]::ToString($sceneDigest)).Replace('-','').ToLowerInvariant()
        $visualSettings="visual_only=1`r`nscene_key=$sceneKey`r`navatar_interpolation=$($AvatarInterpolation.ToLowerInvariant())`r`n"
        if($EnableHostJoeSpectator){$visualSettings+="host_joe_spectator=1`r`n"}
    }
    return "[network]`r`nrole=$NetworkRole`r`naddress=$Address`r`nport=$Port`r`n$visualSettings"
}
