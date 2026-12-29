#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::RaceMenu
{
    // The character menu (docs/contracts/racemenu.md): Lodestar's page in front of the game's "RaceSex Menu"
    // while RaceMenu (skee64) is installed. RaceMenu's movie, the film, stays open behind the page, hidden, and
    // keeps doing every edit: the plugin reads its lists and tells it what the player does, as the film itself
    // would. Without RaceMenu the game's own menu opens. Settings section "racemenu".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
