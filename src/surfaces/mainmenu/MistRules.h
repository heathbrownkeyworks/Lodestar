#pragma once

#include <cstdint>
#include <string_view>

namespace Lodestar::MainMenu
{
    // Theme index shared by the native D3D11 boot/main-menu atmosphere renderer and Atmosphere.hlsl.
    enum class AtmosphereTheme : std::uint32_t
    {
        kSkyrim = 0,
        kRegal = 1,
        kObsidian = 2,
        kFrost = 3,
        kOStim = 4,
    };

    [[nodiscard]] constexpr AtmosphereTheme AtmosphereThemeOf(std::string_view a_theme) noexcept
    {
        if (a_theme == "regal") {
            return AtmosphereTheme::kRegal;
        }
        if (a_theme == "obsidian") {
            return AtmosphereTheme::kObsidian;
        }
        if (a_theme == "frost") {
            return AtmosphereTheme::kFrost;
        }
        if (a_theme == "ostim") {
            return AtmosphereTheme::kOStim;
        }
        return AtmosphereTheme::kSkyrim;
    }

    // Pure state machine deciding when vanilla MistMenu fog is suppressed and replaced by Lodestar's snow &
    // atmosphere.
    //
    // Why bootPhase ignores Loading Menu:
    //   During initial Skyrim startup, the engine opens "Loading Menu" (alwaysOpen) ~28 ms BEFORE "Mist Menu" and
    //   "LoadWaitSpinner", and keeps it open until "Main Menu" finally appears. Treating that boot-init Loading Menu
    //   as an in-game loading screen killed boot suppression before MistMenu's first frame, leaving vanilla mist on
    //   screen for the entire startup wait.
    //
    // bootPhase stays true until Main Menu opens (normal startup) or a save/new-game load begins (AutoLoad/QuickStart
    // mods that bypass the Main Menu), or the surface/host is disabled. After that, Loading Menu restores vanilla mist
    // for real save/cell loading screens and Main Menu suppresses it again on return.
    struct MistState
    {
        bool surfaceEnabled = true;
        bool atmosphere = true;
        bool wallpapers = true;
        bool given = false;
        bool bootPhase = false;
        bool sawMainMenu = false;
        bool mainMenuOpen = false;
        bool loadingMenuOpen = false;

        void BeginBoot() noexcept
        {
            if (surfaceEnabled && (atmosphere || wallpapers)) {
                bootPhase = true;
            }
        }

        void OnMainMenu(bool a_opening) noexcept
        {
            mainMenuOpen = a_opening;
            if (a_opening) {
                sawMainMenu = true;
                bootPhase = false;
                loadingMenuOpen = false;
            } else {
                bootPhase = false;
            }
        }

        void OnLoadingMenu(bool a_opening) noexcept
        {
            if (a_opening) {
                if (!bootPhase) {
                    loadingMenuOpen = true;
                }
            } else {
                loadingMenuOpen = false;
            }
        }

        void OnGameLoadOrNew() noexcept
        {
            bootPhase = false;
        }

        void SyncOpenMenus(bool a_mainMenuOpen, bool a_loadingMenuOpen) noexcept
        {
            mainMenuOpen = a_mainMenuOpen;
            if (a_mainMenuOpen) {
                sawMainMenu = true;
                bootPhase = false;
                loadingMenuOpen = false;
            } else if (!bootPhase) {
                loadingMenuOpen = a_loadingMenuOpen;
            }
        }

        void DisableSurface() noexcept
        {
            surfaceEnabled = false;
            bootPhase = false;
        }

        [[nodiscard]] bool ShouldReplaceMist() const noexcept
        {
            if (!surfaceEnabled || !atmosphere || given) {
                return false;
            }
            if (bootPhase) {
                return true;
            }
            return mainMenuOpen && !loadingMenuOpen;
        }

        [[nodiscard]] bool ShouldDrawWallpaper() const noexcept
        {
            if (!surfaceEnabled || !wallpapers || given) {
                return false;
            }
            if (bootPhase) {
                return true;
            }
            return mainMenuOpen && !loadingMenuOpen;
        }

        [[nodiscard]] bool WantsMistHook() const noexcept
        {
            return surfaceEnabled && (atmosphere || wallpapers);
        }
    };
}
