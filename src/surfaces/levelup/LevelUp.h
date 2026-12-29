#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::LevelUp
{
    // The choice at a new level (docs/design/01-surface-map.md, sections 2.3 and 7): Lodestar's page in front
    // of the game's "LevelUp Menu", which stays open behind it, hidden, and is told which of health, magicka
    // and stamina through the callbacks its movie calls. The game then asks whether the player is sure, in a
    // message box. Settings section "levelup".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
    // True while Lodestar is actively hiding the game's LevelUp Menu under its own page.
    [[nodiscard]] bool Shadowing();
}
