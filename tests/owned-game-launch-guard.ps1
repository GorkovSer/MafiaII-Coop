# This comparison does not collect facts or discover/choose a process.
function Test-CoopOwnedLaunch {
    param([long]$ExpectedPid, [string]$ExpectedImagePath, [string]$ExpectedLaunchFileTime,
          [long]$ObservedPid, [string]$ObservedImagePath, [string]$ObservedLaunchFileTime)

    if($ExpectedPid -lt 1 -or $ExpectedPid -gt [int]::MaxValue -or
        $ExpectedPid -ne $ObservedPid){return $false}

    # Require full normalized Windows drive paths, not aliases, relative paths,
    # streams or traversal. Refuse rather than infer an intended process path.
    foreach($image in @($ExpectedImagePath,$ObservedImagePath)) {
        if($image -notmatch '\A[A-Z]:\\(?:[^\\/:*?"<>|\x00-\x1F]+\\)*mafia2\.exe\z'){return $false}
        foreach($component in $image.Substring(3).Split('\')) {
            if($component.EndsWith('.') -or $component.EndsWith(' ')){return $false}
        }
    }
    if(![string]::Equals($ExpectedImagePath,$ObservedImagePath,[StringComparison]::Ordinal)){return $false}

    $expected=[uint64]0
    $observed=[uint64]0
    if($ExpectedLaunchFileTime -notmatch '\A[1-9][0-9]*\z' -or
        $ObservedLaunchFileTime -notmatch '\A[1-9][0-9]*\z' -or
        ![uint64]::TryParse($ExpectedLaunchFileTime,[ref]$expected) -or
        ![uint64]::TryParse($ObservedLaunchFileTime,[ref]$observed)){return $false}
    return $expected -eq $observed
}
