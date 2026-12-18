# Build-side helper. The players still only extract one ZIP; no extra runtime.
function New-CoopPreviewArchive([string]$Stage,[string]$Destination,[object[]]$Records) {
    Add-Type -AssemblyName System.IO.Compression
    # ZIP DOS timestamps do not carry a timezone. Use a literal representable
    # value for all members; the filename/output folder can remain time-stamped.
    # Pin permissions as well: these Windows programs do not need UNIX mode bits.
    $memberTime=[DateTimeOffset]::new(1980,1,1,0,0,0,[TimeSpan]::Zero)
    $prefix='MafiaII-Coop-visual-preview/'
    $expected=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach($record in $Records) {
        $relative=[string]$record.path
        foreach($part in $relative.Split('/')) {
            if($part -cnotmatch '^[A-Za-z0-9_-][A-Za-z0-9_.-]*$' -or $part.EndsWith('.')) {
                throw 'Invalid preview member name'
            }
        }
        if($expected.ContainsKey($prefix+$relative) -or $record.sha256 -cnotmatch '^[a-f0-9]{64}$' -or
           $null -eq $record.bytes -or [long]$record.bytes -lt 0) {throw 'Invalid preview member record'}
        $expected.Add($prefix+$relative,$record)
    }
    if(!$expected.ContainsKey($prefix+'visual-preview-manifest.json')) {throw 'Missing preview manifest record'}
    if([IO.File]::Exists($Destination)) {throw 'Package already exists; no overwrite performed'}
    $parent=[IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($Destination))
    $temp=Join-Path $parent ('.preview-'+[Guid]::NewGuid().ToString('N')+'.partial')
    $ownsTemp=$false
    try {
        $stream=[IO.File]::Open($temp,[IO.FileMode]::CreateNew,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
        $ownsTemp=$true
        try {
            $writer=[IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Create,$true)
            try {
                # Never recurse over staging: only the explicit reviewed inputs may enter the ZIP.
                foreach($record in $Records) {
                    $entry=$writer.CreateEntry($prefix+$record.path,[IO.Compression.CompressionLevel]::Optimal)
                    $entry.LastWriteTime=$memberTime
                    $entry.ExternalAttributes=0
                    $inputFile=[IO.File]::OpenRead((Join-Path $Stage $record.path))
                    try {
                        $output=$entry.Open()
                        try {$inputFile.CopyTo($output)} finally {$output.Dispose()}
                    } finally {$inputFile.Dispose()}
                }
            } finally {$writer.Dispose()}

            $stream.Position=0
            $reader=[IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Read,$true)
            try {
                foreach($entry in $reader.Entries) {
                    $record=$expected[$entry.FullName]
                    if($null -eq $record -or $entry.FullName -cne ($prefix+$record.path) -or
                       $entry.Length -ne $record.bytes) {throw 'Unexpected or changed member in preview ZIP'}
                    $member=$entry.Open()
                    try {$hash=(Get-FileHash -InputStream $member -Algorithm SHA256).Hash.ToLowerInvariant()}
                    finally {$member.Dispose()}
                    if($hash -cne $record.sha256) {throw 'Changed member bytes in preview ZIP'}
                    [void]$expected.Remove($entry.FullName)
                }
                if($expected.Count) {throw 'Missing member in preview ZIP'}
            } finally {$reader.Dispose()}
            $stream.Position=0
            $zipHash=(Get-FileHash -InputStream $stream -Algorithm SHA256).Hash.ToLowerInvariant()
        } finally {$stream.Dispose()}
        # The two-argument Move does not replace an existing destination.
        [IO.File]::Move($temp,$Destination)
        $ownsTemp=$false
        return $zipHash
    } finally {
        if($ownsTemp) {[IO.File]::Delete($temp)}
    }
}
