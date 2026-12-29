#pragma once

#include <cstdint>
#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Loading
{
    // The loading screen's overlay: the character, the five highest skills, gold, followers, the day, the place
    // and the tracked quest, drawn by Lodestar's page over the game's loading art in place of the loading menu's
    // level meter and tip (docs/contracts/loading.md). Needs Magelight 1.10.0, which draws a page marked for
    // loading screens; without it the surface stays off and the game draws its own. Settings section "loading".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // SKSE's messages: kPreLoadGame names the save that is about to load (a_data, its file's name).
    void OnGameMessage(std::uint32_t a_type, const void* a_data);

    // The main menu's New Game was agreed to (the game's ConfirmNewGame): the next loading screen is the new
    // game's, which has no character yet and is shown as {"kind":"new"}. Any thread.
    void NewGame();
}
