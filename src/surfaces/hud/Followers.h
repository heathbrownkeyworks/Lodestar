#pragma once

#include <cstdint>
#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Followers
{
    // The follower frame: a round portrait for each follower (four at most) at the left edge, with the health
    // and the magicka as two halves of a ring. Drawn by the "hud" page on the channel "party". It draws the
    // party list of the portraits service, with their pictures or, when frames are simple, their races.
    // Settings section "followers": its switch alone.
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // The surface is on. Any thread.
    [[nodiscard]] bool On();

    // Clears cached actor handles and snapshots on save load / new game.
    void Reset();
    void OnGameMessage(std::uint32_t a_type);
}
