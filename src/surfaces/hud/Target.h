#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Target
{
    // The target's bar: the name, and for a foe or a follower the health, of whoever the player is fighting
    // or has the crosshair on. Drawn by the "hud" page in place of the game's enemy health bar, which is made
    // clear meanwhile. Settings section "target".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // Clears cached target, last-hit, and sent state on save load / new game.
    void Reset();
}
