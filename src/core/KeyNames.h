#pragma once

#include <cstdint>
#include <string_view>

namespace Lodestar::Core
{
    // The name a page sees for a keyboard key (KeyboardEvent.code, "KeyW", "ArrowUp"), from the scan code the
    // engine's control map holds for it (a DirectInput DIK_ value). Empty for a key with no such name.
    [[nodiscard]] std::string_view KeyName(std::uint32_t a_scanCode);

    // The scan code of the key a page names so, for a key named in the settings file. 0 for no such key.
    [[nodiscard]] std::uint32_t KeyCode(std::string_view a_name);

    // The label of a Skyrim gamepad button code (BSWin32GamepadDevice::Key / controlmap.txt). Empty when unknown.
    [[nodiscard]] std::string_view GamepadButtonName(std::uint32_t a_buttonCode);
}
