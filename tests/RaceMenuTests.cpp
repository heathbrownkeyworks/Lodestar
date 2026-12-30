#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <vector>

#include "surfaces/racemenu/HeadLookRules.h"
#include "surfaces/racemenu/RaceSelectionRules.h"

using Catch::Approx;
using Lodestar::RaceMenu::RaceSelectionRules::RaceCandidate;
using Lodestar::RaceMenu::RaceSelectionRules::ResolveActiveRaceId;

TEST_CASE("ResolveActiveRaceId prefers the player's live race over a stale equipState flag")
{
    const std::array candidates{
        RaceCandidate{ .id = 0.0, .matchesPlayerRace = false, .isActiveEntry = false, .equipped = true },   // stale Nord
        RaceCandidate{ .id = 1.0, .matchesPlayerRace = true, .isActiveEntry = false, .equipped = false },   // actual race
    };
    const auto picked = ResolveActiveRaceId(candidates);
    REQUIRE(picked.has_value());
    CHECK(*picked == 1.0);
}

TEST_CASE("ResolveActiveRaceId falls back to activeEntry, then equipState, then first race")
{
    const std::array byActive{
        RaceCandidate{ .id = 0.0, .matchesPlayerRace = false, .isActiveEntry = false, .equipped = true },
        RaceCandidate{ .id = 2.0, .matchesPlayerRace = false, .isActiveEntry = true, .equipped = false },
    };
    REQUIRE(ResolveActiveRaceId(byActive).value_or(-1.0) == 2.0);

    const std::array byEquipped{
        RaceCandidate{ .id = 0.0, .matchesPlayerRace = false, .isActiveEntry = false, .equipped = false },
        RaceCandidate{ .id = 3.0, .matchesPlayerRace = false, .isActiveEntry = false, .equipped = true },
    };
    REQUIRE(ResolveActiveRaceId(byEquipped).value_or(-1.0) == 3.0);

    const std::array byFirst{
        RaceCandidate{ .id = 4.0, .matchesPlayerRace = false, .isActiveEntry = false, .equipped = false },
        RaceCandidate{ .id = 5.0, .matchesPlayerRace = false, .isActiveEntry = false, .equipped = false },
    };
    REQUIRE(ResolveActiveRaceId(byFirst).value_or(-1.0) == 4.0);

    const std::vector<RaceCandidate> empty;
    CHECK_FALSE(ResolveActiveRaceId(empty).has_value());
}

TEST_CASE("HeadLookRules::Step maps drag directions and clamps to [-1, 1]")
{
    using namespace Lodestar::RaceMenu::HeadLookRules;

    const HeadLookState start{};
    const auto          right = Step(start, 90.0f, 0.0f);
    CHECK(right.yaw < 0.0f);
    CHECK(right.pitch == 0.0f);

    const auto down = Step(start, 0.0f, 60.0f);
    CHECK(down.yaw == 0.0f);
    CHECK(down.pitch < 0.0f);

    const auto up = Step(start, 0.0f, -60.0f);
    CHECK(up.yaw == 0.0f);
    CHECK(up.pitch > 0.0f);

    const auto clampedLow = Step(start, 10000.0f, 10000.0f);
    CHECK(clampedLow.yaw == -1.0f);
    CHECK(clampedLow.pitch == -1.0f);

    const auto clampedHigh = Step(start, -10000.0f, -10000.0f);
    CHECK(clampedHigh.yaw == 1.0f);
    CHECK(clampedHigh.pitch == 1.0f);
}

TEST_CASE("HeadLookRules::LocalTargetOffset points forward at zero and keeps radius 50")
{
    using namespace Lodestar::RaceMenu::HeadLookRules;

    const auto center = LocalTargetOffset({ 0.0f, 0.0f });
    CHECK(center.x == Approx(0.0f).margin(1e-5f));
    CHECK(center.y == Approx(kTargetDistance).margin(1e-5f));
    CHECK(center.z == Approx(0.0f).margin(1e-5f));

    const auto left = LocalTargetOffset({ -0.5f, 0.0f });
    CHECK(left.x < 0.0f);

    const auto up = LocalTargetOffset({ 0.0f, 0.5f });
    CHECK(up.z > 0.0f);

    for (float y : { -1.0f, -0.4f, 0.0f, 0.3f, 1.0f }) {
        for (float p : { -1.0f, -0.5f, 0.0f, 0.6f, 1.0f }) {
            const auto v = LocalTargetOffset({ y, p });
            const float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
            CHECK(len == Approx(kTargetDistance).margin(1e-4f));
        }
    }
}

