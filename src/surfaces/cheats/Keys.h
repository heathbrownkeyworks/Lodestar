#pragma once

#include "surfaces/cheats/Model.h"

// The cheat keys heard in play: Mod Search's and Item Search's combinations of the Cheats section
// Key combinations for opening the Cheat Menu. A combination's key is taken from
// the game only while its modifiers are held, and a plain key while the keys are heard, with quick loot's method
// (a control group of Lodestar's own on every gameplay mapping of the key, ControlMap::ToggleControls), so Shift+5
// opens Mod Search and does not equip favourite 5, and 5 alone still does. A game-pausing menu gives every key back
// until it has gone. Game thread.
namespace Lodestar::Cheats::Keys
{
    // Reserves a control group, listens to the input and the menus, and takes the keys of a_mod and a_item as their
    // modifiers are held. A press of either with its modifiers held, in play, calls a_open on the game thread:
    // false for Mod Search, true for Item Search. Already started, only binds the keys. False, logged, when no
    // control group is free or the game's control map or input is not there.
    bool Start(Model::Combo a_mod, Model::Combo a_item, void (*a_open)(bool a_itemSearch));

    // Hears these keys from now on; the keys taken for the old ones are given back first. Nothing before Start.
    void Bind(Model::Combo a_mod, Model::Combo a_item);

    // Gives every key back, switches the group back on, stops listening and gives the group back. Idempotent.
    void Stop();
}
