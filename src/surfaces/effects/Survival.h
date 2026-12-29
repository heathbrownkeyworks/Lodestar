#pragma once

#include <string>
#include <vector>

#include "surfaces/effects/SurvivalRules.h"

// The survival rows of the active effects: the needs, afflictions and phobias of the
// survival mods while Survival Mode is on, and any disease the player has. Read from the game's globals and
// the player's active effects only; no Papyrus is touched. Game thread.
namespace Lodestar::Effects::Survival
{
    struct Row
    {
        std::uint32_t        id = 0;  // the spell's FormID
        std::string          name;
        Need                 need = Need::kDisease;
        int                  stage = 0;
        std::optional<float> part;  // how far toward the next stage: the bar, when the need is measured
        bool                 warming = false;  // cold, and the cold value is falling
    };

    // The rows to draw now, one per spell, in no order. Empty with no player.
    std::vector<Row> Read();

    // Resets per-save survival trend state on save load / new game.
    void Reset();
}
