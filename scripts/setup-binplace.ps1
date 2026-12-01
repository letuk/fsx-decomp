<#
.SYNOPSIS
Extracts BinPlace from the Windows Driver Kit 7.1 ISO without installing anything.

.DESCRIPTION
BinPlace (6.1.6920.0) is the Microsoft release-placement tool that splits public and
private symbols and shortens the CodeView record of an image to the PDB base name
(notes/re/fsx.exe/codeview-gap.md). The script reads the build-tools cabinet from the
ISO with 7-Zip, copies binplace.exe with its x86 helper DLLs into tools\binplace and
adds the VC8 PDB DLLs from the extracted VC8 toolchain. The ISO is not mounted and
no installer is run.
#>
param(
    [string]$Iso = "$PSScriptRoot\..\tools\GRMWDK_EN_7600_1.ISO",
    [string]$Destination = "$PSScriptRoot\..\tools\binplace",
    [string]$Vc8Bin = "$PSScriptRoot\..\tools\vs2005\Program Files\Microsoft Visual Studio 8\Vc7\bin",
    [string]$SevenZip = "$env:ProgramFiles\7-Zip\7z.exe"
)
$ErrorActionPreference = 'Stop'

foreach ($path in $Iso, $SevenZip, (Join-Path $Vc8Bin 'mspdb80.dll')) {
    if (-not (Test-Path -LiteralPath $path)) { throw "Required input not found: $path" }
}
$Destination = [IO.Path]::GetFullPath($Destination)
$work = Join-Path ([IO.Path]::GetTempPath()) ('binplace-extract-' + [Guid]::NewGuid())
New-Item -ItemType Directory -Force -Path $work, $Destination | Out-Null
try {
    & $SevenZip e -y "-o$work" $Iso 'WDK\buildtools_x86fre_cab001.cab' | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "7-Zip could not read $Iso" }
    $cab = Join-Path $work 'buildtools_x86fre_cab001.cab'
    & $SevenZip e -y "-o$work" $cab '_binplace.exe_*' '_dbghelp.dll_*' '_SymbolCheck.dll_*' | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "7-Zip could not read $cab" }

    # The cabinet holds copies for several architectures; keep the x86 (0x14c) images.
    function Get-Machine([string]$File) {
        $bytes = [IO.File]::ReadAllBytes($File)
        $pe = [BitConverter]::ToInt32($bytes, 0x3c)
        return [BitConverter]::ToUInt16($bytes, $pe + 4)
    }
    foreach ($name in 'binplace.exe', 'dbghelp.dll', 'SymbolCheck.dll') {
        $source = Get-ChildItem -LiteralPath $work -Filter "_$name`_*" |
            Where-Object { (Get-Machine $_.FullName) -eq 0x14c } | Select-Object -First 1
        if (-not $source) { throw "No x86 $name found in $cab" }
        Copy-Item -LiteralPath $source.FullName -Destination (Join-Path $Destination $name) -Force
    }
}
finally {
    Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
}

# BinPlace reads the PDB through mspdb80.dll; use the VC8 copies that wrote it.
foreach ($name in 'mspdb80.dll', 'mspdbcore.dll', 'mspdbsrv.exe', 'msobj80.dll') {
    Copy-Item -LiteralPath (Join-Path $Vc8Bin $name) -Destination $Destination -Force
}
$version = (Get-Item (Join-Path $Destination 'binplace.exe')).VersionInfo.FileVersion
Write-Host "BinPlace ready in ${Destination}: $version"
