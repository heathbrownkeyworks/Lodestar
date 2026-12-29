# Copy the built plugin into the MO2 mod folder. Run with the game closed.
# The mod replaces SkyUI's scripts and plugin and MCM Helper (docs/design/03-mcm-replacement.md), so it is off in any
# profile that keeps SkyUI on (Nordic Souls - ENB, kept for comparison). MO2's order cannot protect SkyUI there:
# SkyUI's and MCM Helper's scripts are in BSAs, and Lodestar's loose scripts beat them in any order.
param(
    [string]$BuildDir = $(if ($env:LODESTAR_BUILD_DIR) { $env:LODESTAR_BUILD_DIR } else { "C:\b\lodestar" }),
    [string]$ModDir = "D:\Nordic Souls\mods\Lodestar"
)

$ErrorActionPreference = "Stop"

if (Get-Process SkyrimSE, SkyrimVR -ErrorAction SilentlyContinue) {
    Write-Host "Skyrim is running: close it before deploying" -ForegroundColor Red
    exit 1
}

$dll = Join-Path $BuildDir "Lodestar.dll"
if (-not (Test-Path $dll)) { Write-Host "$dll not found: run build.ps1 first" -ForegroundColor Red; exit 1 }

$plugins = Join-Path $ModDir "SKSE\Plugins"
New-Item -ItemType Directory -Force $plugins | Out-Null
Copy-Item $dll $plugins -Force
$pdb = Join-Path $BuildDir "Lodestar.pdb"
if (Test-Path $pdb) { Copy-Item $pdb $plugins -Force }

# FlatMapMarkersSSE.dll by name only (src/standin/FlatMapMarkers.cpp), loaded by Lodestar from SKSE\Plugins\Lodestar
# so Community Shaders keeps its post-processing off the paper map. Not in SKSE\Plugins itself: SKSE would load it.
$standIn = Join-Path $BuildDir "FlatMapMarkersSSE.dll"
if (Test-Path $standIn) {
    New-Item -ItemType Directory -Force (Join-Path $plugins "Lodestar") | Out-Null
    Copy-Item $standIn (Join-Path $plugins "Lodestar") -Force
} else {
    Write-Host "$standIn not found: under Community Shaders the paper map may wash out" -ForegroundColor Yellow
}

# TrueHUD.dll stand-in (src/standin/TrueHudStandIn.cpp), loaded by Lodestar from SKSE\Plugins\Lodestar when the
# real TrueHUD.dll is absent so combat mods can call TRUEHUD_API::RequestPluginAPI().
$trueHudStandIn = Join-Path $BuildDir "TrueHUD.dll"
if (Test-Path $trueHudStandIn) {
    New-Item -ItemType Directory -Force (Join-Path $plugins "Lodestar") | Out-Null
    Copy-Item $trueHudStandIn (Join-Path $plugins "Lodestar") -Force
} else {
    Write-Host "$trueHudStandIn not found: TrueHUD API compatibility will be unavailable" -ForegroundColor Yellow
}

# SkyrimScripting.MessageBox.dll stand-in (src/standin/SkyMessageStandIn.cpp), placed in SKSE\Plugins so mods
# checking FileExists(), SKSE.GetPluginVersion(), or GetModuleHandle() detect SkyMessage support.
$skyMessageStandIn = Join-Path $BuildDir "SkyrimScripting.MessageBox.dll"
if (Test-Path $skyMessageStandIn) {
    Copy-Item $skyMessageStandIn $plugins -Force
} else {
    Write-Host "$skyMessageStandIn not found: SkyrimScripting.MessageBox.dll stand-in will not be deployed" -ForegroundColor Yellow
}

# The starter settings file, only where there is none: the one in the mod folder is the player's own.
$settings = Join-Path $plugins "Lodestar.json"
if (-not (Test-Path $settings)) { Copy-Item (Join-Path $PSScriptRoot "..\data\SKSE\Plugins\Lodestar.json") $settings }

# The widget skins (docs/contracts/widgets.md). Lodestar's own are replaced; a skin someone added beside them stays.
$skins = Join-Path $PSScriptRoot "..\data\SKSE\Plugins\Lodestar\Widgets"
$skinsOut = Join-Path $plugins "Lodestar\Widgets"
New-Item -ItemType Directory -Force $skinsOut | Out-Null
Copy-Item (Join-Path $skins "*.json") $skinsOut -Force

# MCM Memory exclusions: shipped defaults always update; user exclusions.ini is copied only when absent.
$mcmMem = Join-Path $PSScriptRoot "..\data\SKSE\Plugins\Lodestar\MCM Memory"
$mcmMemOut = Join-Path $plugins "Lodestar\MCM Memory"
New-Item -ItemType Directory -Force $mcmMemOut | Out-Null
Copy-Item (Join-Path $mcmMem "default-exclusions.ini") $mcmMemOut -Force
$userExclusions = Join-Path $mcmMemOut "exclusions.ini"
if (-not (Test-Path $userExclusions)) { Copy-Item (Join-Path $mcmMem "exclusions.ini") $userExclusions }

