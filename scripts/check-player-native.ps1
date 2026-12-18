# Build/packaging only. Reject private debug contents before creating a player archive.
# Do not include the offending path/symbols in exceptions or external reports.
function Assert-CoopPlayerImage([string]$Path) {
    $info=Get-Item -LiteralPath $Path -ErrorAction Stop
    if($info.Length -lt 512 -or $info.Length -gt 32MB){throw 'Invalid player PE size'}
    $b=[IO.File]::ReadAllBytes($info.FullName)
    $pe=[int64][BitConverter]::ToUInt32($b,60)
    if($b[0] -ne 0x4d -or $b[1] -ne 0x5a -or $pe -lt 64 -or $pe+24 -gt $b.Length -or
       [BitConverter]::ToUInt32($b,$pe) -ne 0x4550 -or [BitConverter]::ToUInt16($b,$pe+4) -ne 0x14c) {
        throw 'Invalid x86 player PE header'
    }
    $n=[BitConverter]::ToUInt16($b,$pe+6);$o=$pe+24;$h=[BitConverter]::ToUInt16($b,$pe+20)
    if($n -lt 1 -or $n -gt 96 -or $h -lt 152 -or $o+$h+40*$n -gt $b.Length -or
       [BitConverter]::ToUInt16($b,$o) -ne 0x10b -or [BitConverter]::ToUInt32($b,$o+92) -lt 7) {
        throw 'Invalid player PE data directories'
    }
    if([BitConverter]::ToUInt32($b,$pe+12) -or [BitConverter]::ToUInt32($b,$pe+16) -or
       [BitConverter]::ToUInt32($b,$o+144) -or [BitConverter]::ToUInt32($b,$o+148)) {
        throw 'Player PE contains private debug or COFF symbol tables'
    }
    for($i=0;$i -lt $n;$i++) {
        $name=[Text.Encoding]::ASCII.GetString($b,[int]($o+$h+40*$i),8).TrimEnd([char]0)
        if($name -match '^(?:\.debug|\.zdebug|\.stab|/\d+)'){throw 'Player PE contains private debug sections'}
    }
    # Flag pathname-shaped absolute strings; arbitrary relocations such as H:\
    # are not paths. Check narrow bytes and both alignments of UTF-16LE strings.
    # Restrict path components to readable Latin/Cyrillic names. Treating every
    # Unicode letter in a decoded binary as text matches random instruction bytes.
    $atom='[A-Za-z0-9\u00C0-\u024F\u0400-\u052F._-]+'
    $component=$atom+'(?: '+$atom+')*'
    $pathPattern='(?i)(?:^|[\x00\s"''=(])(?:[a-z]:[\\/]|/|\\\\(?![.?][\\/]))(?:'+$component+'[\\/])+'+$component
    # Device identifiers for a monitor (the dot/device namespace) are not paths.
    # UTF-8 includes ASCII; also catch localized directory names and UNC roots.
    if([Text.Encoding]::UTF8.GetString($b) -match $pathPattern){throw 'Player PE contains an absolute build path'}
    foreach($start in @(0,1)) {
        $len=$b.Length-$start;$len-=$len%2
        if([Text.Encoding]::Unicode.GetString($b,$start,$len) -match $pathPattern){throw 'Player PE contains an absolute build path'}
    }
}
