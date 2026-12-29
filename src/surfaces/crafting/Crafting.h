#pragma once

#include <cstddef>
#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Crafting
{
    // The trampoline room the COCKS LoadMovie compatibility guard needs (main.cpp sets it aside at load).
    [[nodiscard]] std::size_t Room() noexcept;

    // The crafting menu (docs/design/01-surface-map.md, sections 2.1 and 7): Lodestar's page in front of the
    // game's own "Crafting Menu", which stays open behind it, hidden, and is driven through the callbacks its
    // movie would call. The game has four kinds of crafting behind the one menu: making things from a list of
    // recipes (forge, smelter, tanning rack, cooking pot), improving what the player carries (grindstone,
    // workbench), alchemy and enchanting. Settings section "crafting".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
