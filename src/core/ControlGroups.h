#pragma once

// The control group bits Lodestar puts on the game's mappings to take keys from it (quick loot's keys, the cheat
// keys). A bit is handed to one caller at a time: one that a caller holds counts as taken even before any mapping
// carries it, so two callers never get the same bit. Game thread.
namespace Lodestar::Core::ControlGroups
{
    // A bit no mapping of any input context carries and no caller holds, from bit 12 to 30. kNone when none is
    // free or the game's control map is not there.
    [[nodiscard]] RE::UserEvents::USER_EVENT_FLAG Reserve();

    // Gives back a bit Reserve handed out, for another caller to have. kNone does nothing.
    void Release(RE::UserEvents::USER_EVENT_FLAG a_bit);
}
