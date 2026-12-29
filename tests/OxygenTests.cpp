#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <nlohmann/json.hpp>

#include "surfaces/hud/OxygenRules.h"

using Lodestar::OxygenRules::Reading;
using Lodestar::OxygenRules::Shown;
using Lodestar::OxygenRules::Step;
using Lodestar::OxygenRules::Watch;

TEST_CASE("oxygen meter stays hidden above water and tracks countdown while submerged")
{
    Watch   watch;
    Reading in{ .underwater = false, .left = 20.0, .gmstMax = 20.0, .waterbreathing = false };
    CHECK(Step(watch, in, 10.0, false).empty());

    // Dive starts: bar shows immediately at ~70% remaining.
    in.underwater = true;
    in.left = 14.0;
    const auto raw = Step(watch, in, 10.1, false);
    REQUIRE_FALSE(raw.empty());
    const auto msg = nlohmann::json::parse(raw);
    CHECK(msg["part"] == 0.7);
    CHECK(msg["left"] == 14);
    CHECK(msg["max"] == 20);
    CHECK(msg["low"] == false);
    CHECK(msg["wb"] == false);
    CHECK(msg["refilling"] == false);

    // Below 25% triggers low-breath warning.
    in.left = 4.0;
    const auto lowMsg = nlohmann::json::parse(Step(watch, in, 10.2, false));
    CHECK(lowMsg["part"] == 0.2);
    CHECK(lowMsg["left"] == 4);
    CHECK(lowMsg["low"] == true);
}

TEST_CASE("oxygen meter latches modded max breath above water and fades cleanly after surfacing")
{
    Watch   watch;
    Reading in{ .underwater = false, .left = 40.0, .gmstMax = 20.0, .waterbreathing = false };
    CHECK(Step(watch, in, 1.0, false).empty());

    // Diving with 20s left out of latched 40s max is 50%.
    in.underwater = true;
    in.left = 20.0;
    const auto dive = nlohmann::json::parse(Step(watch, in, 1.1, false));
    CHECK(dive["max"] == 40);
    CHECK(dive["part"] == 0.5);

    // Surfacing while refilling stays visible with refilling=true.
    in.underwater = false;
    in.left = 30.0;
    const auto refill = nlohmann::json::parse(Step(watch, in, 1.2, false));
    CHECK(refill["refilling"] == true);
    CHECK(refill["part"] == 0.75);

    // Full breath holds briefly during grace window, then clears.
    in.left = 40.0;
    CHECK_FALSE(Step(watch, in, 1.3, false).empty());
    CHECK(Step(watch, in, 2.1, false).empty());
}

TEST_CASE("oxygen meter respects the waterbreathing toggle and HUD modes")
{
    Watch   watch;
    Reading in{ .underwater = true, .left = 20.0, .gmstMax = 20.0, .waterbreathing = true };

    // Default off: hidden when waterbreathing is active.
    CHECK(Step(watch, in, 5.0, false).empty());

    // Opt-in on: shows endless waterbreathing state.
    const auto wb = nlohmann::json::parse(Step(watch, in, 5.1, true));
    CHECK(wb["wb"] == true);
    CHECK(wb["low"] == false);
    CHECK(wb["part"] == 1.0);

    CHECK(Shown("All"));
    CHECK(Shown("Swimming"));
    CHECK_FALSE(Shown("DialogueMode"));
    CHECK_FALSE(Shown("TweenMode"));
}

TEST_CASE("oxygen meter guards non-finite left and gmstMax without poisoning max or emitting null JSON")
{
    Watch   watch;
    Reading bad{ .underwater = true, .left = std::numeric_limits<double>::infinity(), .gmstMax = std::numeric_limits<double>::quiet_NaN(), .waterbreathing = false };
    const auto raw1 = Step(watch, bad, 1.0, false);
    if (!raw1.empty()) {
        const auto msg = nlohmann::json::parse(raw1);
        CHECK(msg["part"].is_number());
    }
    Reading good{ .underwater = true, .left = 10.0, .gmstMax = 20.0, .waterbreathing = false };
    const auto raw2 = Step(watch, good, 1.1, false);
    REQUIRE_FALSE(raw2.empty());
    const auto msg2 = nlohmann::json::parse(raw2);
    CHECK(msg2["part"] == 0.5);
    CHECK(msg2["max"] == 20);
}
