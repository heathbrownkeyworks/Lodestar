#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::CharacterSheet
{
    // Skyrim Character Sheet's menus in Lodestar's look (docs/design/12-character-sheet.md,
    // docs/contracts/charactersheet.md). The mod's own menus, ShowStats and ShowFactions, open as they always do
    // and are shadowed: their movies are hidden, read back once the mod has filled them, and Lodestar's page
    // stands in front of a menu of its own with the data. The page's answers go through the mod's own callbacks.
    // The mod's panel over the inventory (ShowStatsInventory) has its movie hidden and is drawn by a second,
    // click-through view of the same page.
    //
    // The surface does nothing without the mod. Settings section "charactersheet".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
