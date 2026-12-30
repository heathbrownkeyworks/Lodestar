# Lodestar 0.98.0 Changelog

**Release date:** 2026-12-30

Beta bug-fix release addressing crash, console input, save listing, MCM localization/keymap, RaceMenu camera, Magic menu fallback, and startup compatibility checks.

## Fixes

### Loading Screen
- **Fresh-save CTD (`ISS-0084`):** Fixed a crash in `RE::Actor::GetGoldAmount` on fresh saves or uninitialized actor processes by reading gold safely via `TESContainer` and `GetInventoryChanges(true)`, guarding `currentProcess`, and skipping `Read()` on `kNewGame`.

### Level Up
- **Level display off-by-one (`ISS-0093`):** Fixed the displayed level being one too high by reading `player->GetLevel()` directly instead of adding `1`.

### Console & Reference Inspector
- **Click-through reference picking (`ISS-0088`, `ISS-0095`):** Fixed mouse clicks on console UI panels leaking through to Skyrim's 3D reference picker (`MouseGuard`, `ClickHandler::ProcessButton` alongside `CanProcess`, reverting external drift in `ConsoleTick::OnFrame()`, backdrop target check with `stopPropagation`, explicit `z-index`, and flattened `calc()`).
- **`bat` selection handling:** Recognized `bat` as a selection-aware command in the console model.

### Saves & Main Menu
- **All Saves empty list (`ISS-0097`):** Fixed "All Saves" showing 0 entries when saves use character ID `00000000` by tracking `Named::hasCharacter`, forwarding the movie's `$ShowAllSave` row in `PickAll()`, and retrying with `0xFFFFFFFF` in `OnBatch()`.

### MCM & Key Mapping
- **MCM JSON localization (`ISS-0091`):** Fixed localized `$` string resolution for mods such as DBReV via `TranslateViaJournalMenu()` (using `GetStateAddRef<RE::GFxTranslator>` with fall-through when untranslated).
- **ISO & special keyboard scan codes (`ISS-0077`):** Added `IntlBackslash` (`0x56`, ISO `< > |` key) plus 9 additional missing DirectInput scan codes (`IntlRo`, `IntlYen`, `NumpadEqual`, `NumpadComma`, `PrintScreen`, `Pause`, `MetaLeft`, `MetaRight`, `ContextMenu`) to `KeyNames.cpp` and added readable KeyCap labels in MCM.

### RaceMenu
- **RMB turn flicker (`ISS-0087`):** Fixed character rotation flicker while turning with RMB by applying heading directly via `player->SetAngle(...)` instead of fighting the engine per frame in `AdvanceMovie`.

### Magic Menu
- **Active effect row fallback (`ISS-0096`):** Added defensive `MagicRules::ResolveRow()` fallback to the Scaleform entry object's `filterFlag` and `text` (plus `cardName` for active effects) when `MagicItemData` fields are missing, without exposing hidden abilities.

### Startup Compatibility Checker & Docs
- **Loose SkyUI SWF & moreHUD Inventory checks (`ISS-0092`):** Added an error check for leftover loose SkyUI menu SWFs (`inventorymenu.swf`, `magicmenu.swf`, `containermenu.swf`, `bartermenu.swf`, `giftmenu.swf`) with MO2 Data-tab cleanup guidance, added a warning check for `AHZmoreHUDInventory.dll`, and updated the Nexus description compatibility list.

## Package Notes
- Target archive: `Lodestar 0.98.0.7z` (beta builds `< 1.0.0` bundle `SKSE\Plugins\Lodestar.pdb` in the main archive for Crash Logger SSE stack resolution).
- Includes `LICENSE`, `LICENSING.md`, `EXCEPTIONS.md`, `THIRD_PARTY_NOTICES.txt`, and `licenses\LodestarAPI-MIT.txt`.
- Ships compiled `.pex` scripts alongside dual Papyrus source layout (`Scripts\Source\` and `Source\Scripts\`).
- User-owned files (`Lodestar.User.json`, `MCM Memory\exclusions.ini`) are excluded from release archives so they survive upgrades.
- Both light stand-in plugins (`SkyUI_SE.esp` and `MCMHelper.esp`) must remain enabled.

## Verification Status
- **Automated C++ unit tests:** Passed (`LodestarTests.exe` — 641 test cases, 7,092 assertions).
- **Web view builds:** Passed (`npm run build` in `web/`).
- **Release DLL version:** `0.98.0` (`C:\b\lodestar\Lodestar.dll`).
- **Release archive signing & packing:** Passed (`Lodestar 0.98.0.7z`, 48.25 MB, bundled `Lodestar.pdb`; all 4 DLLs signed via Azure Artifact Signing and verified `Valid` with `signtool verify /pa`, subject `CN=Heath Brown, O=Heath Brown, L=Peoria, S=az, C=US`).
- **In-game & controller runtime verification:** **`NOT RUN`** (pending tester / in-game verification on `0.98.0`).

## Reporting Issues
Submit bugs, logs (`Lodestar.log`, `Magelight.log`), and screenshots at [coldsunscreations.com](https://www.coldsunscreations.com).
