#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Inventory
{
    // The inventory (docs/design/01-surface-map.md, sections 3 and 5), on the page all item menus share, in
    // front of the game's own InventoryMenu. So far the list, the selected item's 3D model and card, using,
    // dropping and favoriting an item. Settings section "inventory".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // True when miscellaneous items (e.g. instruments for Skyrim's Got Talent) may be favorited and used.
    [[nodiscard]] bool AllowFavoriteMisc();

    // True when favorited items are protected against accidental selling and dropping.
    [[nodiscard]] bool ProtectFavorites();
}
