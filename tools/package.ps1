# Stage and pack a release archive of Lodestar into build/release/<version>/.
# Beta builds (< 1.0.0) bundle SKSE\Plugins\Lodestar.pdb in the main archive for Crash Logger SSE stack resolution.
# Starting at 1.0.0, Lodestar.pdb splits into a separate optional archive unless -IncludePdb is passed.
param(
    [string]$BuildDir = $(if ($env:LODESTAR_BUILD_DIR) { $env:LODESTAR_BUILD_DIR } else { "C:\b\lodestar" }),
    [switch]$IncludePdb,
    [switch]$NoPdb,
    [switch]$SkipSign
)

$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$cmakeText = Get-Content (Join-Path $repoRoot "CMakeLists.txt") -Raw
if ($cmakeText -notmatch 'project\(\s*Lodestar\s+VERSION\s+(\d+)\.(\d+)\.(\d+)') {
    throw "Could not parse Lodestar VERSION from CMakeLists.txt"
}
$major = [int]$Matches[1]
$minor = [int]$Matches[2]
$patch = [int]$Matches[3]
$version = "$major.$minor.$patch"

$bundlePdbInMain = if ($NoPdb) { $false } elseif ($IncludePdb) { $true } else { $major -lt 1 }

$dll = Join-Path $BuildDir "Lodestar.dll"
$pdb = Join-Path $BuildDir "Lodestar.pdb"
$standIn = Join-Path $BuildDir "FlatMapMarkersSSE.dll"
$trueHudStandIn = Join-Path $BuildDir "TrueHUD.dll"
$skyMessageStandIn = Join-Path $BuildDir "SkyrimScripting.MessageBox.dll"
if (-not (Test-Path $dll)) { throw "$dll not found: run build.ps1 first" }
if (-not (Test-Path $pdb)) { throw "$pdb not found: Release builds must emit full PDB symbols (/Zi + /DEBUG:FULL)" }
if (-not (Test-Path $standIn)) { throw "$standIn not found: run build.ps1 first" }
if (-not (Test-Path $trueHudStandIn)) { throw "$trueHudStandIn not found: run build.ps1 first" }
if (-not (Test-Path $skyMessageStandIn)) { throw "$skyMessageStandIn not found: run build.ps1 first" }

$dllVersion = (Get-Item $dll).VersionInfo.FileVersion
if ($dllVersion -ne $version) {
    throw "Lodestar.dll FileVersion ($dllVersion) does not match CMakeLists.txt VERSION ($version): run build.ps1 first"
}

$data = Join-Path $repoRoot "data"
$pages = Join-Path $data "Magelight\Lodestar"
if (-not (Test-Path (Join-Path $pages "views"))) {
    throw "No built views in $pages\views: run 'npm run build' in web\ first"
}

$sevenZip = Get-Command 7z -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
if (-not $sevenZip) {
    $candidate = "C:\Program Files\7-Zip\7z.exe"
    if (Test-Path $candidate) { $sevenZip = $candidate }
}
if (-not $sevenZip) { throw "7z.exe not found on PATH or in C:\Program Files\7-Zip\7z.exe" }

$releaseDir = Join-Path $repoRoot "build\release\$version"
$stageRoot = Join-Path $releaseDir "stage\Lodestar"
if (Test-Path $stageRoot) { Remove-Item $stageRoot -Recurse -Force }
New-Item -ItemType Directory -Force $stageRoot | Out-Null

# SKSE plugin binaries, PDB (beta main archive), default settings, widget skins, and default MCM exclusions.
# User-owned files (Lodestar.User.json, MCM Memory\exclusions.ini) are never packaged so they survive upgrades.
$pluginsOut = Join-Path $stageRoot "SKSE\Plugins"
$lodestarSubOut = Join-Path $pluginsOut "Lodestar"
$widgetsOut = Join-Path $lodestarSubOut "Widgets"
$mcmMemOut = Join-Path $lodestarSubOut "MCM Memory"
New-Item -ItemType Directory -Force $widgetsOut | Out-Null
New-Item -ItemType Directory -Force $mcmMemOut | Out-Null

