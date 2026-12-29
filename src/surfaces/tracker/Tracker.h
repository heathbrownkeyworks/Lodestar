#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Tracker
{
    // The quest tracker: the quests the player tracks, two at most, each with what is left to do, down the right
    // side of the HUD (docs/contracts/tracker.md). The game has no tracker of its own, so nothing of the game's
    // is hidden. Settings section "tracker".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // Clears the board on save load / new game so old objectives do not flash as completed.
    void OnGameMessage(std::uint32_t a_type);
}
