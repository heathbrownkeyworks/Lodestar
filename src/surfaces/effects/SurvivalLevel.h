#pragma once

#include "surfaces/effects/SurvivalLevelRules.h"

// Runtime Survival Mode / Survival Control Panel sleep-to-level-up check. Game thread.
namespace Lodestar::Effects::SurvivalLevel
{
    // True when the active survival configuration (vanilla CC Survival Mode, Survival Control Panel hook,
    // or another mod hooking StatsMenu::ProcessMessage) requires sleeping in a bed to level up.
    [[nodiscard]] bool SleepToLevelUpRequired();

    // True when the player is currently sleeping.
    [[nodiscard]] bool IsPlayerSleeping();

    // True when the player has enough XP and is allowed to open the LevelUp menu right now.
    [[nodiscard]] bool CanLevelUpNow();

    // True when the player has enough XP but must sleep in a bed before leveling up.
    [[nodiscard]] bool NeedsSleepToLevelUp();
}
