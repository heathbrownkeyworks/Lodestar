#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Tutorial
{
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
