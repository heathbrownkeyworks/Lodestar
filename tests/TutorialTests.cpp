#include <catch2/catch_test_macros.hpp>

#include "surfaces/tutorial/Model.h"

using namespace Lodestar::Tutorial::Model;

TEST_CASE("Tutorial::Model cleans Scaleform key and gamepad button names", "[tutorial]")
{
    CHECK(CleanButtonName("E") == "E");
    CHECK(CleanButtonName("img://E.png") == "E");
    CHECK(CleanButtonName("img://Mouse1.png.dds") == "LMB");
    CHECK(CleanButtonName("Mouse2") == "RMB");
    CHECK(CleanButtonName("L-Shift") == "Shift");
    CHECK(CleanButtonName("_RB.png") == "360_RB");
    CHECK(CleanButtonName("360_A") == "360_A");
    CHECK(CleanButtonName("PS3_B.png") == "PS3_B");
    CHECK(CleanButtonName("UnknownKey") == "");
}

TEST_CASE("Tutorial::Model parses bracketed control tokens into inline keys with action labels", "[tutorial]")
{
    const auto resolve = [](std::string_view a_control) -> std::string {
        if (a_control == "Activate") {
            return "E";
        }
        if (a_control == "Shout") {
            return "360_RB";
        }
        if (a_control == "Left Attack/Block") {
            return "Mouse1";
        }
        return {};
    };

    const auto lines = ParseLines(
        "Press [Activate] to interact, or [Left Attack/Block] to strike.\r\n\r\n"
        "Use [Shout] to unleash a Word of Power. Keep [UnknownTag] literal.",
        "", resolve);

    REQUIRE(lines.size() == 2);
    REQUIRE(lines[0].size() == 5);
    CHECK(lines[0][0] == "Press ");
    CHECK(lines[0][1] == Lodestar::Core::Json{ { "key", "E" }, { "action", "Activate" } });
    CHECK(lines[0][2] == " to interact, or ");
    CHECK(lines[0][3] == Lodestar::Core::Json{ { "key", "LMB" }, { "action", "Attack / Block" } });
    CHECK(lines[0][4] == " to strike.");

    REQUIRE(lines[1].size() == 3);
    CHECK(lines[1][0] == "Use ");
    CHECK(lines[1][1] == Lodestar::Core::Json{ { "key", "360_RB" }, { "action", "Shout" } });
    CHECK(lines[1][2] == " to unleash a Word of Power. Keep [UnknownTag] literal.");
}

TEST_CASE("Tutorial::Model falls back to Scaleform HTML when ApplyButtonArt already replaced tokens", "[tutorial]")
{
    const auto html =
        "<p><font face='$EverywhereFont'>Press <img src='img://E.png' width='24' height='24'> to take &amp; equip.</font></p>"
        "<p>Hold <img src='img://_RB.png'> to shout.</p>";

    const auto lines = ParseLines("Press  to take & equip.\nHold  to shout.", html, nullptr);
    REQUIRE(lines.size() == 2);
    REQUIRE(lines[0].size() == 3);
    CHECK(lines[0][0] == "Press ");
    CHECK(lines[0][1] == Lodestar::Core::Json{ { "key", "E" } });
    CHECK(lines[0][2] == " to take & equip.");

    REQUIRE(lines[1].size() == 3);
    CHECK(lines[1][0] == "Hold ");
    CHECK(lines[1][1] == Lodestar::Core::Json{ { "key", "360_RB" } });
    CHECK(lines[1][2] == " to shout.");
}

TEST_CASE("Tutorial::Model BuildState fills defaults for empty title and button", "[tutorial]")
{
    const auto state = BuildState("", "Hello Skyrim.", "", "", 7, nullptr);
    CHECK(state["title"] == "Tutorial");
    CHECK(state["button"] == "OK");
    CHECK(state["serial"] == 7);
    REQUIRE(state["lines"].size() == 1);
    CHECK(state["lines"][0][0] == "Hello Skyrim.");
}
