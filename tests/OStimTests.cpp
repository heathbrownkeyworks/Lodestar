#include <catch2/catch_test_macros.hpp>

#include "core/OStimRules.h"

using namespace Lodestar::Core::OStimRules;

TEST_CASE("OStim menu classification matches OStim Standalone's three menus case-insensitively")
{
    CHECK(IsOStimMenu("OstimSceneMenu"));
    CHECK(IsOStimMenu("OStimSceneMenu"));
    CHECK(IsOStimMenu("OStimAlignMenu"));
    CHECK(IsOStimMenu("OStimSearchMenu"));
    CHECK_FALSE(IsOStimMenu("HUD Menu"));
    CHECK_FALSE(IsOStimMenu("Console"));
    CHECK_FALSE(IsOStimMenu("Journal Menu"));
}

TEST_CASE("OStim scene start and end events match only the player thread (thread 0)")
{
    CHECK(IsPlayerSceneStartEvent("ostim_start", 0.0f));
    CHECK(IsPlayerSceneStartEvent("OStim_Start", 0.0f));
    CHECK(IsPlayerSceneStartEvent("ostim_thread_start", 0.0f));
    CHECK_FALSE(IsPlayerSceneStartEvent("ostim_thread_start", 1.0f));
    CHECK_FALSE(IsPlayerSceneStartEvent("ostim_thread_start", 2.0f));
    CHECK_FALSE(IsPlayerSceneStartEvent("ostim_end", 0.0f));

    CHECK(IsPlayerSceneEndEvent("ostim_end", 0.0f));
    CHECK(IsPlayerSceneEndEvent("ostim_thread_end", 0.0f));
    CHECK_FALSE(IsPlayerSceneEndEvent("ostim_thread_end", 1.0f));
    CHECK_FALSE(IsPlayerSceneEndEvent("ostim_start", 0.0f));
}

TEST_CASE("during an OStim scene, Console, OStim prompts, and Main/Loading stay allowed while gameplay windows are blocked")
{
    // Allowed
    CHECK(AllowedWindowDuringScene("console", "Console"));
    CHECK(AllowedWindowDuringScene("", "Console"));
    CHECK(AllowedWindowDuringScene("message", "MessageBoxMenu"));
    CHECK(AllowedWindowDuringScene("uiext", "CustomMenu"));
    CHECK(AllowedWindowDuringScene("uiext", "Lodestar UIExtensions"));
    CHECK(AllowedWindowDuringScene("mainmenu", "Main Menu"));
    CHECK(AllowedWindowDuringScene("loading", "Loading Menu"));

    // Blocked
    CHECK_FALSE(AllowedWindowDuringScene("hub", "TweenMenu"));
    CHECK_FALSE(AllowedWindowDuringScene("inventory", "InventoryMenu"));
    CHECK_FALSE(AllowedWindowDuringScene("magic", "MagicMenu"));
    CHECK_FALSE(AllowedWindowDuringScene("favorites", "FavoritesMenu"));
    CHECK_FALSE(AllowedWindowDuringScene("journal", "Journal Menu"));
    CHECK_FALSE(AllowedWindowDuringScene("map", "MapMenu"));
    CHECK_FALSE(AllowedWindowDuringScene("skills", "StatsMenu"));
    CHECK_FALSE(AllowedWindowDuringScene("cheats", "Lodestar Cheat Menu"));
    CHECK_FALSE(AllowedWindowDuringScene("widgetarrange", "Lodestar Arrange Widgets"));
    CHECK_FALSE(AllowedWindowDuringScene("mcm", "Lodestar MCM"));
    CHECK_FALSE(AllowedWindowDuringScene("charactersheet", "Lodestar Character Sheet"));
    CHECK_FALSE(AllowedWindowDuringScene("bestiary", "BestiaryMenu"));
    CHECK_FALSE(AllowedWindowDuringScene("dialogue", "Dialogue Menu"));
    CHECK_FALSE(AllowedWindowDuringScene("book", "Book Menu"));
    CHECK_FALSE(AllowedWindowDuringScene("lockpicking", "Lockpicking Menu"));
    CHECK_FALSE(AllowedWindowDuringScene("sleep", "Sleep/Wait Menu"));
}

TEST_CASE("menu suppression targets shadowed gameplay/Lodestar menus without touching Console, OStim menus, or prompts")
{
    CHECK(ShouldSuppressMenuDuringScene("TweenMenu"));
    CHECK(ShouldSuppressMenuDuringScene("InventoryMenu"));
    CHECK(ShouldSuppressMenuDuringScene("MagicMenu"));
    CHECK(ShouldSuppressMenuDuringScene("FavoritesMenu"));
    CHECK(ShouldSuppressMenuDuringScene("Journal Menu"));
    CHECK(ShouldSuppressMenuDuringScene("MapMenu"));
    CHECK(ShouldSuppressMenuDuringScene("StatsMenu"));
    CHECK(ShouldSuppressMenuDuringScene("Sleep/Wait Menu"));
    CHECK(ShouldSuppressMenuDuringScene("Lodestar Cheat Menu"));
    CHECK(ShouldSuppressMenuDuringScene("Lodestar Arrange Widgets"));
    CHECK(ShouldSuppressMenuDuringScene("Lodestar MCM"));
    CHECK(ShouldSuppressMenuDuringScene("Lodestar Character Sheet"));
    CHECK(ShouldSuppressMenuDuringScene("ShowStats"));
    CHECK(ShouldSuppressMenuDuringScene("BestiaryMenu"));

    // Must never be suppressed
    CHECK_FALSE(ShouldSuppressMenuDuringScene("Console"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("MessageBoxMenu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("CustomMenu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("Lodestar UIExtensions"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("OstimSceneMenu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("OStimAlignMenu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("OStimSearchMenu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("HUD Menu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("Main Menu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("Loading Menu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("Cursor Menu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("Fader Menu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("MagelightFocusMenu"));
    CHECK_FALSE(ShouldSuppressMenuDuringScene("ThirdPartyCustomMenu"));
}
