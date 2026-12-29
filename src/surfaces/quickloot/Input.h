#pragma once

#include "surfaces/quickloot/Model.h"

// The keys quick loot takes from the game while its panel shows items, as QuickLoot IE takes them
// (github.com/MissCorruption/QuickLootIE, src/Input/InputManager.cpp): a control group of Lodestar's own is set
// on every gameplay mapping of those keys, and ControlMap::ToggleControls turns the group off, so the game does
// not act on them. An input sink reads the presses and does quick loot's part. Nothing in the game is patched.
// Game thread.
namespace Lodestar::QuickLoot::Input
{
    // Finds a control group bit no mapping uses and listens to the input. False, logged, when none is free.
    bool Start();

    // Gives every key back and stops listening.
    void Stop();

    // Takes the keys of Plan(a_activateKb, a_takeAllKb, a_searchKb) from the game (keyboard scan codes;
    // 0 or 0xFF for none); the ones taken before are given back first. Nothing changes when the same keys are
    // taken already.
    void Block(std::uint32_t a_activateKb, std::uint32_t a_takeAllKb, std::uint32_t a_searchKb);

    // Gives the keys back. Idempotent.
    void Unblock();
}
