#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Training
{
    // Training with a trainer (docs/design/01-surface-map.md, sections 2.3 and 7): Lodestar's page in front of
    // the game's "Training Menu", which stays open behind it, hidden. The game writes what it has to say into
    // its movie's text fields, where the page's words are read from, and is told to train through the callback
    // its movie calls. Settings section "training".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
