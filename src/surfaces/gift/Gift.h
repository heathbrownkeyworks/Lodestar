#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Gift
{
    // The gift menu (docs/design/01-surface-map.md, sections 3 and 5): what the player may give someone, or
    // take from them, when a mod or quest asks, on the page all item menus share, in front of the game's own
    // GiftMenu. So far the list, the selected item's 3D model and card, and giving or taking. Settings
    // section "gift".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
