#pragma once

#include <functional>

#include "surfaces/hub/CharacterModel.h"

namespace Lodestar::Hub
{
    // The Character Sheet behind the star: the `character` object of docs/contracts/hub.md, read from the player
    // with the rules of CharacterModel. Null when there is no player. Game thread.
    [[nodiscard]] Json ReadCharacter();

    // The followers' sheets (Follower Character Sheets): the `followers` array of docs/contracts/hub.md, a sheet for
    // each of those following the player (the loading screen's rule), by name, with their portrait. Empty when no
    // one follows. Game thread.
    [[nodiscard]] Json ReadFollowers();

    // Closes the Tab menu and, once it has closed (waiting three seconds at most), runs a_open on the game thread.
    // With no Tab menu open, runs it at once. Game thread.
    void OpenAfterTabMenu(std::function<void()> a_open);

    // Closes the Tab menu and, once it has closed, opens the race menu as the console's showracemenu does. Game
    // thread.
    void OpenRaceMenu();
}
