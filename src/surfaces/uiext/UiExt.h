#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::UiExt
{
    // UIExtensions' list, text entry and wheel menus (docs/design/07-uiextensions.md, docs/contracts/uiext.md):
    // Lodestar's page in front of SKSE's "CustomMenu" when the movie in it is one of those three. The movie stays
    // open behind the page, hidden; Lodestar's functions stand in for its data functions, so the mod's
    // UI.Invoke calls reach the plugin, and the plugin answers the mod's script with the mod events the movie
    // would have sent. It opens over Lodestar's other pages, as the message box does.
    //
    // Any other movie in CustomMenu is left alone. Settings section "uiext".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
