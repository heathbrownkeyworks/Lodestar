#include <catch2/catch_test_macros.hpp>

#include "core/KeyNames.h"

using Lodestar::Core::KeyCode;
using Lodestar::Core::KeyName;

TEST_CASE("a key named in the settings file gives its scan code, and no such key gives 0")
{
    CHECK(KeyCode("F1") == 0x3B);
    CHECK(KeyCode("KeyG") == 0x22);
    CHECK(KeyCode(KeyName(0xD3)) == 0xD3);
    CHECK(KeyCode("") == 0);
    CHECK(KeyCode("f1") == 0);
}

TEST_CASE("the keys the game's menus are bound to by default have the names a page sees")
{
    CHECK(KeyName(0x0F) == "Tab");
    CHECK(KeyName(0x1C) == "Enter");
    CHECK(KeyName(0x12) == "KeyE");
    CHECK(KeyName(0x11) == "KeyW");
    CHECK(KeyName(0x1E) == "KeyA");
    CHECK(KeyName(0x1F) == "KeyS");
    CHECK(KeyName(0x20) == "KeyD");
    CHECK(KeyName(0xC8) == "ArrowUp");
    CHECK(KeyName(0xD0) == "ArrowDown");
    CHECK(KeyName(0xCB) == "ArrowLeft");
    CHECK(KeyName(0xCD) == "ArrowRight");
}

TEST_CASE("the first and last keys of the table are found")
{
    CHECK(KeyName(0x01) == "Escape");
    CHECK(KeyName(0xD3) == "Delete");
}

TEST_CASE("a scan code with no key name gives nothing")
{
    CHECK(KeyName(0x00).empty());
    CHECK(KeyName(0x54).empty());
    CHECK(KeyName(0xFF).empty());
    CHECK(KeyName(0x100).empty());
}

TEST_CASE("ISO and special keyboard scan codes round-trip cleanly")
{
    constexpr std::pair<std::uint32_t, std::string_view> kSpecial[] = {
        { 0x56, "IntlBackslash" },
        { 0x73, "IntlRo" },
        { 0x7D, "IntlYen" },
        { 0x8D, "NumpadEqual" },
        { 0xB3, "NumpadComma" },
        { 0xB7, "PrintScreen" },
        { 0xC5, "Pause" },
        { 0xDB, "MetaLeft" },
        { 0xDC, "MetaRight" },
        { 0xDD, "ContextMenu" },
    };
    for (const auto& [code, name] : kSpecial) {
        CHECK(KeyName(code) == name);
        CHECK(KeyCode(name) == code);
    }
}

TEST_CASE("gamepad button codes resolve to readable cap labels")
{
    using Lodestar::Core::GamepadButtonName;
    CHECK(GamepadButtonName(0x0001) == "D-Up");
    CHECK(GamepadButtonName(0x0002) == "D-Down");
    CHECK(GamepadButtonName(0x0004) == "D-Left");
    CHECK(GamepadButtonName(0x0008) == "D-Right");
    CHECK(GamepadButtonName(0x0009) == "LT");
    CHECK(GamepadButtonName(0x000A) == "RT");
    CHECK(GamepadButtonName(0x0010) == "Start");
    CHECK(GamepadButtonName(0x0020) == "Back");
    CHECK(GamepadButtonName(0x0040) == "LS");
    CHECK(GamepadButtonName(0x0080) == "RS");
    CHECK(GamepadButtonName(0x0100) == "LB");
    CHECK(GamepadButtonName(0x0200) == "RB");
    CHECK(GamepadButtonName(0x1000) == "A");
    CHECK(GamepadButtonName(0x2000) == "B");
    CHECK(GamepadButtonName(0x4000) == "X");
    CHECK(GamepadButtonName(0x8000) == "Y");
    CHECK(GamepadButtonName(0x00).empty());
    CHECK(GamepadButtonName(0xFF).empty());
    CHECK(GamepadButtonName(0xFFFF).empty());
}