Copy-Item $dll $pluginsOut -Force
if ($bundlePdbInMain) {
    Copy-Item $pdb $pluginsOut -Force
}
Copy-Item $standIn $lodestarSubOut -Force
Copy-Item $trueHudStandIn $lodestarSubOut -Force
Copy-Item $skyMessageStandIn $pluginsOut -Force

if (-not $SkipSign) {
    $signScript = Join-Path $PSScriptRoot "signing\sign.ps1"
    $signtool = "C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\signtool.exe"
    if (-not (Test-Path $signScript)) { throw "Missing signing script: $signScript" }
    if (-not (Test-Path $signtool)) { throw "Missing signtool.exe: $signtool" }

    $toSign = @(
        (Join-Path $pluginsOut "Lodestar.dll"),
        (Join-Path $pluginsOut "SkyrimScripting.MessageBox.dll"),
        (Join-Path $lodestarSubOut "FlatMapMarkersSSE.dll"),
        (Join-Path $lodestarSubOut "TrueHUD.dll")
    )
    foreach ($bin in $toSign) {
        Write-Host "Signing $bin ..."
        & powershell -NoProfile -ExecutionPolicy Bypass -File $signScript $bin
        if ($LASTEXITCODE -ne 0) { throw "Code signing failed for $bin (exit $LASTEXITCODE)" }

        & $signtool verify /pa $bin
        if ($LASTEXITCODE -ne 0) { throw "signtool verify /pa failed for $bin (exit $LASTEXITCODE)" }

        $sig = Get-AuthenticodeSignature $bin
        if ($sig.Status -ne "Valid") {
            throw "Authenticode status for $bin is '$($sig.Status)' (expected 'Valid')"
        }
        $subject = $sig.SignerCertificate.Subject
        if ($subject -match "STREET|PostalCode") {
            throw "Certificate subject for $bin unexpectedly includes STREET/PostalCode: $subject"
        }
        Write-Host "Verified $bin ($($sig.Status)): $subject"
    }
}
Copy-Item (Join-Path $data "SKSE\Plugins\Lodestar.json") $pluginsOut -Force
Copy-Item (Join-Path $data "SKSE\Plugins\Lodestar\Widgets\*.json") $widgetsOut -Force
Copy-Item (Join-Path $data "SKSE\Plugins\Lodestar\MCM Memory\default-exclusions.ini") $mcmMemOut -Force

# Magelight web views & shared assets.
$pagesOut = Join-Path $stageRoot "Magelight\Lodestar"
New-Item -ItemType Directory -Force (Split-Path $pagesOut) | Out-Null
Copy-Item $pages $pagesOut -Recurse

# Interface markers, map assets, translations, cursor, and loading spinner.
$interfaceOut = Join-Path $stageRoot "Interface"
New-Item -ItemType Directory -Force (Join-Path $interfaceOut "Translations") | Out-Null
Copy-Item (Join-Path $data "Interface\Lodestar") (Join-Path $interfaceOut "Lodestar") -Recurse
$cursorSwf = Join-Path $data "Interface\cursormenu.swf"
if (Test-Path $cursorSwf) {
    Copy-Item $cursorSwf $interfaceOut -Force
}
$spinnerSwf = Join-Path $data "Interface\loadwaitspinner.swf"
if (Test-Path $spinnerSwf) {
    Copy-Item $spinnerSwf $interfaceOut -Force
}
$buttonArtSwf = Join-Path $data "Interface\skyui\buttonart.swf"
if (Test-Path $buttonArtSwf) {
    $skyuiOut = Join-Path $interfaceOut "skyui"
    New-Item -ItemType Directory -Force $skyuiOut | Out-Null
    Copy-Item $buttonArtSwf $skyuiOut -Force
}
Copy-Item (Join-Path $data "Interface\Translations\MCMHelper_*.txt") (Join-Path $interfaceOut "Translations") -Force

# Main menu logo mesh & wallpaper.
foreach ($part in "meshes\interface\logo", "textures\interface\objects") {
    $out = Join-Path $stageRoot $part
    New-Item -ItemType Directory -Force $out | Out-Null
    Copy-Item (Join-Path $data "$part\*") $out -Force
}

