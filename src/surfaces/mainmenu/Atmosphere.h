#pragma once

#include <string_view>

#include "surfaces/mainmenu/MistRules.h"

namespace Lodestar::MainMenu::Atmosphere
{
    // Sets the active visual theme (skyrim, regal, obsidian, frost, ostim). Safe from any thread.
    void SetTheme(AtmosphereTheme a_theme) noexcept;
    void SetTheme(std::string_view a_theme) noexcept;

    // Softens the atmosphere to 32% opacity while browsing Load Saves (matches Atmosphere.svelte .dimmed).
    void SetDimmed(bool a_dimmed) noexcept;

    // Hides the atmosphere while the Main Menu yields to external mod overlays (Community Shaders, ENB, SkyrimNet).
    void SetYielded(bool a_yielded) noexcept;

    // Scans Data\Interface\Lodestar\wallpapers\, picks a random image different from the last persisted choice
    // (Data\SKSE\Plugins\Lodestar\mainmenu-wallpaper.txt), persists the pick, and decodes it to RGBA8 for the
    // native D3D11 wallpaper pass. Safe to call during SKSEPluginLoad and on subsequent returns to the Main Menu.
    bool SelectNextWallpaper() noexcept;

    // True once a rotating wallpaper has been decoded and staged for GPU upload.
    [[nodiscard]] bool HasWallpaper() noexcept;

    // Draws the optional rotating wallpaper (Pass 0, opaque cover-fit) and/or theme-matched sky glow, rolling
    // horizon mist, and 3-plane snowfall (Passes 1-2) onto the D3D11 render target currently bound during
    // MistMenu::PostDisplay (depth 8, over vanilla wallpaper and under LoadWaitSpinner / MainMenu).
    // Returns true if the native D3D11 snow/atmosphere passes rendered cleanly.
    bool Draw(bool a_drawWallpaper, bool a_drawAtmosphere) noexcept;

    // True once the native D3D11 atmosphere has drawn at least one frame without faulting; tells MainMenu's web
    // page to skip its duplicate CSS <Atmosphere> layer (falling back automatically if native D3D11 ever fails).
    [[nodiscard]] bool Active() noexcept;
}
