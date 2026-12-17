# Evidence is emitted only after the owned launcher's native process wait.
# Missing or duplicate child-exit lines stay unknown; never infer a zero exit.
# Local diagnostics only; an identity does not authorize mute, close, or input.
function Get-CoopLaunchIdentity([AllowEmptyString()][string]$LauncherOutput) {
    $identities=[regex]::Matches($LauncherOutput,'(?m)^probe_child_identity[^\r\n]*')
    $readyRows=[regex]::Matches($LauncherOutput,'(?m)^probe_loaded[^\r\n]*')
    if($identities.Count -ne 1 -or $readyRows.Count -ne 1 -or
        $identities[0].Index -ge $readyRows[0].Index){return $null}
    $binding=[regex]::Match($identities[0].Value,'\Aprobe_child_identity pid=([1-9][0-9]*) creation=([1-9][0-9]*)\z')
    $ready=[regex]::Match($readyRows[0].Value,'\Aprobe_loaded pid=([1-9][0-9]*) log_written=1\z')
    if(!$binding.Success -or !$ready.Success -or $binding.Groups[1].Value -cne $ready.Groups[1].Value){
        return $null
    }
    $pidValue=[uint32]0;$creation=[uint64]0
    if(![uint32]::TryParse($binding.Groups[1].Value,[ref]$pidValue) -or
        ![uint64]::TryParse($binding.Groups[2].Value,[ref]$creation)){return $null}
    # Keep FILETIME decimal text to preserve all bits through JSON consumers.
    return [pscustomobject]@{pid=$pidValue;creation=$binding.Groups[2].Value}
}

function Get-CoopLaunchResult {
    param([AllowEmptyString()][string]$LauncherOutput, [int]$LauncherExit,
          [bool]$WaitedForExit, [int]$OriginalProfileChanges)
    $exitMatch = [regex]::Matches($LauncherOutput, '(?m)^child_exit=(\d+)\r?$')
    $childExit = if($exitMatch.Count -eq 1) {[long]::Parse($exitMatch[0].Groups[1].Value)} else {$null}
    return [pscustomobject]@{schema=1; launcher_exit=$LauncherExit; waited_for_exit=$WaitedForExit;
        child_exit_code=$childExit; original_profile_changed_files=$OriginalProfileChanges;
        child_identity=(Get-CoopLaunchIdentity $LauncherOutput)}
}
