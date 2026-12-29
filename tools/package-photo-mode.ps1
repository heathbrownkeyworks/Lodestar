# Validate and pack the optional "Lodestar - Photo Mode Patch" FOMOD archive into build/release/<version>/.
$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$cmakeText = Get-Content (Join-Path $repoRoot "CMakeLists.txt") -Raw
if ($cmakeText -notmatch 'project\(\s*Lodestar\s+VERSION\s+(\d+)\.(\d+)\.(\d+)') {
    throw "Could not parse Lodestar VERSION from CMakeLists.txt"
}
$version = "$($Matches[1]).$($Matches[2]).$($Matches[3])"

$addonRoot = Join-Path $repoRoot "addons\photo-mode"
$infoPath = Join-Path $addonRoot "fomod\info.xml"
$configPath = Join-Path $addonRoot "fomod\ModuleConfig.xml"
if (-not (Test-Path $infoPath)) { throw "Missing $infoPath" }
if (-not (Test-Path $configPath)) { throw "Missing $configPath" }

# Validate XML well-formedness.
[xml]$infoXml = Get-Content -Path $infoPath -Raw -Encoding UTF8
[xml]$configXml = Get-Content -Path $configPath -Raw -Encoding UTF8

# Validate every <file>/<folder> source= path resolves under addons\photo-mode\.
$plugins = @($configXml.SelectNodes("//plugin"))
$sourceNodes = @($configXml.SelectNodes("//file[@source] | //folder[@source]"))
$missing = @()
foreach ($node in $sourceNodes) {
    $srcRel = $node.GetAttribute("source")
    $srcFull = Join-Path $addonRoot $srcRel
    if (-not (Test-Path $srcFull)) {
        $missing += $srcRel
    }
}

Write-Host "Validated FOMOD: $($plugins.Count) choices, $($sourceNodes.Count) source entries, MissingReferences = $($missing.Count)"
if ($missing.Count -gt 0) {
    foreach ($m in $missing) { Write-Host "  MISSING: $m" -ForegroundColor Red }
    throw "FOMOD validation failed with $($missing.Count) missing reference(s)"
}

$sevenZip = Get-Command 7z -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
if (-not $sevenZip) {
    $candidate = "C:\Program Files\7-Zip\7z.exe"
    if (Test-Path $candidate) { $sevenZip = $candidate }
}
if (-not $sevenZip) { throw "7z.exe not found on PATH or in C:\Program Files\7-Zip\7z.exe" }

$releaseDir = Join-Path $repoRoot "build\release\$version"
$stageRoot = Join-Path $releaseDir "stage-photo-mode"
if (Test-Path $stageRoot) { Remove-Item $stageRoot -Recurse -Force }
New-Item -ItemType Directory -Force $stageRoot | Out-Null

# Stage addon payload without mutating repo source files.
Copy-Item (Join-Path $addonRoot "*") $stageRoot -Recurse -Force

# Stamp staged fomod\info.xml <Version> to match CMakeLists.txt VERSION.
$stagedInfoPath = Join-Path $stageRoot "fomod\info.xml"
[xml]$stagedInfoXml = Get-Content -Path $stagedInfoPath -Raw -Encoding UTF8
$stagedInfoXml.fomod.Version = $version
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$writerSettings = New-Object System.Xml.XmlWriterSettings
$writerSettings.Indent = $true
$writerSettings.Encoding = $utf8NoBom
$writer = [System.Xml.XmlWriter]::Create($stagedInfoPath, $writerSettings)
try {
    $stagedInfoXml.Save($writer)
} finally {
    $writer.Dispose()
}

$archivePath = Join-Path $releaseDir "Lodestar - Photo Mode Patch $version.7z"
if (Test-Path $archivePath) { Remove-Item $archivePath -Force }

Push-Location $stageRoot
try {
    & $sevenZip a -t7z -mx=9 $archivePath "*" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "7z failed with exit code $LASTEXITCODE" }
} finally {
    Pop-Location
}

$sizeKb = [math]::Round((Get-Item $archivePath).Length / 1KB, 2)
Write-Host "Packaged $archivePath ($sizeKb KB)"
