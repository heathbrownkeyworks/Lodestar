#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Barter
{
    // The barter menu (docs/design/01-surface-map.md, sections 3 and 5): a merchant's goods beside what the
    // player carries, on the page all item menus share, in front of the game's own BarterMenu. So far both
    // lists with their prices, each side's gold, the selected item's 3D model and card, buying and selling.
    // Settings section "barter".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
