#pragma once

#include <cstdint>
#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Effects
{
    // Active effects: the timed magic effects on the player, each with the time it has left, drawn by
    // Lodestar's page while the HUD is up (docs/design/01-surface-map.md, section 3). The game's HUD has no
    // such piece; SkyUI adds one as a widget. Settings section "effects".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // Clears survival trend and cached sent state on save load / new game.
    void OnGameMessage(std::uint32_t a_type);
}
