#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Magic
{
    // The magic menu (docs/design/01-surface-map.md, sections 3 and 5): spells, powers, shouts and active
    // effects, on the page all item menus share, in front of the game's own MagicMenu. So far the list, the
    // selected entry's card, equipping to a hand or the voice, and favoriting. Settings section "magic".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
