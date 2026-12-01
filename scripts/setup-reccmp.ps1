<#
.SYNOPSIS
Creates the local Python environment with reccmp and registers the original binaries.

.DESCRIPTION
reccmp is installed from a pinned commit into .venv (Python 3.12, created with uv).
Afterwards reccmp-user.yml is generated from the binaries in original\ whose SHA-256
matches a target in reccmp-project.yml. Run reccmp through scripts\reccmp-run.py,
which applies the compatibility fixes this project needs.
#>
param(
    [string]$Commit = '1644d889419c9609fa428cc00f0954a37ea2ec79',
    [string]$Originals = "$PSScriptRoot\..\original"
)
$ErrorActionPreference = 'Stop'
$project = [IO.Path]::GetFullPath("$PSScriptRoot\..")
$python = Join-Path $project '.venv\Scripts\python.exe'

if (-not (Get-Command uv -ErrorAction SilentlyContinue)) { throw 'uv is required: https://docs.astral.sh/uv/' }
if (-not (Test-Path -LiteralPath $python)) {
    uv venv (Join-Path $project '.venv') --python 3.12
    if ($LASTEXITCODE -ne 0) { throw 'uv venv failed' }
}
uv pip install --python $python "git+https://github.com/isledecomp/reccmp@$Commit"
if ($LASTEXITCODE -ne 0) { throw 'reccmp installation failed' }

& $python (Join-Path $project 'scripts\reccmp-run.py') project -C $project detect --what original --search-path $Originals
if ($LASTEXITCODE -ne 0) { throw 'reccmp-project detect failed' }
