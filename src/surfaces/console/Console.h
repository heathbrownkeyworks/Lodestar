#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Console
{
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
