#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Sleep
{
    // Waiting and sleeping (docs/design/01-surface-map.md, sections 2.3 and 7): Lodestar's page in front of
    // the game's "Sleep/Wait Menu", which stays open behind it, hidden, and is told how many hours through the
    // callback its movie calls. The game passes the hours with the menu open, and the page shows them go.
    // Settings section "sleep".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
