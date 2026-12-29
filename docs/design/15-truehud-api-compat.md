# TrueHUD API Compatibility

**Status:** Implemented (native `TrueHUD.dll` stand-in + `IVTrueHUD1`..`IVTrueHUD4` provider).
**Source:** `ISS-0061` (Elmeridyn, Lodestar `0.94`, reported 2026-12-21).

## Problem Statement

Third-party combat mods depend on the TrueHUD public C++ API (`TRUEHUD_API::RequestPluginAPI()`), including:

- **Valhalla Combat Reborn** (Nexus #196968)
- Poise / stun / guard-break frameworks that register special resource bar callbacks, color overrides, and flashes.
- Precision / True Directional Movement (optional `HasInfoBar`, `SetTarget`, debug draw no-ops).

## Architecture

Upstream `TrueHUDAPI.h` callers do **not** use SKSE Messaging. They call:

```cpp
GetModuleHandle("TrueHUD.dll")
GetProcAddress(handle, "RequestPluginAPI")
requestAPI(InterfaceVersion::V1..V4) // at kPostLoad or later
```

Lodestar mirrors its existing `FlatMapMarkersSSE.dll` stand-in mechanism:

1. **Stand-in DLL (`src/standin/TrueHudStandIn.cpp`)** — built as `SKSE\Plugins\Lodestar\TrueHUD.dll` (kept outside `SKSE\Plugins\` so SKSE does not load it as a plugin). Exports undecorated C symbols `RequestPluginAPI(uint8_t)` and `LodestarSetTrueHUDProvider(fn)`.
2. **Early Load (`src/core/TrueHud.cpp`, `Announce()`)** — called in `SKSEPluginLoad`, before any plugin receives `kPostLoad`. If real `SKSE\Plugins\TrueHUD.dll` is present on disk or already loaded, Lodestar leaves the API to it and surfaces a Main Menu warning in `Core::Compat` asking the user to disable TrueHUD to avoid overlapping bars.
3. **ABI Provider (`TRUEHUD_API::IVTrueHUD4`)** — matches upstream `ersh1/TrueHUD` `src/TrueHUDAPI.h` verbatim (all 37 vtable slots, **no virtual destructor**).

## Implemented Surface

- **Special resource bars (`RegisterSpecialResourceFunctions`, `Request/Get/ReleaseSpecialResourceBarsControl`):**
  - Lock-free, exception-guarded callback evaluation on the game thread.
  - Supports both `specialMode == false` (0 at rest, e.g. Valhalla Stun) and `specialMode == true` (max at rest, e.g. Poise).
  - Rendered below Stamina in Frost Aperture, below the Magicka/Stamina pair in Chalkline, and below Health in Target and Nameplates. Zero DOM/layout overhead when no mod registers a provider.
- **Color overrides & flashes (`OverrideBarColor`, `OverrideSpecialBarColor`, `Revert*`, `FlashActorValue`, `FlashActorSpecialBar`):**
  - Emitted as optional hex colors and monotonic flash counters to `vitals`, `target`, and `nameplates` views.
  - Ultralight-safe opacity-only `.flash-pulse` animation with mount baseline guard.
- **Actor info bars & targeting (`Add/RemoveActorInfoBar`, `HasInfoBar`, `Request/ReleaseTargetControl`, `SetTarget`, `SetSoftTarget`):**
  - `AddActorInfoBar` pins actors into `Nameplates` regardless of `ShowMode`.
  - `HasInfoBar` reflects active `Nameplates` (and `Target` / boss queue when `floatingOnly == false`).
  - `SetTarget` feeds `Target.cpp` (behind TDM target lock).
- **Bosses (Option A — `AddBoss`, `RemoveBoss`):**
  - Prioritizes the boss actor in Lodestar's existing `Target` bar with health shown when no other target is active.
- **Debug draw (`V3`/`V4`) & custom SWF widgets:**
  - Debug draw methods are safe no-ops; `LoadCustomWidgets` invokes the caller's callback with `APIResult::WidgetFailedToLoad`.

## Files

- `src/standin/TrueHudStandIn.cpp`
- `src/core/TrueHudRules.h`
- `src/core/TrueHud.h` / `src/core/TrueHud.cpp`
- `src/core/CompatRules.h` / `src/core/Compat.cpp`
- `src/surfaces/hud/Vitals.cpp`, `src/surfaces/hud/Target.cpp`
- `src/surfaces/nameplates/Plates.h`, `src/surfaces/nameplates/Nameplates.cpp`
- `web/packages/hud/src/App.svelte`, `player/Hairline.svelte`, `player/FrostAperture.svelte`, `player/Chalkline.svelte`
- `web/packages/ui/src/components/Gauge.svelte`, `Target.svelte`, `Nameplate.svelte`
- `web/packages/nameplates/src/App.svelte`
- `tests/TrueHudTests.cpp`, `tests/CompatTests.cpp`