# SkyUI / MCM Helper stand-in scripts (both compiled .pex and .psc in Scripts\Source + Source\Scripts) and ESPs.
$scripts = "SKI_ConfigBase", "SKI_ConfigManager", "SKI_QuestBase", "SKI_PlayerLoadGameAlias",
           "SKI_QF_ConfigManagerInstance", "MCM_ConfigBase", "MCM", "SKI_WidgetBase", "SKI_WidgetManager",
           "SkyMessage"
New-Item -ItemType Directory -Force (Join-Path $stageRoot "Scripts\Source") | Out-Null
New-Item -ItemType Directory -Force (Join-Path $stageRoot "Source\Scripts") | Out-Null
foreach ($script in $scripts) {
    Copy-Item (Join-Path $data "Scripts\$script.pex") (Join-Path $stageRoot "Scripts") -Force
    Copy-Item (Join-Path $data "Source\Scripts\$script.psc") (Join-Path $stageRoot "Scripts\Source") -Force
    Copy-Item (Join-Path $data "Source\Scripts\$script.psc") (Join-Path $stageRoot "Source\Scripts") -Force
}
Copy-Item (Join-Path $data "SkyUI_SE.esp") $stageRoot -Force
Copy-Item (Join-Path $data "MCMHelper.esp") $stageRoot -Force

# License bundle (GPL-3.0-or-later, modding/linking exceptions, MIT public header exception, and third-party notices).
foreach ($doc in "LICENSE", "LICENSING.md", "EXCEPTIONS.md", "THIRD_PARTY_NOTICES.txt") {
    $src = Join-Path $repoRoot $doc
    if (Test-Path $src) {
        Copy-Item $src $stageRoot -Force
    }
}
$rootNotices = Join-Path $repoRoot "THIRD_PARTY_NOTICES.txt"
$fallbackNotices = Join-Path $repoRoot "docs\release\THIRD_PARTY_NOTICES.txt"
if (-not (Test-Path $rootNotices) -and (Test-Path $fallbackNotices)) {
    Copy-Item $fallbackNotices $stageRoot -Force
}
$licensesDir = Join-Path $repoRoot "licenses"
if (Test-Path $licensesDir) {
    Copy-Item $licensesDir (Join-Path $stageRoot "licenses") -Recurse -Force
}

$archivePath = Join-Path $releaseDir "Lodestar $version.7z"
if (Test-Path $archivePath) { Remove-Item $archivePath -Force }

Push-Location $stageRoot
try {
    & $sevenZip a -t7z -mx=9 $archivePath "*" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "7z failed with exit code $LASTEXITCODE" }
} finally {
    Pop-Location
}

$archiveMb = [math]::Round((Get-Item $archivePath).Length / 1MB, 2)
Write-Host "Packaged $archivePath ($archiveMb MB) [PDB in main archive: $bundlePdbInMain]"

if (-not $bundlePdbInMain) {
    $pdbStage = Join-Path $releaseDir "stage-pdb\SKSE\Plugins"
    if (Test-Path (Join-Path $releaseDir "stage-pdb")) { Remove-Item (Join-Path $releaseDir "stage-pdb") -Recurse -Force }
    New-Item -ItemType Directory -Force $pdbStage | Out-Null
    Copy-Item $pdb $pdbStage -Force
    $pdbArchive = Join-Path $releaseDir "Lodestar $version - Debug Symbols (PDB).7z"
    if (Test-Path $pdbArchive) { Remove-Item $pdbArchive -Force }
    Push-Location (Join-Path $releaseDir "stage-pdb")
    try {
        & $sevenZip a -t7z -mx=9 $pdbArchive "*" | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "7z PDB archive failed with exit code $LASTEXITCODE" }
    } finally {
        Pop-Location
    }
    $pdbMb = [math]::Round((Get-Item $pdbArchive).Length / 1MB, 2)
    Write-Host "Packaged optional symbols $pdbArchive ($pdbMb MB)"
}
