#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Skills
{
    // The skills and their perks (docs/design/01-surface-map.md, section 2.3; docs/contracts/skills.md):
    // Lodestar's page in front of the game's "StatsMenu", which stays open behind it, hidden. That menu's
    // movie only draws text over a sky the game builds, turns and takes the keys for itself, so the page is
    // not fed through the movie as the other menus' pages are: it is told the skills and the trees from the
    // game's own records, and a perk is given to the player directly. Settings section "skills".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
