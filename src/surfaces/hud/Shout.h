#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Shout
{
    // The shout's cooldown gauge: the seconds until the player's voice is back, a gold bar
    // draining into a dragon, in the middle of the screen at the height of the player's frame. Drawn by the
    // "hud" page on the channel "shout" from the player's voice recovery time (ShoutRules). Shown only while the
    // player waits for their voice, and a moment after. Settings section "shout": its switch alone.
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // The surface is on. While it is, the compass draws no shout line of its own. Any thread.
    [[nodiscard]] bool On();

    // Resets cached shout cooldown watch and sent state on save load / new game.
    void Reset();
}
