#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Lockpicking
{
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
