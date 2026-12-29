#pragma once

#include <memory>

#include "core/Settings.h"
#include "core/Surfaces.h"

// SkyUI's HUD widgets without SkyUI (docs/design/04-hud-widgets.md). Lodestar's SKI_WidgetBase (data/Source/Scripts)
// keeps SkyUI's names for the mods' widget scripts; this does what SkyUI's widget manager and its loader movie did:
// gives each widget an ID, loads its movie into the HUD movie's _root.WidgetContainer, calls the script's
// OnWidgetLoad once the movie is there, and makes the calls the script's setters ask for.
//
// It wakes only when Lodestar's SKI_WidgetBase calls it, which happens only where Lodestar's scripts are the ones
// installed: where SkyUI's run, it does nothing.
//
// The surface "widgets" (docs/design/08-widget-skins.md, docs/contracts/widgets.md) adds two things while it is
// on: a widget whose movie has a skin (Data\SKSE\Plugins\Lodestar\Widgets\*.json) is drawn by Lodestar's page,
// the view "widgets", with its movie kept loaded but clear; and the player can move any widget, in the view
// "widgetarrange" (the surface "arrange"), to places kept in the settings section "widgets" ("places"). Switched off, every widget is
// its own Flash movie at its mod's place again. The host itself runs whether the surface is on or not.
namespace Lodestar::Widgets
{
    // SKI_WidgetBase's native functions.
    bool RegisterNatives(RE::BSScript::IVirtualMachine* a_vm);

    // kDataLoaded: listens for the HUD menu and the main menu opening, and reads the skins.
    void Start();

    // The other SKSE messages: the widgets are cleared before a game loads, and SkyUI's "manager ready" event is
    // sent once a game has loaded.
    void OnGameMessage(std::uint32_t a_type);

    // The surface. a_settings is the store that keeps the places; it must outlive the game.
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface(Core::SettingsStore& a_settings);

    // The surface "arrange", always on: the arrange view, where the player moves Lodestar's HUD parts and (while the
    // surface "widgets" is on) mods' widgets, and the parts' places it keeps in its section ("places"), which it
    // tells every page (docs/contracts/widgets.md, "Parts").
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeArrangeSurface(Core::SettingsStore& a_settings);

    // Opens the arrange view: at once, or once the Journal has closed if it is open (the caller closes it).
    // False, and nothing done, when its page is not ready. Game thread.
    bool Arrange();
}
