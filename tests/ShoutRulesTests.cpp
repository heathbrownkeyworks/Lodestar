#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <nlohmann/json.hpp>

#include "surfaces/hud/ShoutRules.h"

using namespace Lodestar::ShoutRules;

namespace
{
    nlohmann::json Parse(const std::string& a_text) { return nlohmann::json::parse(a_text); }

    // Frames a tenth of a second apart, from 100 seconds on the clock.
    struct Frames
    {
        Watch  watch;
        double now = 100.0;

        std::string Next(double a_left, bool a_pressed = false)
        {
            now += 0.1;
            return Step(watch, a_left, now, a_pressed);
        }
    };
}

TEST_CASE("Shout gauge: nothing while the voice is back", "[shout]")
{
    Frames frames;
    CHECK(frames.Next(0.0).empty());
    CHECK(frames.Next(0.005).empty());  // too little to be a wait
}

TEST_CASE("Shout gauge: a wait counts down from the seconds it began with", "[shout]")
{
    Frames frames;
    frames.Next(0.0);
    auto message = Parse(frames.Next(45.0));
    CHECK(message["left"] == 45.0);
    CHECK(message["total"] == 45.0);
    CHECK(message["flash"] == 0);

    message = Parse(frames.Next(31.24));
    CHECK(message["left"] == 31.2);
    CHECK(message["total"] == 45.0);
}

TEST_CASE("Shout gauge: the last moment of a wait is never sent as 0", "[shout]")
{
    Frames frames;
    frames.Next(5.0);
    CHECK(Parse(frames.Next(0.03))["left"] == 0.1);
}

TEST_CASE("Shout gauge: when the voice is back, left 0 for a moment, then nothing", "[shout]")
{
    Frames frames;
    frames.Next(2.0);
    frames.Next(1.0);
    auto message = Parse(frames.Next(0.0));
    CHECK(message["left"] == 0.0);
    CHECK(message["total"] == 2.0);
    for (int i = 0; i < 15; ++i) {
        CHECK_FALSE(frames.Next(0.0).empty());  // 1.6 seconds in
    }
    for (int i = 0; i < 5; ++i) {
        frames.Next(0.0);
    }
    CHECK(frames.Next(0.0).empty());  // past kReadyFor
}

TEST_CASE("Shout gauge: a wait that grows is a new one", "[shout]")
{
    Frames frames;
    frames.Next(20.0);
    frames.Next(12.0, true);  // too soon: counted
    CHECK(Parse(frames.Next(11.9))["flash"] == 1);
    auto message = Parse(frames.Next(45.0));
    CHECK(message["total"] == 45.0);
    CHECK(message["flash"] == 0);
}

TEST_CASE("Shout gauge: a press counts only while the wait runs", "[shout]")
{
    Frames frames;
    CHECK(frames.Next(0.0, true).empty());  // the game shouts
    frames.Next(30.0);
    CHECK(Parse(frames.Next(29.9, true))["flash"] == 1);
    CHECK(Parse(frames.Next(29.8, true))["flash"] == 2);
    CHECK(Parse(frames.Next(29.7))["flash"] == 2);
}

TEST_CASE("Shout gauge: a load screen starts the watch over, with no flare", "[shout]")
{
    Watch watch;
    Step(watch, 10.0, 50.0, false);
    // The game loads a save where the voice is back.
    CHECK(Step(watch, 0.0, 70.0, false).empty());
    // And one where it is not: a wait of its own, at whatever it has left.
    Watch other;
    Step(other, 0.0, 50.0, false);
    auto message = Parse(Step(other, 12.0, 70.0, false));
    CHECK(message["left"] == 12.0);
    CHECK(message["total"] == 12.0);
}

TEST_CASE("Shout gauge: an unreadable time is no wait", "[shout]")
{
    Frames frames;
    CHECK(frames.Next(std::numeric_limits<double>::quiet_NaN()).empty());
    CHECK(frames.Next(-3.0).empty());
}

TEST_CASE("Shout gauge: shown where the game shows its own shout meter", "[shout]")
{
    CHECK(Shown(""));
    CHECK(Shown("All"));
    CHECK(Shown("StealthMode"));
    CHECK(Shown("HorseMode"));
    CHECK_FALSE(Shown("DialogueMode"));
    CHECK_FALSE(Shown("TweenMode"));
    CHECK_FALSE(Shown("BookMode"));
}
