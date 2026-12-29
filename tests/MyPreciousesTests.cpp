#include <catch2/catch_test_macros.hpp>

#include "surfaces/inventory/MyPreciousesRules.h"

using namespace Lodestar::MyPreciousesRules;

TEST_CASE("MyPreciouses config parser reads FingerSelector settings and overlays base config")
{
    const Config defaults;
    CHECK_FALSE(defaults.alwaysChooseFinger);
    CHECK(defaults.modifierKey == 42);
    CHECK(defaults.modifierButton == 275);

    const std::string_view baseIni = R"(
; Default configuration
[General]
iExtraRingMode = 0

[FingerSelector]
bAlwaysChooseFinger = 0
iFingerSelectModifierKey = 42 ; Left Shift
iFingerSelectModifierButton = 275 # RB
)";
    const Config parsedBase = ParseConfig(baseIni);
    CHECK(parsedBase == defaults);

    const std::string_view userIni = R"(
[fingerselector]
balwayschoosefinger = true
iFingerSelectModifierKey = 29
iFingerSelectModifierButton = 274
[OtherSection]
iFingerSelectModifierKey = 99
)";
    const Config overlaid = ParseConfig(userIni, parsedBase);
    CHECK(overlaid.alwaysChooseFinger);
    CHECK(overlaid.modifierKey == 29);
    CHECK(overlaid.modifierButton == 274);

    // Invalid values keep base.
    const Config invalid = ParseConfig("[FingerSelector]\nbAlwaysChooseFinger=maybe\niFingerSelectModifierKey=-5\n", overlaid);
    CHECK(invalid == overlaid);
}

TEST_CASE("MyPreciouses gamepad and keyboard labels map SKSE and DirectInput codes")
{
    CHECK(GamepadControlOf(275) == GamepadControl{ "rightShoulder", "RB" });
    CHECK(GamepadControlOf(274) == GamepadControl{ "leftShoulder", "LB" });
    CHECK(GamepadControlOf(280) == GamepadControl{ "leftTrigger", "LT" });
    CHECK(GamepadControlOf(281) == GamepadControl{ "rightTrigger", "RT" });
    CHECK(GamepadControlOf(278) == GamepadControl{ "x", "X" });
    CHECK(GamepadControlOf(999) == GamepadControl{});

    CHECK(KeyboardLabelOf(42) == KeyboardLabel{ "ShiftLeft", "Shift" });
    CHECK(KeyboardLabelOf(54) == KeyboardLabel{ "ShiftRight", "Shift" });
    CHECK(KeyboardLabelOf(29) == KeyboardLabel{ "ControlLeft", "Ctrl" });
    CHECK(KeyboardLabelOf(56) == KeyboardLabel{ "AltLeft", "Alt" });
    CHECK(KeyboardLabelOf(0x12) == KeyboardLabel{ "KeyE", "E" });
    CHECK(KeyboardLabelOf(256) == KeyboardLabel{ "Mouse1", "Mouse1" });
    CHECK(KeyboardLabelOf(263) == KeyboardLabel{ "Mouse8", "Mouse8" });
    CHECK(KeyboardLabelOf(999) == KeyboardLabel{});
}
