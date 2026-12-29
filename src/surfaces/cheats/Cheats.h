#pragma once

#include <memory>

#include "core/Settings.h"
#include "core/Surfaces.h"

namespace Lodestar::Cheats
{
    // The Cheat Menu (docs/contracts/cheats.md): Lodestar's
    // own menu, "Lodestar Cheat Menu", with the page `cheats` in front of it, opened by the two cheat keys in play
    // and by the Tab menu's rows. Its settings are the section "cheats" (the two keys); Core's "Enable Cheats"
    // (core.cheats) switches it all on and off. Not switchable on its own, and off on VR. a_settings is the store
    // whose "core" section it listens to; it must outlive the game.
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface(Core::SettingsStore& a_settings);

    // Enable Cheats is on. Any thread.
    [[nodiscard]] bool Enabled();

    // Opens the Cheat Menu on Mod Search, or on Item Search with a_itemSearch. Nothing when cheats are off, the
    // surface is not on, the page is not ready (logged) or the menu is open already. Game thread.
    void Open(bool a_itemSearch);
}
