#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Container
{
    // The container menu (docs/design/01-surface-map.md, sections 3 and 5): a chest, a body, a pocket being
    // picked or a follower's pack beside what the player carries, on the page all item menus share, in front
    // of the game's own ContainerMenu. So far both lists, the selected item's 3D model and card, taking and
    // giving, taking everything, and equipping to a hand. Settings section "container".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
