#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Subtitles
{
    // Subtitles: the line an actor speaks, drawn by Lodestar's page in place of the HUD movie's own text
    // (docs/design/01-surface-map.md, section 3). The game still decides when a line shows and when it goes,
    // and its own subtitle options still switch them. Settings section "subtitles".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // Resets any active subtitle card across save loads / new games. Game thread.
    void OnGameMessage(std::uint32_t a_type);
}
