#pragma once

#include <cstdint>
#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Nameplates
{
    // Nameplates: a small plate over the head of every enemy, of anyone fighting and of whoever the crosshair
    // is on, with a name, a level and a health bar, drawn by Lodestar's page while the HUD is up
    // (docs/contracts/nameplates.md). The game's HUD has one bar under the compass for the enemy last hit, and
    // nothing in the world. Settings section "nameplates".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // Clears tracked actors, LOS cache, and sent plates on save load / new game.
    void OnGameMessage(std::uint32_t a_type);
}
