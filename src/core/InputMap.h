#pragma once

#include "core/Settings.h"

// The input map's native side: which keyboard keys the player has bound to the menu actions. The pad needs no
// map: the host types it as keys for a menu page (d-pad and left stick the arrows, A Enter, B Escape).
namespace Lodestar::Core::InputMap
{
    // The keys bound to each menu action in the game's controls, as a page names them:
    // { "up": ["KeyW", "ArrowUp"], "down": [...], "left": [...], "right": [...], "accept": [...], "cancel": [...] }.
    // An action with no usable key is left out. Read from the engine each call, so a rebinding is picked up.
    [[nodiscard]] Json MenuKeys();

    // The keyboard keys bound to one of the game's events in one of its input contexts, as a page names them:
    // [ "KeyQ" ]. Empty when the event has no usable key there.
    [[nodiscard]] Json Keys(RE::UserEvents::INPUT_CONTEXT_ID a_context, const RE::BSFixedString& a_event);

    // The gamepad button labels bound to one of the game's events in one of its input contexts: [ "X" ].
    [[nodiscard]] Json GamepadKeys(RE::UserEvents::INPUT_CONTEXT_ID a_context, const RE::BSFixedString& a_event);
}
