#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Map
{
    // The map's overlay (docs/design/01-surface-map.md, sections 2.2 and 7). Settings section "map".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
