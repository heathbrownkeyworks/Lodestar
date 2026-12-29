#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Message
{
    // The game's message box (docs/design/01-surface-map.md, sections 2.3 and 7): Lodestar's page in front of
    // "MessageBoxMenu", which stays open behind it, hidden, and is answered through the callback its movie
    // calls. It opens over anything, Lodestar's other pages among them.
    //
    // Left to the game's own box: a message whose text asks the game's movie to load another movie in its
    // place (how SkyUI's and other mods' dialogs are shown), one in HTML, and any at the main menu or on a
    // loading screen. Settings section "message".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
