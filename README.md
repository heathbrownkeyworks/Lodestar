# Lodestar

A complete, modern user interface overhaul for Skyrim Special Edition and Anniversary Edition, built on [Magelight UI](https://www.nexusmods.com/skyrimspecialedition/mods/193303).

- **Current version:** `0.97.5` (Beta)
- **Download & docs:** [Nexus Mods](https://www.nexusmods.com/skyrimspecialedition/mods/206494)
- **Bug reports, logs & feature ideas:** [coldsunscreations.com](https://www.coldsunscreations.com)

## Overview

Lodestar replaces SkyUI and dozens of separate HUD, menu, console, book, lockpicking, and map mods with a single SKSE plugin and cohesive set of Magelight UI web views. Every surface has its own on/off toggle in **Journal > System > Lodestar Settings**, handing any screen back to vanilla Skyrim or another mod when turned off.

### Key Features

- **Unified menus:** Main Menu (10 rotating backgrounds, theme-matched snow/atmosphere), Loading Screen overlay (Celestial Astrolabe spinner), Tab Hub with Character Sheet and Follower Character Sheets (up to 20 followers), Inventory, Magic (Dragon Soul shout unlocking), Containers, Barter, Gift, Favorites (8 groups), Crafting (all 8 stations), Skills/Perks, Level-Up, Training, World Map & 3D Local Map (standalone location search, CoMAP JSONs, optional Paper Maps), Journal, Saves, Dialogue, Sleep/Wait, Message Boxes, Tutorial Popups, and toggleable Cheat Menu.
- **HUD & unit frames:** Frost Aperture (live camera portrait + gold XP halo) and Chalkline (portrait-free, up to 20 followers) frames, Custom Portraits importer, Carry Weight HUD, Casting Bar (spells, 3-word shouts, bow draw), Shout Cooldown gauge, Oxygen/Breath meter, Crosshair & TDM target-lock reticle, centered Activation Prompt (stealing-requires-sneaking guard, native LoreBox), Target Bar & Floating Nameplates, Compass with clock/date & floating 3D markers, Quest Tracker, Active Effects with Survival Mode needs, Notifications with History, Center Banners, Subtitles, FastLoot, and drag-and-drop Arrange HUD & Widgets.
- **Books, Lockpicking & Console:** Painted Books & Notes with animated page turns and offline fonts, painted Lockpicking with optional degree protractor (or 3D lock mesh passthrough), and a full Console & Reference Inspector replacing More Informative Console and ConsolePlusPlus.
- **Native MCM & MCM Memory:** C++ MCM supporting SkyUI MCMs and MCM Helper configs directly, Gold/Silver/Bronze star pinning, and automatic setting persistence/restore across new games and loads.
- **Five live themes:** `Lodestar` (`skyrim`), `Regal` (`regal`), `Obsidian` (`obsidian`), `Frost` (`frost`), and `OStim` (`ostim`), switchable immediately in game with no restart.
- **Stand-in compatibility:** ESL-flagged `SkyUI_SE.esp` (all 7 `QUST` FormIDs) and `MCMHelper.esp`, plus native stand-in DLLs for TrueHUD (`IVTrueHUD1`-`IVTrueHUD4`), `SkyrimScripting.MessageBox.dll` (`SkyMessage`), and `FlatMapMarkersSSE.dll`.

## Runtime Requirements

- **Skyrim SE 1.5.97** or **Skyrim AE 1.6.1170** (Skyrim VR is not supported)
- [SKSE64](https://www.nexusmods.com/skyrimspecialedition/mods/30379) matching your runtime
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
- [Magelight UI](https://www.nexusmods.com/skyrimspecialedition/mods/193303) (`1.9.2+` minimum; latest recommended)
- Microsoft Visual C++ Redistributable 2015-2022 (x64)

> **Important:** Always start a **new game** when running Lodestar for the first time, and create a separate MO2 or Vortex profile so you can return to a non-Lodestar setup cleanly if needed. Enable both ESL stand-in plugins (`SkyUI_SE.esp` and `MCMHelper.esp`).

## Building From Source

### Prerequisites

- Visual Studio 2022 (C++23 toolchain), CMake, Ninja, and vcpkg
- Node.js 20+ and npm (for building the Svelte 5 / Vite web views)
- Creation Kit Papyrus compiler (only needed if modifying `.psc` scripts under `data/Source/Scripts/`)

### Web Views

```powershell
cd web
npm install
npm run build
```

Built views are output to `data/Magelight/Lodestar/views/`.

### C++ Plugin & Unit Tests

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1
C:\b\lodestar\LodestarTests.exe
```

Release packaging (requires Azure Artifact Signing and 7-Zip):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\package.ps1
```

## Mod Author API & Extensions

- **Theme & UI Scale sync:** Copy [`api/LodestarAPI.h`](api/LodestarAPI.h) (MIT-licensed, zero external dependencies) and register an SKSE messaging listener for `"Lodestar"` (`LodestarAPI::kThemeMessage`).
- **SkyUI Widget Skins:** Drop JSON skins into `Data/SKSE/Plugins/Lodestar/Widgets/*.json` (see `FertilityMode.json` for a complete meter example).
- **Custom Map Markers:** Place CoMAP-format JSON files in `Data/MapMarkers/*.json` (no CoMAP or SkyUI required).
- **Item & Spell Lore:** Standard `LoreBox_*` keywords and `$LoreBox_*` translations are rendered natively.
- **TrueHUD API Compatibility:** Mods calling `RequestPluginAPI` on `TrueHUD.dll` are served automatically by Lodestar's stand-in when real `TrueHUD.dll` is not installed.

## Changelog

See [docs/release/changelog-0.97.5.md](docs/release/changelog-0.97.5.md).

## Licensing

Lodestar is licensed under **GPL-3.0-or-later** with the modding and linking exceptions in [EXCEPTIONS.md](EXCEPTIONS.md). See [LICENSE](LICENSE) and [LICENSING.md](LICENSING.md) for details.

The standalone public header [`api/LodestarAPI.h`](api/LodestarAPI.h) is separately licensed under the **MIT License** ([licenses/LodestarAPI-MIT.txt](licenses/LodestarAPI-MIT.txt)).

Third-party libraries, fonts, and notices are documented in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).
