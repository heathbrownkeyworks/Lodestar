#pragma once

#include <memory>

#include "core/Surfaces.h"

// Native casting progress bar on the HUD (surfaces/hud/Stage.h, channel "casting").
// Tracks spell charging / dual-casting / channeling, 3-word shout charging, and bow draw tension.
namespace Lodestar::Casting
{
    std::unique_ptr<Core::Surface> MakeSurface();

    // Resets cached casting/bow-draw state and sent output on save load / new game.
    void Reset();
}
