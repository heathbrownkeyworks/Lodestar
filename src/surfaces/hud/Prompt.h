#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Prompt
{
    // The activation prompt: what the crosshair is on and what the key would do to it. Drawn by the "hud"
    // page in place of the game's rollover text, from the game's own text and numbers for it, in a small
    // window with what the game does not say (a lock's level, who someone is). The window reaches twice as
    // far as the game's rollover, without the key. Settings section "prompt".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // True when "Stealing requires sneaking" is enabled in prompt settings.
    [[nodiscard]] bool StealRequiresSneaking();
}
