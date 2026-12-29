#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Mcm
{
    // The mod configuration menu (docs/design/03-mcm-replacement.md): Lodestar's own SKI_ConfigBase, whose native
    // functions are here, and the menu that draws what the mods' scripts build with them. The menu is a small
    // one of Lodestar's own, without a movie, that opens above the Journal when the player picks Mod
    // Configuration; the Journal's page steps aside for it and comes back when it closes. Its page is
    // web/packages/mcm; docs/contracts/mcm.md has every message. Settings section "mcm".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // Binds SKI_ConfigBase's native functions: SKSE's Papyrus registration callback. They are bound whether the
    // surface is on or not, so the mods' menus keep working with Lodestar's scripts installed.
    bool RegisterNatives(RE::BSScript::IVirtualMachine* a_vm);

    // MCM_ConfigBase's, for the menus MCM Helper drew: RegisterNatives binds them too.
    bool RegisterHelperNatives(RE::BSScript::IVirtualMachine* a_vm);

    // SKSE's messages: a game is about to load, has loaded, or has started. Game thread.
    void OnGameMessage(std::uint32_t a_type);

    // Lodestar draws the mod configuration menu: its surface is on and the game runs Lodestar's SKI_ConfigBase
    // (a mod has registered through it). Otherwise the Journal's entry opens SkyUI's, as before. Game thread.
    [[nodiscard]] bool Own();

    // Opens the menu above the Journal. Game thread.
    void Open();
}