# The pages: shared tokens and fonts, and the views built by `npm run build` in web\.
$pages = Join-Path $PSScriptRoot "..\data\Magelight\Lodestar"
if (-not (Test-Path (Join-Path $pages "views"))) { Write-Host "No built views: run 'npm run build' in web\ first" -ForegroundColor Red; exit 1 }
$pagesOut = Join-Path $ModDir "Magelight\Lodestar"
if (Test-Path $pagesOut) { Remove-Item $pagesOut -Recurse -Force }
New-Item -ItemType Directory -Force (Split-Path $pagesOut) | Out-Null
Copy-Item $pages $pagesOut -Recurse

# The map markers' icons, which the game's map movie loads from beside itself (tools/icons/dds.py),
# Lodestar's own cursormenu.swf matching Magelight's arrowhead cursor on native-cursor screens like Map (tools/cursor/build_cursormenu.py),
# and Lodestar's Celestial Astrolabe loadwaitspinner.swf (tools/spinner/build_loadwaitspinner.py).
$markers = Join-Path $PSScriptRoot "..\data\Interface\Lodestar"
$markersOut = Join-Path $ModDir "Interface\Lodestar"
if (Test-Path $markersOut) { Remove-Item $markersOut -Recurse -Force }
New-Item -ItemType Directory -Force (Split-Path $markersOut) | Out-Null
Copy-Item $markers $markersOut -Recurse
$cursorSwf = Join-Path $PSScriptRoot "..\data\Interface\cursormenu.swf"
if (Test-Path $cursorSwf) {
    Copy-Item $cursorSwf (Join-Path $ModDir "Interface\cursormenu.swf") -Force
}
$spinnerSwf = Join-Path $PSScriptRoot "..\data\Interface\loadwaitspinner.swf"
if (Test-Path $spinnerSwf) {
    Copy-Item $spinnerSwf (Join-Path $ModDir "Interface\loadwaitspinner.swf") -Force
}
$buttonArtSwf = Join-Path $PSScriptRoot "..\data\Interface\skyui\buttonart.swf"
if (Test-Path $buttonArtSwf) {
    $skyuiOut = Join-Path $ModDir "Interface\skyui"
    New-Item -ItemType Directory -Force $skyuiOut | Out-Null
    Copy-Item $buttonArtSwf (Join-Path $skyuiOut "buttonart.swf") -Force
}

# The main menu's scene: the logo meshes' plane and its wallpaper, at the paths main menu replacers use.
foreach ($part in "meshes\interface\logo", "textures\interface\objects") {
    $out = Join-Path $ModDir $part
    New-Item -ItemType Directory -Force $out | Out-Null
    Copy-Item (Join-Path $PSScriptRoot "..\data\$part\*") $out -Force
}

# The mod configuration menu's side of SkyUI and MCM Helper:
#   Scripts\       Lodestar's SKI_ConfigBase, SKI_ConfigManager, SKI_QuestBase, SKI_PlayerLoadGameAlias,
#                  SKI_QF_ConfigManagerInstance, MCM_ConfigBase and MCM (and their sources, for mod authors), and
#                  SKI_WidgetBase and SKI_WidgetManager, so the widget scripts in a save made with SkyUI link
#   SkyUI_SE.esp   the stand-in: SkyUI's config manager quest only
#   Interface\Translations\MCMHelper_<language>.txt   SkyUI's words that mods pass as "$" keys, loaded with
#                  MCMHelper.esp so a SkyUI reskin's own SkyUI_SE_<language>.txt still loads beside them
#                  (tools/skyui-standin/translations.py)
#   MCMHelper.esp  Lodestar's own empty plugin of that name (light, no masters): TK Dodge RE Addon has it as a master
$data = Join-Path $PSScriptRoot "..\data"
$scripts = "SKI_ConfigBase", "SKI_ConfigManager", "SKI_QuestBase", "SKI_PlayerLoadGameAlias", "SKI_QF_ConfigManagerInstance", "MCM_ConfigBase", "MCM", "SKI_WidgetBase", "SKI_WidgetManager", "SkyMessage"
New-Item -ItemType Directory -Force (Join-Path $ModDir "Scripts\Source") | Out-Null
foreach ($script in $scripts) {
    Copy-Item (Join-Path $data "Scripts\$script.pex") (Join-Path $ModDir "Scripts") -Force
    Copy-Item (Join-Path $data "Source\Scripts\$script.psc") (Join-Path $ModDir "Scripts\Source") -Force
}
Copy-Item (Join-Path $data "SkyUI_SE.esp") $ModDir -Force
$translations = Join-Path $ModDir "Interface\Translations"
New-Item -ItemType Directory -Force $translations | Out-Null
# Lodestar once shipped them as SkyUI_SE_<language>.txt, which hid the reskins' files: those go.
Remove-Item (Join-Path $translations "SkyUI_SE_*.txt*") -Force -ErrorAction SilentlyContinue
Copy-Item (Join-Path $data "Interface\Translations\MCMHelper_*.txt") $translations -Force
Copy-Item (Join-Path $data "MCMHelper.esp") $ModDir -Force

Write-Host "Deployed Lodestar $((Get-Item $dll).VersionInfo.FileVersion) to $plugins"
