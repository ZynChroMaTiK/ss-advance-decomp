param()
$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$lock = Get-Content -LiteralPath (Join-Path $projectRoot 'tools/slade-ssa.lock.json') -Raw | ConvertFrom-Json
$source = Join-Path $projectRoot 'tools/slade-ssa'
if (-not (Test-Path -LiteralPath $source)) {
    & git clone --depth 1 --branch $lock.tag $lock.url $source
    if ($LASTEXITCODE -ne 0) { throw 'SLADE checkout failed.' }
}
$head = & git -C $source rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $head -ne $lock.commit) { throw 'SLADE checkout differs from the pinned commit; no files were reset.' }
$patch = Join-Path $projectRoot $lock.patch
$ErrorActionPreference = 'Continue'
& git -C $source apply --check $patch 2>$null
$canApply = $LASTEXITCODE -eq 0
$ErrorActionPreference = 'Stop'
if ($canApply) {
    & git -C $source apply $patch
    if ($LASTEXITCODE -ne 0) { throw 'SSA source patch failed.' }
} else {
    $ErrorActionPreference = 'Continue'
    & git -C $source apply --reverse --check $patch 2>$null
    $alreadyApplied = $LASTEXITCODE -eq 0
    $ErrorActionPreference = 'Stop'
    if (-not $alreadyApplied) { throw 'Checkout has incompatible edits; no files were reset.' }
}
$overlay = Join-Path $projectRoot $lock.overlay
foreach ($file in Get-ChildItem -LiteralPath $overlay -Recurse -File) {
    $relative = $file.FullName.Substring($overlay.Length + 1)
    $target = Join-Path $source $relative
    if ((Test-Path -LiteralPath $target) -and
        (Get-FileHash -LiteralPath $target).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash) {
        throw "Overlay differs at $relative. Preserve/edit the tracked overlay first; setup will not overwrite it."
    }
    New-Item -ItemType Directory -Path (Split-Path $target) -Force | Out-Null
    Copy-Item -LiteralPath $file.FullName -Destination $target -Force
}
Write-Output "SLADE SSA source ready: $source"
