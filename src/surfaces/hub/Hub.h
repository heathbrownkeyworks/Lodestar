#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Hub
{
    // The Tab menu, the engine's TweenMenu. The game's own menu opens hidden (Core::Shadow) and Lodestar's
    // page stands in front of it (Core::MenuShell): the game's four menus, and behind the star Lodestar's own
    // screen, the notification history. Lodestar's settings are in the Journal (Lodestar Settings).
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
