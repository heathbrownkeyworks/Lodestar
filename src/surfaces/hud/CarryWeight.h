#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::CarryWeight
{
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
    void                                         Reset();
}
