#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

#include "core/Stillness.h"
#include "surfaces/compass/Marks.h"

using namespace Lodestar::Stillness;
using Catch::Matchers::WithinAbs;

namespace
{
    constexpr double kFrame = 1.0 / 60.0;

    // The camera turned a_degrees about the up axis.
    std::array<float, 9> Turned(double a_degrees)
    {
        const double r = a_degrees * 3.14159265358979323846 / 180.0;
        const auto   c = static_cast<float>(std::cos(r));
        const auto   s = static_cast<float>(std::sin(r));
        return { c, -s, 0, s, c, 0, 0, 0, 1 };
    }

    Pose At(float a_x, double a_degrees = 0.0)
    {
        Pose pose;
        pose.at = { a_x, 0, 0 };
        pose.turn = Turned(a_degrees);
        return pose;
    }

    // a_seconds of frames with the pose and engagement unchanged.
    void Stand(Watch& a_watch, const Pose& a_pose, double a_seconds, bool a_engaged = false)
    {
        for (double t = 0.0; t < a_seconds - 1e-9; t += kFrame) {
            a_watch.Sample(a_pose, kFrame, a_engaged);
        }
    }
}

TEST_CASE("the angle between two rotations")
{
    CHECK_THAT(Between(Turned(0), Turned(0)), WithinAbs(0.0, 0.05));
    CHECK_THAT(Between(Turned(10), Turned(40)), WithinAbs(30.0, 0.05));
    CHECK_THAT(Between(Turned(-1), Turned(1)), WithinAbs(2.0, 0.05));
    CHECK_THAT(Between(Turned(0), Turned(180)), WithinAbs(180.0, 0.05));
}

TEST_CASE("the player is still once nothing has moved for the hold")
{
    Watch watch;
    CHECK_FALSE(watch.Still());
    Stand(watch, At(0), kHold - 0.5);
    CHECK_FALSE(watch.Still());
    Stand(watch, At(0), 0.6);
    CHECK(watch.Still());
}

TEST_CASE("a step or a turn ends the stillness at once, and the hold starts over")
{
    Watch watch;
    Stand(watch, At(0), kHold + 1);
    REQUIRE(watch.Still());
    watch.Sample(At(static_cast<float>(kStep + 1)), kFrame, false);
    CHECK_FALSE(watch.Still());
    Stand(watch, At(static_cast<float>(kStep + 1)), kHold + 0.1);
    REQUIRE(watch.Still());
    watch.Sample(At(static_cast<float>(kStep + 1), kTurn + 0.5), kFrame, false);
    CHECK_FALSE(watch.Still());
}

TEST_CASE("a sway that stays within the step and the turn is standing still")
{
    Watch watch;
    for (int i = 0; i < 400; ++i) {
        const double wave = std::sin(i * 0.1);
        watch.Sample(At(static_cast<float>(wave * kStep * 0.8), wave * kTurn * 0.8), kFrame, false);
    }
    CHECK(watch.Still());
}

TEST_CASE("a slow drift adds up to a step: it is measured from where the stillness began")
{
    Watch watch;
    float x = 0;
    bool  still = false;
    for (int i = 0; i < 600; ++i) {
        x += 0.05f;  // three units a second: never near the step from one frame to the next
        watch.Sample(At(x), kFrame, false);
        still = still || watch.Still();
    }
    // Over ten seconds the drift crossed the step about every 2.7 seconds, short of the hold each time.
    CHECK_FALSE(still);
}

TEST_CASE("ready for a fight keeps the player from counting as still")
{
    Watch watch;
    Stand(watch, At(0), kHold * 2, true);
    CHECK_FALSE(watch.Still());
    Stand(watch, At(0), kHold + 0.1, false);
    CHECK(watch.Still());
    watch.Sample(At(0), kFrame, true);
    CHECK_FALSE(watch.Still());
}

TEST_CASE("a long frame counts as a short one, and a frame of no time counts nothing")
{
    Watch watch;
    watch.Sample(At(0), 0.0, false);
    watch.Sample(At(0), 30.0, false);  // after a load screen
    CHECK_FALSE(watch.Still());
    watch.Sample(At(0), -1.0, false);
    watch.Sample(At(0), std::nan(""), false);
    CHECK_FALSE(watch.Still());
}

TEST_CASE("a pose the game gives as nonsense counts as a move")
{
    Watch watch;
    Stand(watch, At(0), kHold + 0.1);
    REQUIRE(watch.Still());
    watch.Sample(At(std::nanf("")), kFrame, false);
    CHECK_FALSE(watch.Still());
}

TEST_CASE("the compass's message says still only while it holds")
{
    using namespace Lodestar::Compass;
    Reading reading;
    reading.heading = 24;
    reading.strip = true;
    CHECK(Text(reading).find("still") == std::string::npos);
    reading.still = true;
    CHECK(Text(reading).find("\"still\":true") != std::string::npos);
    Reading moving = reading;
    moving.still = false;
    CHECK_FALSE(moving == reading);
}
