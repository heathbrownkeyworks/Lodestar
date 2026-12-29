# Configure and build Lodestar.dll with Ninja and MSVC.
# Output: C:\b\lodestar (a short path keeps vcpkg's build trees under MAX_PATH); LODESTAR_BUILD_DIR moves it.
param([string]$Config = "Release")

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$buildDir = if ($env:LODESTAR_BUILD_DIR) { $env:LODESTAR_BUILD_DIR } else { "C:\b\lodestar" }

# Visual Studio: vswhere, then the install folders it can miss.
$vsPath = $null
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
}
if (-not $vsPath) {
    $roots = "${env:ProgramFiles}\Microsoft Visual Studio", "${env:ProgramFiles(x86)}\Microsoft Visual Studio"
    $vsPath = Get-ChildItem $roots -Directory -ErrorAction SilentlyContinue |
        ForEach-Object { Get-ChildItem $_.FullName -Directory -ErrorAction SilentlyContinue } |
        Where-Object { Test-Path (Join-Path $_.FullName "VC\Auxiliary\Build\vcvars64.bat") } |
        Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $vsPath) { Write-Host "No Visual Studio C++ toolchain found" -ForegroundColor Red; exit 1 }
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"

# vcvars points VCPKG_ROOT at the copy bundled with Visual Studio, which cannot run a manifest build: keep the caller's.
$vcpkgRoot = if ($env:VCPKG_ROOT) { $env:VCPKG_ROOT } else { "C:\vcpkg" }
cmd /c "`"$vcvars`" >nul 2>&1 && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}
$env:VCPKG_ROOT = $vcpkgRoot
$toolchain = Join-Path $vcpkgRoot "scripts\buildsystems\vcpkg.cmake"
if (-not (Test-Path $toolchain)) { Write-Host "vcpkg not found at $vcpkgRoot (set VCPKG_ROOT)" -ForegroundColor Red; exit 1 }

$ninja = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if (-not (Test-Path $ninja)) {
    $cmd = Get-Command ninja -ErrorAction SilentlyContinue
    if (-not $cmd) { Write-Host "ninja.exe not found (winget install Ninja-build.Ninja)" -ForegroundColor Red; exit 1 }
    $ninja = $cmd.Source
}

Write-Host "Visual Studio: $vsPath"
Write-Host "vcpkg:         $vcpkgRoot"
Write-Host "Build dir:     $buildDir"

& cmake -S $root -B $buildDir -G Ninja "-DCMAKE_BUILD_TYPE=$Config" "-DCMAKE_MAKE_PROGRAM=$ninja" `
    "-DCMAKE_TOOLCHAIN_FILE=$toolchain" "-DVCPKG_TARGET_TRIPLET=x64-windows-static"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& cmake --build $buildDir
exit $LASTEXITCODE
