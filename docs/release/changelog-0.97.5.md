# Lodestar 0.97.5 Changelog

**Release date:** 2026-12-29

Bug-fix release addressing 10 confirmed tester issues plus a SkyUI lifecycle parity update for MCM testing.

## Fixes

### RaceMenu
- **MO2 USVFS preset & Sculpt paths (`ISS-0083`, `ISS-0082`, `ISS-0074`):** Fixed preset browsing/loading and Sculpt head NIF importing under Mod Organizer 2's virtual filesystem by switching to lexical relative/normalized paths instead of canonicalizing virtualized paths.
- **Sculpt head import error reporting (`ISS-0073`):** Checked the return value of `ImportHead` so unreadable NIFs display the actual read error instead of misleadingly reporting `"Nothing in this file fits this head"`.
- **Preset race detection & female portraits (`ISS-0075`):** Updated race detection to fall back to face headpart hints and majority vote across headparts when they do not share a single common race. Female characters and presets now display sex-matched female race portraits.

### Floating Quest Markers
- **Stray door icons (`ISS-0076`):** Fixed stray door icons appearing alongside or behind floating quest markers by lazily loading only the active clip (`quest` or `door`), hiding the inactive clip on every update, and re-applying placement/alpha once async Scaleform loading finishes.

### Console & Reference Inspector
- **Inspector action buttons (`ISS-0079`):** Fixed `Resurrect`, `Unlock`, `Summon`, and `Disable`/`Enable` buttons, which previously sent invalid `<RefID>.<cmd>` console syntax. They now select the inspected reference and execute the bare command properly.
- **`prid` / `pickrefbyid` selection sync (`ISS-0080`):** Fixed `prid` and `pickrefbyid` not updating the Inspector selection. Explicit FormIDs now resolve immediately, and the Inspector tracks console reference selection changes across frames.

### World Map & Location Finder
- **Borrowed Jarl's Palace markers (`ISS-0078`):** Fixed non-palace mod and Creation Club locations (such as Hendraheim) that borrow minor-hold castle map marker types from displaying as Jarl's Palace icons. Longhouses now map to Nordic dwelling icons, other borrowed markers map to Home icons, and CoMAP `"palace"` matching is tightened.

### UIExtensions & UILib
- **Timing race & empty menu guard (`ISS-0081`):** Fixed UIExtensions / UILib list, text-entry, and wheel menus occasionally opening blank or leaving the game unpaused due to Papyrus/Scaleform timing races. Lodestar now hooks `*_LoadMenu` and `UILIB_1_*` open events early, harvests early `_linearChildren` entries, pauses the game while the menu is open, and falls back to the native menu instead of displaying an empty list if entries never arrive.

## Changed (Retest Requested)

### MCM Lifecycle Parity (`ISS-0077`)
- Updated `SKI_ConfigBase.OpenConfig()` (`SKI_ConfigBase.pex` / `.psc`) to call `OnConfigOpen()` before `SetPage("", -1)` to match SkyUI's page-open lifecycle for mods that initialize page state in `OnConfigOpen()`.
- `ISS-0077` remains open pending re-test on `0.97.5`.

## Package Notes
- Target archive: `Lodestar 0.97.5.7z` (beta builds `< 1.0.0` bundle `SKSE\Plugins\Lodestar.pdb` in the main archive for Crash Logger SSE stack resolution).
- Ships `Scripts\SKI_ConfigBase.pex` alongside dual Papyrus source layout (`Scripts\Source\SKI_ConfigBase.psc` and `Source\Scripts\SKI_ConfigBase.psc`).
- User-owned files (`Lodestar.User.json`, `MCM Memory\exclusions.ini`) are excluded from release archives so they survive upgrades.
- Do not modify `SkyUI_SE.esp` or `MCMHelper.esp` load requirements; both light stand-in plugins must remain enabled.

## Verification Status
- **Automated C++ unit tests:** Passed (`LodestarTests.exe` — 634 test cases, 7,022 assertions).
- **Papyrus compilation:** Passed (`SKI_ConfigBase.psc` → `SKI_ConfigBase.pex`, 0 errors, 0 warnings).
- **Web view builds:** Passed (`npm run build`, `@lodestar/map`, `@lodestar/compass`).
- **Release DLL version:** `0.97.5` (`C:\b\lodestar\Lodestar.dll`).
- **Release archive signing & packing:** Passed (`Lodestar 0.97.5.7z`, 48.24 MB, bundled `Lodestar.pdb`; all 4 DLLs signed via Azure Artifact Signing and verified `Valid` with `signtool verify /pa`, subject `CN=Heath Brown, O=Heath Brown, L=Peoria, S=az, C=US`).
- **In-game & controller runtime verification:** **`NOT RUN`** (pending tester / in-game verification on `0.97.5`).

## Reporting Issues
Submit bugs, logs (`Lodestar.log`, `Magelight.log`), and screenshots at [coldsunscreations.com](https://www.coldsunscreations.com).
