#pragma once

#include <memory>

#include "core/Surfaces.h"

// Native underwater oxygen / breath meter on the HUD (surfaces/hud/Stage.h, channel "oxygen").
// Appears while the player is submerged and fades smoothly once breath recovers on surfacing.
namespace Lodestar::Oxygen
{
    std::unique_ptr<Core::Surface> MakeSurface();

    // Resets cached breath watch and sent state on save load / new game.
    void Reset();
}
