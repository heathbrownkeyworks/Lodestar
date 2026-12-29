#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Dialogue
{
    // Talking to someone (docs/design/01-surface-map.md, sections 2.3 and 7): Lodestar's page in front of the
    // game's "Dialogue Menu", which stays open behind it, hidden. The page shows what the game tells the
    // movie (who speaks, the line, the topics) and the game is told what the movie would tell it: the topic
    // picked, a line skipped. The game does not pause for this menu and neither does the page. Settings
    // section "dialogue".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
