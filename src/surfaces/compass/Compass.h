#pragma once

#include <cstdint>
#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Compass
{
    // The compass along the top of the HUD, with the shout's recovery under it, drawn by Lodestar's page from
    // what the game tells its own HUD movie (docs/contracts/compass.md). The game's own is made clear while
    // the page draws. Settings section "compass".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // Resets cached compass, facing, clock, and marker state on save load / new game.
    void OnGameMessage(std::uint32_t a_type);
}
