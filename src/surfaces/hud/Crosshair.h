#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Crosshair
{
    // The crosshair, closing in on what can be activated, and the eye that opens as the sneaking player is
    // found. Drawn by the "hud" page in place of the game's crosshair and stealth meter, which are made
    // clear meanwhile. Settings section "crosshair".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
