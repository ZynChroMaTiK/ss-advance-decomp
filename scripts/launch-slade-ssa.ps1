param([string]$Project)
$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$exe = Join-Path $projectRoot 'build/slade-ssa/bin/Release/SLADE-SSA.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw 'Build the editor first with scripts/build-slade-ssa.ps1.' }
$env:SSA_PYTHON = (& python -c 'import sys; print(sys.executable)').Trim()
if ($LASTEXITCODE -ne 0) { throw 'Python 3.10 or newer is required.' }
& $env:SSA_PYTHON (Join-Path $projectRoot 'editors/slade-ssa/package.py') --backend-only
if ($LASTEXITCODE -ne 0) { throw 'SSA editor backend refresh failed; editor was not launched.' }
# Launching the requested editor is an intentional visible interactive window.
if ($Project) { & $exe $Project } else { & $exe }
