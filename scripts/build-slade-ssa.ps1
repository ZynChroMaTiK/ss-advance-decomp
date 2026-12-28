param([switch]$SkipDependencies, [int]$Jobs = 4)
$ErrorActionPreference = 'Stop'
function Invoke-LoggedNative([string]$File, [string[]]$Arguments, [string]$Log) {
    # Windows PowerShell treats redirected stderr warnings as ErrorRecords.
    # Judge native commands by their exit code while retaining the complete log.
    $ErrorActionPreference = 'Continue'
    & $File @Arguments *> $Log
    return $LASTEXITCODE
}
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
& (Join-Path $PSScriptRoot 'setup-slade-ssa.ps1')
$source = Join-Path $projectRoot 'tools/slade-ssa'
$build = Join-Path $projectRoot 'build/slade-ssa-windows'
$vcpkgRoot = Join-Path $projectRoot 'tools/slade-vcpkg'
$lock = Get-Content -LiteralPath (Join-Path $projectRoot 'tools/slade-ssa.lock.json') -Raw | ConvertFrom-Json
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vsRoot = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsRoot) { throw 'Visual Studio C++ Build Tools are required.' }
$cmakeDir = Join-Path $vsRoot 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin'
$cmake = Join-Path $cmakeDir 'cmake.exe'
$env:PATH = $cmakeDir + ';' + (Join-Path $vsRoot 'Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja') + ';' + $env:PATH
$localPwsh = Join-Path $projectRoot 'build/slade-pwsh'
if (Test-Path -LiteralPath (Join-Path $localPwsh 'pwsh.exe')) { $env:PATH = $localPwsh + ';' + $env:PATH }
if (-not (Test-Path -LiteralPath $vcpkgRoot)) {
    & git clone $lock.vcpkg_url $vcpkgRoot
    if ($LASTEXITCODE -ne 0) { throw 'vcpkg checkout failed.' }
    & git -C $vcpkgRoot checkout --detach $lock.vcpkg_commit
    if ($LASTEXITCODE -ne 0) { throw 'vcpkg version selection failed.' }
}
if ((& git -C $vcpkgRoot rev-parse HEAD) -ne $lock.vcpkg_commit) { throw 'vcpkg must match tools/slade-ssa.lock.json.' }
New-Item -ItemType Directory -Path $build -Force | Out-Null
if (-not $SkipDependencies) {
    if (-not (Test-Path -LiteralPath (Join-Path $vcpkgRoot 'vcpkg.exe'))) {
        & (Join-Path $vcpkgRoot 'bootstrap-vcpkg.bat') -disableMetrics
        if ($LASTEXITCODE -ne 0) { throw 'vcpkg bootstrap failed.' }
    }
    $code = Invoke-LoggedNative (Join-Path $vcpkgRoot 'vcpkg.exe') @('install', 'wxwidgets:x64-windows-static', 'sfml[core,audio,network,window]:x64-windows-static', 'ftgl:x64-windows-static', 'mpg123:x64-windows-static', 'libwebp:x64-windows-static', 'lua:x64-windows-static', '--disable-metrics') (Join-Path $build 'dependencies.log')
    if ($code -ne 0) { Get-Content (Join-Path $build 'dependencies.log') -Tail 25; throw 'SLADE dependencies failed.' }
}
# SFML's legacy FindFLAC/FindVorbis modules expose a single library path.
# Pin those to Release so the Release executable never mixes /MT and /MTd CRTs.
$releaseLib = Join-Path $vcpkgRoot 'installed/x64-windows-static/lib'
$audioLibraries = @("-DFLAC_LIBRARY=$releaseLib/FLAC.lib", "-DOGG_LIBRARY=$releaseLib/ogg.lib",
    "-DVORBIS_LIBRARY=$releaseLib/vorbis.lib", "-DVORBISENC_LIBRARY=$releaseLib/vorbisenc.lib",
    "-DVORBISFILE_LIBRARY=$releaseLib/vorbisfile.lib")
$configureArgs = @('-S', $source, '-B', $build, '-G', 'Visual Studio 17 2022', '-A', 'x64', "-DCMAKE_TOOLCHAIN_FILE=$vcpkgRoot/scripts/buildsystems/vcpkg.cmake", '-DVCPKG_TARGET_TRIPLET=x64-windows-static', '-DVCPKG_MANIFEST_MODE=OFF', '-DNO_WEBVIEW=ON', '-DNO_FLUIDSYNTH=ON', '-DBUILD_PK3=OFF', '-DSLADE_EXE_NAME=SLADE-SSA', '-DSLADE_EXE_DIR=../../build/slade-ssa/bin') + $audioLibraries
$code = Invoke-LoggedNative $cmake $configureArgs (Join-Path $build 'configure.log')
if ($code -ne 0) { Get-Content (Join-Path $build 'configure.log') -Tail 35; throw 'SLADE SSA configuration failed.' }
$code = Invoke-LoggedNative $cmake @('--build', $build, '--config', 'Release', '--parallel', "$Jobs") (Join-Path $build 'compile.log')
if ($code -ne 0) { Get-Content (Join-Path $build 'compile.log') -Tail 45; throw 'SLADE SSA build failed.' }
& python (Join-Path $projectRoot 'editors/slade-ssa/package.py')
if ($LASTEXITCODE -ne 0) { throw 'SLADE SSA resource packaging failed.' }
Write-Output 'Built build/slade-ssa/bin/Release/SLADE-SSA.exe'
