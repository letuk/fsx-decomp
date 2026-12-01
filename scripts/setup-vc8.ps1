<#
.SYNOPSIS
Extracts the Visual C++ 2005 (VC8) toolchain from the Visual Studio 2005 DVD image
without installing it, so that CMake can build with the period compiler on a modern host.

.DESCRIPTION
The script mounts the ISO, performs an administrative extraction of vs_setup.msi into
tools\vs2005 and copies the PDB helper DLLs next to cl.exe and link.exe. The extracted
tree keeps the MSI directory names, so the VC directory is named "Vc7".
#>
param(
    [string]$Iso = "$PSScriptRoot\..\tools\en_vs_2005_pro_dvd.iso",
    [string]$Destination = "$PSScriptRoot\..\tools\vs2005"
)
$ErrorActionPreference = 'Stop'

$Iso = (Resolve-Path -LiteralPath $Iso).Path
$Destination = [IO.Path]::GetFullPath($Destination)
$vsRoot = Join-Path $Destination 'Program Files\Microsoft Visual Studio 8'
$bin = Join-Path $vsRoot 'Vc7\bin'

if (-not (Test-Path -LiteralPath (Join-Path $bin 'cl.exe'))) {
    $image = Get-DiskImage -ImagePath $Iso
    $mountedHere = -not $image.Attached
    if ($mountedHere) { $image = Mount-DiskImage -ImagePath $Iso -PassThru }
    try {
        $drive = ($image | Get-Volume).DriveLetter
        $msi = "${drive}:\vs\vs_setup.msi"
        New-Item -ItemType Directory -Force -Path $Destination | Out-Null
        $log = Join-Path ([IO.Path]::GetTempPath()) 'vs2005-admin-extract.log'
        Write-Host "Extracting $msi to $Destination"
        $process = Start-Process msiexec.exe -Wait -PassThru -ArgumentList @(
            '/a', "`"$msi`"", '/qn', "TARGETDIR=`"$Destination`"", '/L*v', "`"$log`"")
        if ($process.ExitCode -ne 0) { throw "msiexec failed with $($process.ExitCode); see $log" }
    }
    finally {
        if ($mountedHere) { Dismount-DiskImage -ImagePath $Iso | Out-Null }
    }
}

# cl.exe and link.exe load these from their own directory when the IDE folder is not on PATH.
$ide = Join-Path $vsRoot 'Common7\IDE'
foreach ($name in 'mspdb80.dll', 'mspdbcore.dll', 'mspdbsrv.exe', 'msobj80.dll') {
    Copy-Item -LiteralPath (Join-Path $ide $name) -Destination $bin -Force
}

# cl.exe prints its banner on stderr; read it through cmd so PowerShell does not treat it as an error.
$version = cmd /c "`"$(Join-Path $bin 'cl.exe')`" 2>&1" | Select-Object -First 1
Write-Host "VC8 toolchain ready: $version"