TEST_CASE("HeadLookRules::ActorDeltaMatrix is orthonormal and maps +Y to look direction")
{
    using namespace Lodestar::RaceMenu::HeadLookRules;

    for (float y : { 0.0f, 0.5f, -0.7f, 1.1f }) {
        for (float p : { 0.0f, 0.3f, -0.4f, 0.5f }) {
            const auto mat = ActorDeltaMatrix(y, p);
            // mat * (0, 1, 0) == column 1
            const float vx = mat.m[0][1];
            const float vy = mat.m[1][1];
            const float vz = mat.m[2][1];
            CHECK(vx == Approx(std::cos(p) * std::sin(y)).margin(1e-5f));
            CHECK(vy == Approx(std::cos(p) * std::cos(y)).margin(1e-5f));
            CHECK(vz == Approx(std::sin(p)).margin(1e-5f));

            // Orthonormality: M * M^T == I
            for (int r = 0; r < 3; ++r) {
                for (int c = 0; c < 3; ++c) {
                    float dot = 0.0f;
                    for (int k = 0; k < 3; ++k) {
                        dot += mat.m[r][k] * mat.m[c][k];
                    }
                    CHECK(dot == Approx(r == c ? 1.0f : 0.0f).margin(1e-5f));
                }
            }
        }
    }
}

TEST_CASE("HeadLookRules::BoneDeltaAngles tracks offsets from Hold Still origin")
{
    using namespace Lodestar::RaceMenu::HeadLookRules;

    const auto same = BoneDeltaAngles({ 0.4f, -0.2f }, { 0.4f, -0.2f });
    CHECK(same.first == Approx(0.0f).margin(1e-5f));
    CHECK(same.second == Approx(0.0f).margin(1e-5f));

    const auto reset = BoneDeltaAngles({ 0.0f, 0.0f }, { 0.5f, -0.5f });
    CHECK(reset.first == Approx(-0.5f * kBoneMaxYawRad).margin(1e-5f));
    CHECK(reset.second == Approx(0.5f * kBoneMaxPitchRad).margin(1e-5f));
}

TEST_CASE("HeadLookRules::ApplyYawDegrees rotates cleanly and preserves orthonormality")
{
    using namespace Lodestar::RaceMenu::HeadLookRules;

    const std::array<float, 9> identity{ 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f };

    const auto r0 = ApplyYawDegrees(identity, 0.0);
    for (std::size_t i = 0; i < 9; ++i) {
        CHECK(r0[i] == Approx(identity[i]).margin(1e-5f));
    }

    const auto r90 = ApplyYawDegrees(identity, 90.0);
    CHECK(r90[0] == Approx(0.0f).margin(1e-5f));
    CHECK(r90[1] == Approx(-1.0f).margin(1e-5f));
    CHECK(r90[3] == Approx(1.0f).margin(1e-5f));
    CHECK(r90[4] == Approx(0.0f).margin(1e-5f));
    CHECK(r90[8] == Approx(1.0f).margin(1e-5f));

    const auto r180 = ApplyYawDegrees(identity, 180.0);
    CHECK(r180[0] == Approx(-1.0f).margin(1e-5f));
    CHECK(r180[4] == Approx(-1.0f).margin(1e-5f));
    CHECK(r180[8] == Approx(1.0f).margin(1e-5f));

    const auto r360 = ApplyYawDegrees(identity, 360.0);
    for (std::size_t i = 0; i < 9; ++i) {
        CHECK(r360[i] == Approx(identity[i]).margin(1e-5f));
    }
}

TEST_CASE("HeadLookRules::TurnedHeadingRadians rotates clockwise/counter-clockwise and wraps to [0, 2pi) (ISS-0087)")
{
    using namespace Lodestar::RaceMenu::HeadLookRules;
    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kHalfPi = kPi * 0.5f;
    constexpr float kTwoPi = kPi * 2.0f;

    CHECK(TurnedHeadingRadians(0.5f, 0.0) == Approx(0.5f).margin(1e-5f));
    // Positive turned degrees subtract from Skyrim's clockwise heading Z.
    CHECK(TurnedHeadingRadians(kPi, 90.0) == Approx(kHalfPi).margin(1e-5f));
    CHECK(TurnedHeadingRadians(kHalfPi, -90.0) == Approx(kPi).margin(1e-5f));
    // Wraps negative angles cleanly into [0, 2pi).
    CHECK(TurnedHeadingRadians(0.0f, 90.0) == Approx(kPi * 1.5f).margin(1e-5f));
    // Wraps full turns cleanly.
    CHECK(TurnedHeadingRadians(0.25f, 360.0) == Approx(0.25f).margin(1e-5f));
    CHECK(TurnedHeadingRadians(0.25f, -360.0) == Approx(0.25f).margin(1e-5f));
    CHECK(TurnedHeadingRadians(0.0f, -720.0) >= 0.0f);
    CHECK(TurnedHeadingRadians(0.0f, -720.0) < kTwoPi);
}
