#pragma once

#include <cstdint>
#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Banners
{
    // Centre banners: a quest started, completed or failed, its objectives, a skill increase, a word of power,
    // a dragon soul, a place discovered. Drawn by Lodestar's page in place of the HUD movie's own
    // (docs/design/01-surface-map.md, section 3). The game still queues them and hands them over one at a
    // time, waiting for the page as it waits for its movie. With them the name of the place the player has
    // come to. Settings section "banners".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // Resets active banner and place-name state on load/new-game boundaries so a mid-banner save load never
    // leaves the game's banner queue blocked.
    void OnGameMessage(std::uint32_t a_type);
}
