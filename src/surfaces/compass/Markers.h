#pragma once

#include <vector>

#include "surfaces/compass/Marks.h"

// What the game's compass markers are: hooks on the game's HUD marker manager record each marker's reference as
// the game adds it, in the order it then writes them into the HUD movie's CompassTargetDataA, so the compass can
// say the name, distance and height of the one the player faces. They also add a walled city's places while the
// player is outside it. AE only. Facts from Compass Navigation Overhaul (MIT): docs/design/14-compass-hooks.md.
namespace Lodestar::Compass::Markers
{
    // The trampoline room Install needs: SKSE::AllocTrampoline must have set it aside at load.
    [[nodiscard]] std::size_t Room();

    // Patches the game, once for its life, when the runtime is AE and every place patched is as Lodestar knows
    // it. False otherwise, with one line in the log naming what was not, and nothing patched: the compass then
    // works as before, with no details. Game thread.
    bool Install();

    // The hooks always call through; they record only while on. The compass surface turns this on and off with
    // itself, since the patches cannot be taken back.
    void SetRecording(bool a_on);

    // Whether a walled city's places are added while the player is outside it (the "inside" setting).
    void SetInside(bool a_on);

    // What the hooks recorded for the markers the game last gave its movie, in the game's order. Called from the
    // movie's SetCompassMarkers, on the thread that drives the HUD.
    [[nodiscard]] std::vector<Detail> Take();

    // Clears recorded marker details and cached names/objectives on save load / new game.
    void Reset();
}
