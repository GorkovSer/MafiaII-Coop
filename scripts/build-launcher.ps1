param([Parameter(Mandatory=$true)][string]$Toolchain,[string]$OutputDirectory='build/launcher',[switch]$KeepPrivateSymbols)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$toolRoot=if([IO.Path]::IsPathRooted($Toolchain)){$Toolchain}else{[IO.Path]::GetFullPath((Join-Path $root $Toolchain))}
$cc=Join-Path $toolRoot 'bin/i686-w64-mingw32-clang.exe'
$windres=Join-Path $toolRoot 'bin/i686-w64-mingw32-windres.exe'
$out=Join-Path $root $OutputDirectory
New-Item -ItemType Directory -Path $out -Force | Out-Null
. (Join-Path $PSScriptRoot 'build-provenance.ps1')
$buildRecord=Start-CoopBuildProvenance -Root $root -OutputDirectory $out -Kind frontend -KeepPrivateSymbols:$KeepPrivateSymbols
$playerLink=@();if(!$KeepPrivateSymbols){$playerLink=@('-Wl,--strip-all','-Wl,--build-id=none')}
# GDI+ is not required to cross-build the real Windows frontend. Derive the
# in-process type from source bytes so a second invocation after an edit cannot
# reuse a previously compiled renderer with the same name in Windows PowerShell.
$markSource=Join-Path $PSScriptRoot 'launcher-icon.cs'
$typeName='CoopLauncherMark_'+(Get-FileHash -LiteralPath $markSource -Algorithm SHA256).Hash
$mark=$typeName -as [type]
if(!$mark) {
    $code=[IO.File]::ReadAllText($markSource).Replace('CoopLauncherMark',$typeName)
    Add-Type -TypeDefinition $code -Language CSharp -ErrorAction Stop
    $mark=$typeName -as [type]
}
$icon=Join-Path $out 'launcher.ico'
$mark::WriteIcon($icon)
$manifest=(Join-Path $root 'src/launcher/frontend.manifest').Replace('\','/')
$rc=Join-Path $out 'frontend.rc';$object=Join-Path $out 'frontend-resource.o'
[IO.File]::WriteAllText($rc,('1 ICON "'+$icon.Replace('\','/')+'"'+"`r`n"+'1 24 "'+$manifest+'"'),[Text.Encoding]::UTF8)
& $windres -i $rc -o $object
if($LASTEXITCODE -ne 0){throw 'Frontend resource compilation failed'}
& $cc @playerLink -std=c11 -O2 -Wall -Wextra -Werror -static '-Wl,--no-insert-timestamp' -municode -mwindows (Join-Path $root 'src/launcher/frontend.c') $object -o (Join-Path $out 'MafiaII-Coop.exe') -luser32
if($LASTEXITCODE -ne 0){throw 'Frontend compilation failed'}
Complete-CoopBuildProvenance -Root $root -OutputDirectory $out -Record $buildRecord -Artifacts @('MafiaII-Coop.exe')
Write-Output (Join-Path $out 'MafiaII-Coop.exe')
