#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Vitals
{
    // The player's bars: magicka, health and stamina, the charge of an enchanted weapon out in each hand, and
    // the arrows of a bow that is out. Drawn by the "hud" page in place of the game's own, which are made
    // clear meanwhile. Settings section "vitals".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
