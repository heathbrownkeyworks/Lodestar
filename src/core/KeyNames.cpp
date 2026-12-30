#include "core/KeyNames.h"

#include <algorithm>
#include <iterator>

namespace Lodestar::Core
{
    namespace
    {
        struct Key
        {
            std::uint32_t    scanCode;
            std::string_view name;
        };

        // In scan code order.
        constexpr Key kKeys[] = {
            { 0x01, "Escape" },
            { 0x02, "Digit1" },
            { 0x03, "Digit2" },
            { 0x04, "Digit3" },
            { 0x05, "Digit4" },
            { 0x06, "Digit5" },
            { 0x07, "Digit6" },
            { 0x08, "Digit7" },
            { 0x09, "Digit8" },
            { 0x0A, "Digit9" },
            { 0x0B, "Digit0" },
            { 0x0C, "Minus" },
            { 0x0D, "Equal" },
            { 0x0E, "Backspace" },
            { 0x0F, "Tab" },
            { 0x10, "KeyQ" },
            { 0x11, "KeyW" },
            { 0x12, "KeyE" },
            { 0x13, "KeyR" },
            { 0x14, "KeyT" },
            { 0x15, "KeyY" },
            { 0x16, "KeyU" },
            { 0x17, "KeyI" },
            { 0x18, "KeyO" },
            { 0x19, "KeyP" },
            { 0x1A, "BracketLeft" },
            { 0x1B, "BracketRight" },
            { 0x1C, "Enter" },
            { 0x1D, "ControlLeft" },
            { 0x1E, "KeyA" },
            { 0x1F, "KeyS" },
            { 0x20, "KeyD" },
            { 0x21, "KeyF" },
            { 0x22, "KeyG" },
            { 0x23, "KeyH" },
            { 0x24, "KeyJ" },
            { 0x25, "KeyK" },
            { 0x26, "KeyL" },
            { 0x27, "Semicolon" },
            { 0x28, "Quote" },
            { 0x29, "Backquote" },
            { 0x2A, "ShiftLeft" },
            { 0x2B, "Backslash" },
            { 0x2C, "KeyZ" },
            { 0x2D, "KeyX" },
            { 0x2E, "KeyC" },
            { 0x2F, "KeyV" },
            { 0x30, "KeyB" },
            { 0x31, "KeyN" },
            { 0x32, "KeyM" },
            { 0x33, "Comma" },
            { 0x34, "Period" },
            { 0x35, "Slash" },
            { 0x36, "ShiftRight" },
            { 0x37, "NumpadMultiply" },
            { 0x38, "AltLeft" },
            { 0x39, "Space" },
            { 0x3A, "CapsLock" },
            { 0x3B, "F1" },
            { 0x3C, "F2" },
            { 0x3D, "F3" },
            { 0x3E, "F4" },
            { 0x3F, "F5" },
            { 0x40, "F6" },
            { 0x41, "F7" },
            { 0x42, "F8" },
            { 0x43, "F9" },
            { 0x44, "F10" },
            { 0x45, "NumLock" },
            { 0x46, "ScrollLock" },
            { 0x47, "Numpad7" },
            { 0x48, "Numpad8" },
            { 0x49, "Numpad9" },
            { 0x4A, "NumpadSubtract" },
            { 0x4B, "Numpad4" },
            { 0x4C, "Numpad5" },
            { 0x4D, "Numpad6" },
            { 0x4E, "NumpadAdd" },
            { 0x4F, "Numpad1" },
            { 0x50, "Numpad2" },
            { 0x51, "Numpad3" },
            { 0x52, "Numpad0" },
            { 0x53, "NumpadDecimal" },
            { 0x56, "IntlBackslash" },
            { 0x57, "F11" },
            { 0x58, "F12" },
            { 0x73, "IntlRo" },
            { 0x7D, "IntlYen" },
            { 0x8D, "NumpadEqual" },
            { 0x9C, "NumpadEnter" },
            { 0x9D, "ControlRight" },
            { 0xB3, "NumpadComma" },
            { 0xB5, "NumpadDivide" },
            { 0xB7, "PrintScreen" },
            { 0xB8, "AltRight" },
            { 0xC5, "Pause" },
            { 0xC7, "Home" },
            { 0xC8, "ArrowUp" },
            { 0xC9, "PageUp" },
            { 0xCB, "ArrowLeft" },
            { 0xCD, "ArrowRight" },
            { 0xCF, "End" },
            { 0xD0, "ArrowDown" },
            { 0xD1, "PageDown" },
            { 0xD2, "Insert" },
            { 0xD3, "Delete" },
            { 0xDB, "MetaLeft" },
            { 0xDC, "MetaRight" },
            { 0xDD, "ContextMenu" },
        };
    }

    std::string_view KeyName(std::uint32_t a_scanCode)
    {
        const auto it = std::ranges::lower_bound(kKeys, a_scanCode, {}, &Key::scanCode);
        return it != std::end(kKeys) && it->scanCode == a_scanCode ? it->name : std::string_view{};
    }

    std::uint32_t KeyCode(std::string_view a_name)
    {
        const auto it = std::ranges::find(kKeys, a_name, &Key::name);
        return it != std::end(kKeys) ? it->scanCode : 0;
    }

    std::string_view GamepadButtonName(std::uint32_t a_buttonCode)
    {
        switch (a_buttonCode) {
        case 0x0001: return "D-Up";
        case 0x0002: return "D-Down";
        case 0x0004: return "D-Left";
        case 0x0008: return "D-Right";
        case 0x0009: return "LT";
        case 0x000A: return "RT";
        case 0x0010: return "Start";
        case 0x0020: return "Back";
        case 0x0040: return "LS";
        case 0x0080: return "RS";
        case 0x0100: return "LB";
        case 0x0200: return "RB";
        case 0x1000: return "A";
        case 0x2000: return "B";
        case 0x4000: return "X";
        case 0x8000: return "Y";
        default: return {};
        }
    }
}
