#pragma once

#include <cctype>
#include <string_view>

// Pure compatibility rules for OStim Standalone (OStim.dll / OStim.esp), kept free of game and host headers so
// unit tests can exercise them directly.
namespace Lodestar::Core::OStimRules
{
    [[nodiscard]] constexpr char LowerAscii(char a_c)
    {
        return (a_c >= 'A' && a_c <= 'Z') ? static_cast<char>(a_c - 'A' + 'a') : a_c;
    }

    [[nodiscard]] constexpr bool EqualsCI(std::string_view a_left, std::string_view a_right)
    {
        if (a_left.size() != a_right.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a_left.size(); ++i) {
            if (LowerAscii(a_left[i]) != LowerAscii(a_right[i])) {
                return false;
            }
        }
        return true;
    }

    // OStim Standalone's own Scaleform menus (verified from OStim.dll UI::OStimMenu subclasses).
    [[nodiscard]] constexpr bool IsOStimMenu(std::string_view a_menuName)
    {
        return EqualsCI(a_menuName, "OstimSceneMenu") || EqualsCI(a_menuName, "OStimAlignMenu") ||
               EqualsCI(a_menuName, "OStimSearchMenu");
    }

    // Main-thread (player thread 0) start mod events fired by OStim Standalone.
    // NPC-only subthreads have positive thread IDs (numArg > 0) and must not gate the player's UI.
    [[nodiscard]] constexpr bool IsPlayerSceneStartEvent(std::string_view a_eventName, float a_numArg)
    {
        if (EqualsCI(a_eventName, "ostim_start")) {
            return true;
        }
        return EqualsCI(a_eventName, "ostim_thread_start") && a_numArg == 0.0f;
    }

    // Main-thread (player thread 0) end mod events fired by OStim Standalone.
    [[nodiscard]] constexpr bool IsPlayerSceneEndEvent(std::string_view a_eventName, float a_numArg)
    {
        if (EqualsCI(a_eventName, "ostim_end")) {
            return true;
        }
        return EqualsCI(a_eventName, "ostim_thread_end") && a_numArg == 0.0f;
    }

    // Whether a Lodestar window (identified by its view name and/or engine menu name) is permitted to open
    // while an OStim player scene is running.
    // Allowed:
    //   - Console (explicit user requirement)
    //   - MessageBoxMenu & UIExtensions (used natively by OStim prompts via Game::showMessageBox / OSKSE)
    //   - Main Menu & Loading Menu (so quitting/loading from Console is never blocked)
    [[nodiscard]] constexpr bool AllowedWindowDuringScene(std::string_view a_viewName, std::string_view a_menuName)
    {
        if (EqualsCI(a_viewName, "console") || EqualsCI(a_menuName, "Console")) {
            return true;
        }
        if (EqualsCI(a_viewName, "message") || EqualsCI(a_menuName, "MessageBoxMenu")) {
            return true;
        }
        if (EqualsCI(a_viewName, "uiext") || EqualsCI(a_menuName, "CustomMenu") ||
            EqualsCI(a_menuName, "Lodestar UIExtensions")) {
            return true;
        }
        if (EqualsCI(a_viewName, "mainmenu") || EqualsCI(a_menuName, "Main Menu") ||
            EqualsCI(a_viewName, "loading") || EqualsCI(a_menuName, "Loading Menu")) {
            return true;
        }
        return false;
    }

    // Gameplay and Lodestar menus that should be immediately closed (suppressed) if opened while an OStim
    // player scene is running, preventing both Lodestar windows and underlying vanilla Flash menus from
    // interrupting the scene. Third-party menus, OStim's own menus, Console, and OStim prompts are left alone.
    [[nodiscard]] constexpr bool ShouldSuppressMenuDuringScene(std::string_view a_menuName)
    {
        constexpr std::string_view kSuppressed[] = {
            "TweenMenu",
            "InventoryMenu",
            "MagicMenu",
            "FavoritesMenu",
            "Journal Menu",
            "MapMenu",
            "StatsMenu",
            "LevelUpMenu",
            "ContainerMenu",
            "BarterMenu",
            "GiftMenu",
            "Crafting Menu",
            "Dialogue Menu",
            "Book Menu",
            "Lockpicking Menu",
            "Sleep/Wait Menu",
            "Training Menu",
            "RaceSex Menu",
            "Tutorial Menu",
            "BestiaryMenu",
            "ShowStats",
            "ShowFactions",
            "ShowStatsInventory",
            "Lodestar Character Sheet",
            "Lodestar Cheat Menu",
            "Lodestar Arrange Widgets",
            "Lodestar MCM",
        };
        for (const std::string_view menu : kSuppressed) {
            if (EqualsCI(a_menuName, menu)) {
                return true;
            }
        }
        return false;
    }
}
