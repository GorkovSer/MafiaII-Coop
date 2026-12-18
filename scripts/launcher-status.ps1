# Incremental, bounded reader of the one session explicitly linked by our worker.
# No process control, network probes, or scanning unrelated session directories.
. (Join-Path $PSScriptRoot 'launcher-files.ps1')
# Switching from receiving to sending is not consent to share automatically.
function Set-CoopJoePreviewRole($Checkbox,[bool]$IsHost) {
    $Checkbox.Checked=$false
    $Checkbox.Text=if($IsHost){'Делиться с гостем статусом цели «Отправляйтесь к Джо» (тест)'}
        else{'Показывать статус цели «Отправляйтесь к Джо» у хоста (тест)'}
    $Checkbox.AccessibleName=$Checkbox.Text
}
function New-CoopLiveState {
    return @{session_id=$null;offset=[long]0;carry='';network='starting';loaded=$false;
        role='';loading=$false;ever_connected=$false;disconnect_reason='';remote_withdrawn=$false;
        paused=$false;scene_ended=$false;avatar=$false;retry_blocked=$false;start_failed=$false;catching_up=$false;
        joe_load=[uint32]0;joe_thread=[uint32]0;joe_scope=$false;joe_status='';joe_ms=[uint64]0;
        host_joe=@{waiting=$false;ready_ms=[uint64]0;session='';generation=[uint32]0;scope_ms=[uint64]0;
            load=[uint32]0;status='';terminal='';have_stamp=$false;ms=[uint64]0;ttl=[uint32]0}}
}
function Read-CoopLiveState([string]$Root,[string]$RunDirectory,[hashtable]$State) {
    $link=Join-Path $RunDirectory 'session-info.json'
    if(!$State.session_id -and (Test-Path -LiteralPath $link)) {
        $info=Read-CoopRunJson $link 1024
        if($info.schema -ne 1 -or $info.session_id -notmatch '\A\d{8}-\d{6}-\d{3}\z') {throw 'Invalid session link'}
        $State.session_id=[string]$info.session_id
    }
    if(!$State.session_id){return}
    $log=Join-Path $Root "work/probe-sessions/$($State.session_id)/probe.log"
    if(!(Test-Path -LiteralPath $log)){return}
    $stream=[IO.File]::Open($log,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::ReadWrite)
    try {
        if($stream.Length -lt $State.offset){throw 'Session log was truncated'}
        [void]$stream.Seek($State.offset,[IO.SeekOrigin]::Begin)
        $bytes=New-Object byte[] 65536
        $count=$stream.Read($bytes,0,$bytes.Length)
        $nextOffset=$State.offset+$count
        $catchingUp=$stream.Length -gt $nextOffset
    } finally {$stream.Dispose()}
    $text=$State.carry+[Text.Encoding]::ASCII.GetString($bytes,0,$count)
    $end=$text.LastIndexOf("`n")
    if($end -lt 0){
        if($text.Length -gt 4096){throw 'Session line exceeds limit'}
        $State.carry=$text;$State.offset=$nextOffset;$State.catching_up=$catchingUp
        return
    }
    $carry=$text.Substring($end+1)
    $lines=$text.Substring(0,$end) -split "`n"
    if($carry.Length -gt 4096){throw 'Session line exceeds limit'}
    foreach($line in $lines) {
        if($line.Length -gt 4096){throw 'Session line exceeds limit'}
    }
    # Commit the read cursor only after the entire batch passes validation.
    # A malformed line must not be skipped on the next timer tick.
    $State.carry=$carry;$State.offset=$nextOffset;$State.catching_up=$catchingUp
    foreach($line in $lines) {
        if($line -match '^network=(\w+) ') {
            $event=$Matches[1]
            # Never reuse a pre-disconnect/readiness row as a new observation.
            if($event -in @('ready_host','ready_guest','disconnected','timeout','host_closed','stopped',
                'retry_busy','retry_wait','retry_connecting','retry_unavailable','retry_refused','build_unreadable','start_failed') -or
                ($event -like 'reject_*' -and $event -ne 'reject_busy')) {
                $State.joe_status='';$peerJoe=$State.host_joe
                $peerJoe.session='';$peerJoe.waiting=$false;$peerJoe.status='';$peerJoe.load=[uint32]0
                # Only an actual guest handshake from this log may open a scope;
                # its local receipt clock is an anchor, not the host's clock.
                if($event -ceq 'ready_guest' -and $line -cmatch '^network=ready_guest thread=[1-9][0-9]* sent=[0-9]+ received=[0-9]+ ms=(0|[1-9][0-9]{0,19}) utc_ms=[0-9]+\r?$') {
                    [uint64]$readyMs=0
                    if([uint64]::TryParse($Matches[1],[ref]$readyMs)){$peerJoe.waiting=$true;$peerJoe.ready_ms=$readyMs}
                }
            }
            if($event -in @('listening','ready_host')) {$State.role='host'}
            if($event -in @('connecting','ready_guest')) {$State.role='guest'}
            if($event -in @('ready_host','ready_guest')) {
                $State.disconnect_reason='';$State.ever_connected=$true;$State.start_failed=$false
                # HELLO establishes a peer, not a fresh, visible world sample.
                # Wait for the new transport to report its first active pose.
                $State.remote_withdrawn=$true;$State.avatar=$false
            }
            # Startup failure happens locally, before peer negotiation.
            # Generic disconnect/retry cleanup must not replace its message.
            if($event -eq 'start_failed') {$State.start_failed=$true}
            if($event -eq 'host_closed' -and $State.role -eq 'guest') {
                $State.disconnect_reason='host_closed';$State.avatar=$false
            }
            if($event -eq 'retry_busy') {$State.disconnect_reason='host_busy'}
            if($event -eq 'timeout' -and $State.disconnect_reason -eq 'host_busy') {$State.disconnect_reason=''}
            if($event -in @('remote_inactive','remote_expired')) {$State.remote_withdrawn=$true}
            if($event -eq 'remote_active') {$State.remote_withdrawn=$false}
            # Guest refusal is immediately followed by disconnected in session.c.
            # That cleanup event must not advertise a retry the transport blocked.
            if($event -eq 'retry_refused') {$State.retry_blocked=$true}
            if($event -in @('ready_host','ready_guest')) {$State.retry_blocked=$false}
            if($event -in @('listening','connecting','ready_host','ready_guest','disconnected',
                'timeout','retry_busy','retry_wait','retry_connecting','retry_unavailable','retry_refused','start_failed','build_unreadable','stopped')) {
                $State.network=$event
            } elseif($event -like 'reject_*' -and $event -ne 'reject_busy') {$State.network='refused'}
            if($event -in @('disconnected','timeout','remote_inactive','remote_expired','stopped',
                'retry_busy','retry_wait','retry_connecting','retry_unavailable','retry_refused','start_failed','build_unreadable') -or
                ($event -like 'reject_*' -and $event -ne 'reject_busy')) {$State.avatar=$false}
        }
        # The local observation is narrower than the ordinary loaded/pose UI:
        # require a paired load_start/load_finish on one callback thread.
        if($line.StartsWith('observer=load_started ')) {
            $State.host_joe.status=''
            $State.joe_load=0;$State.joe_thread=0;$State.joe_scope=$false;$State.joe_status=''
            if($line -cmatch '^observer=load_started value=([1-9][0-9]{0,9}) thread=([1-9][0-9]{0,9}) detail=0\r?$') {
                [uint32]$load=0;[uint32]$thread=0
                if([uint32]::TryParse($Matches[1],[ref]$load) -and [uint32]::TryParse($Matches[2],[ref]$thread)) {
                    $State.joe_load=$load;$State.joe_thread=$thread
                }
            }
        } elseif($line.StartsWith('observer=load_finished ')) {
            $State.host_joe.status=''
            $State.joe_scope=$false;$State.joe_status=''
            if($State.loading -and $State.joe_load -ne 0 -and
               $line -cmatch '^observer=load_finished value=[1-9][0-9]{0,9} thread=([1-9][0-9]{0,9}) detail=0\r?$') {
                [uint32]$thread=0
                $State.joe_scope=[uint32]::TryParse($Matches[1],[ref]$thread) -and $thread -eq $State.joe_thread
            }
        } elseif($line -cmatch '^observer=(mission_before_close|mission_close|game_done|shutdown) ' -or
                 (!$State.loading -and $line -cmatch '^observer=(mission_before_open|mission_open) ')) {
            $State.host_joe.status='';$State.joe_scope=$false;$State.joe_status='';$State.joe_load=0;$State.joe_thread=0
        } elseif($line -cmatch '^observer=game_paused ' -or $line -cmatch '^visual_test=scene_approval_ended ') {
            $State.host_joe.status='';$State.joe_status=''
        } elseif($line.StartsWith('joe_host_')) {
            Read-CoopHostJoeRow $State $line
        } elseif($line.StartsWith('joe_local_observation ')) {
            $previous=$State.joe_status;$State.joe_status=''
            if($line -cmatch '^joe_local_observation status=(active|done|failed|withdrawn) load_starts=(0|[1-9][0-9]{0,9}) observer_only=1 shared_attempt_verified=0 guest_applied=0 ms=(0|[1-9][0-9]{0,19})\r?$') {
                $status=$Matches[1];[uint32]$load=0;[uint64]$stamp=0
                if([uint32]::TryParse($Matches[2],[ref]$load) -and [uint64]::TryParse($Matches[3],[ref]$stamp) -and
                   $stamp -ge $State.joe_ms) {
                    if($status -ne 'withdrawn' -and $State.joe_scope -and $load -eq $State.joe_load -and
                       ($stamp -gt $State.joe_ms -or $previous -ceq $status) -and !$State.paused -and !$State.scene_ended -and
                       $State.network -in @('ready_guest','ready_host','listening')) {$State.joe_status=$status}
                    $State.joe_ms=$stamp
                }
            }
        }
        if($line -match '^observer=load_started ') {$State.loading=$true;$State.loaded=$false;$State.avatar=$false}
        # A sample can identify an already loaded scene, not finish a pending
        # load: old player objects may still be visible between callbacks.
        if($line -match '^observer=load_finished ' -or (!$State.loading -and $line -like 'player_sample *')) {
            $State.loading=$false;$State.loaded=$true
        }
        if($line -match '^observer=game_paused ') {$State.paused=$true;$State.avatar=$false}
        if($line -match '^observer=game_unpaused ') {$State.paused=$false}
        if($line -match '^visual_test=scene_approval_ended ') {$State.scene_ended=$true;$State.avatar=$false}
        if($line -match '^visual_test=(release_requested|scope_withdrawn|scope_changed|scene_invalidated|lost_identity_no_release|timeline_refused) ') {$State.avatar=$false}
        # Delayed visual rows cannot reinstate a withdrawn or disconnected peer.
        if($line -match '^visual_test=network_bound ' -and !$State.remote_withdrawn -and
           !$State.start_failed -and !$State.scene_ended -and !$State.paused -and $State.loaded -and !$State.loading -and
           !$State.disconnect_reason -and $State.network -in @('ready_host','ready_guest')) {
            $State.avatar=$true
        }
    }
}
# This reader accepts only the guest worker's normalized, receipt-anchored
# observations. Host load counters are not guest counters or shared attempt IDs.
function Read-CoopHostJoeRow([hashtable]$State,[string]$Line) {
    $p=$State.host_joe
    if($State.network -cne 'ready_guest' -or $State.role -cne 'guest'){return}
    if($Line.StartsWith('joe_host_scope ')) {
        if(!$p.waiting){return}
        if($Line -cnotmatch '^joe_host_scope session_id=([0-9a-f]{16}) connection_generation=([1-9][0-9]{0,9}) ms=(0|[1-9][0-9]{0,19})\r?$') {return}
        $id=$Matches[1];[uint32]$gen=0;[uint64]$stamp=0
        if($id -ceq '0000000000000000' -or ![uint32]::TryParse($Matches[2],[ref]$gen) -or
           ![uint64]::TryParse($Matches[3],[ref]$stamp) -or $gen -le $p.generation -or $stamp -lt $p.ready_ms) {return}
        $p.waiting=$false;$p.session=$id;$p.generation=$gen;$p.scope_ms=$stamp
        $p.have_stamp=$false;$p.ms=[uint64]0;$p.ttl=[uint32]0;$p.status='';$p.terminal='';$p.load=[uint32]0
        return
    }
    if(!$Line.StartsWith('joe_host_observation ') -or !$p.session){return}
    if($Line -cnotmatch '^joe_host_observation status=(active|done|failed|withdrawn) load_starts=(0|[1-9][0-9]{0,9}) session_id=([0-9a-f]{16}) connection_generation=([1-9][0-9]{0,9}) spectator_only=1 shared_attempt_verified=0 guest_applied=0 ms=(0|[1-9][0-9]{0,19}) valid_for_ms=(0|[1-9][0-9]{0,3})\r?$') {
        $p.status='';return
    }
    $status=$Matches[1];$id=$Matches[3];[uint32]$load=0;[uint32]$gen=0;[uint64]$stamp=0;[uint32]$ttl=0
    if(![uint32]::TryParse($Matches[2],[ref]$load) -or ![uint32]::TryParse($Matches[4],[ref]$gen) -or
       ![uint64]::TryParse($Matches[5],[ref]$stamp) -or ![uint32]::TryParse($Matches[6],[ref]$ttl)){return}
    if($id -cne $p.session -or $gen -ne $p.generation -or $stamp -lt $p.scope_ms -or
       ($p.have_stamp -and $stamp -lt $p.ms) -or ($load -and $load -lt $p.load)){return}
    # The native receiver does not reopen or replace a terminal result in the
    # same host load, even after expiry, withdrawal or a local pause.
    if($load -gt $p.load){$p.terminal=''}
    $regressed = $load -eq $p.load -and $p.terminal -and $status -ne $p.terminal
    if($regressed -or $status -eq 'withdrawn' -or !$load -or !$ttl -or $ttl -gt 1000 -or !$State.joe_scope -or
       $State.paused -or $State.scene_ended -or $State.loading) {
        $p.status='';$p.ttl=[uint32]0
    } elseif($p.have_stamp -and $stamp -eq $p.ms) {
        # A duplicate cannot lengthen validity, resurrect a withdrawal or
        # substitute a different result under the same receive timestamp.
        if($status -cne $p.status -or $load -ne $p.load){$p.status=''}
        elseif($ttl -lt $p.ttl){$p.ttl=$ttl}
    } else {$p.status=$status;$p.ttl=$ttl}
    if($p.status -in @('done','failed')){$p.terminal=$p.status}
    $p.ms=$stamp;$p.have_stamp=$true;if($load){$p.load=$load}
}
function Get-CoopObservationUptime {
    if(!('MafiaCoop.LocalObservationClock' -as [type])) {
        Add-Type -Namespace MafiaCoop -Name LocalObservationClock -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("kernel32.dll")] public static extern ulong GetTickCount64();
'@
    }
    return [MafiaCoop.LocalObservationClock]::GetTickCount64()
}
function Get-CoopHostJoeCode([hashtable]$State,[Nullable[uint64]]$NowMs=$null) {
    $p=$State.host_joe
    if(!$p.session -or !$p.status -or !$State.joe_scope -or $State.catching_up -or !$State.loaded -or
       $State.loading -or $State.paused -or $State.scene_ended -or $State.start_failed -or $State.retry_blocked -or
       $State.disconnect_reason -or $State.role -cne 'guest' -or $State.network -cne 'ready_guest') {return ''}
    if($null -eq $NowMs){$NowMs=Get-CoopObservationUptime}
    if($NowMs -lt $p.ms -or $NowMs-$p.ms -ge $p.ttl){return ''}
    return $p.status
}
# Read the same machine's uptime clock that the observer writes, not wall time
# or file mtime. The optional clock value permits deterministic portable tests.
function Get-CoopLocalJoeCode([hashtable]$State,[Nullable[uint64]]$NowMs=$null) {
    if(!$State.joe_status -or !$State.joe_scope -or $State.catching_up -or !$State.loaded -or
       $State.loading -or $State.paused -or $State.scene_ended -or $State.start_failed -or $State.retry_blocked -or
       $State.disconnect_reason -or $State.network -notin @('ready_guest','ready_host','listening')) {return ''}
    if($null -eq $NowMs) {
        $NowMs=Get-CoopObservationUptime
    }
    if($NowMs -lt $State.joe_ms -or $NowMs-$State.joe_ms -gt 1000){return ''}
    return $State.joe_status
}
function Get-CoopLiveCode([hashtable]$State) {
    # While reopening a long session, older events are not its current status.
    if($State.catching_up){return 'reading_log'}
    if($State.start_failed){return 'start_failed'}
    if($State.network -eq 'stopped'){return 'stopped'}
    if($State.retry_blocked){return 'refused'}
    if($State.network -in @('refused','retry_refused')){return 'refused'}
    if($State.network -eq 'build_unreadable'){return 'build_unreadable'}
    if($State.disconnect_reason){return $State.disconnect_reason}
    if($State.network -in @('disconnected','timeout','retry_wait','retry_connecting','retry_unavailable')){
        if($State.role -eq 'host'){return 'guest_left'}
        if(!$State.ever_connected){return 'waiting_host'}
        return 'reconnecting'
    }
    # The old visual lease is still closed, but transport exit/refusal/retry
    # has a separate lifecycle and must not vanish behind that persistent flag.
    if($State.scene_ended){return 'scene_ended'}
    if($State.loading){return 'loading_checkpoint'}
    if($State.paused){return 'paused'}
    if($State.avatar){return 'avatar_visible'}
    if($State.network -in @('ready_host','ready_guest')){if($State.loaded){return 'waiting_scene'};return 'connected_loading'}
    if($State.network -eq 'listening'){return 'waiting_guest'}
    if($State.network -eq 'connecting'){return 'connecting'}
    return 'starting'
}
function Get-CoopExitSummary($Evidence) {
    $exit=$Evidence.launch_result
    if($exit.waited_for_exit -ne $true -or
        $null -eq $exit.child_exit_code -or $exit.child_exit_code -ne 0 -or
        $null -eq $exit.launcher_exit -or $exit.launcher_exit -ne 0 -or
        $null -eq $exit.original_profile_changed_files -or $exit.original_profile_changed_files -ne 0) {
        throw 'Game exit/profile verification failed; see session-report.json'
    }
    $created=$Evidence.visual_events.creation_registry_confirmed -gt 0
    # The report uses false for both an empty registry and unbalanced events.
    # Only a truly empty lifetime is a legitimate no-avatar exit.
    $seenLifetime=$created -or $Evidence.visual_events.release_requested -gt 0 -or
        $Evidence.visual_events.release_returned -gt 0 -or $Evidence.visual_events.removal_registry_confirmed -gt 0
    if($seenLifetime -and $Evidence.model_lifetimes_balanced_after_exit -ne $true) {
        throw 'Unbalanced avatar lifetime evidence; see session-report.json'
    }
    return @{child_exit_code=0;launcher_exit=0;original_profile_changed_files=0;avatar_created=$created}
}
