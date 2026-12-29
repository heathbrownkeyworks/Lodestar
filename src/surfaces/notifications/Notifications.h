#pragma once

#include <cstdint>
#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Notifications
{
    // The notifications: plain notifications drawn by Lodestar's page in the upper left, in place of the
    // game's corner list (docs/design/00-launch.md, section 2). Settings section "notifications".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // SKSE's messages after the data has loaded, by type: a save shows a line once it is written.
    void OnGameMessage(std::uint32_t a_type);
}
