param([switch]$PythonOnly)
$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$arguments = @((Join-Path $projectRoot 'editors/slade-ssa/verify.py'))
if (-not $PythonOnly) { $arguments += '--native' }
& python @arguments
if ($LASTEXITCODE -ne 0) { throw 'SLADE SSA checks failed; see analysis/slade-ssa-validation.json.' }
