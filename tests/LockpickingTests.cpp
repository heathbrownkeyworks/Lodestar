#include <catch2/catch_test_macros.hpp>

#include "surfaces/lockpicking/Model.h"

using namespace Lodestar::Lockpicking::Model;

TEST_CASE("Lockpicking Model maps difficulty levels to gems and labels", "[lockpicking]")
{
    CHECK(DifficultyOf(0).id == "novice");
    CHECK(DifficultyOf(0).label == "Novice");
    CHECK(DifficultyOf(1).id == "apprentice");
    CHECK(DifficultyOf(2).id == "adept");
    CHECK(DifficultyOf(3).id == "expert");
    CHECK(DifficultyOf(4).id == "master");
    CHECK(DifficultyOf(99).label == "Locked");
}

TEST_CASE("Lockpicking Model clamps angles (both signs) and normalizes stress", "[lockpicking]")
{
    CHECK(ClampPickAngle(-120.0f) == -90.0);
    CHECK(ClampPickAngle(120.0f) == 90.0);
    CHECK(ClampPickAngle(34.56f) == 34.6);

    CHECK(ClampLockAngle(-10.0f) == 10.0);
    CHECK(ClampLockAngle(-45.24f) == 45.2);
    CHECK(ClampLockAngle(110.0f) == 90.0);
    CHECK(ClampLockAngle(45.24f) == 45.2);

    CHECK(ComputeStress(0.0, 2.1f) == 0.0);
    CHECK(ComputeStress(1.05, 2.1f) == 0.5);
    CHECK(ComputeStress(2.1, 2.1f) == 1.0);
    CHECK(ComputeStress(5.0, 2.1f) == 1.0);
}

TEST_CASE("PickDamageTracker climbs smoothly while straining against Skyrim break budget", "[lockpicking]")
{
    PickDamageTracker tracker;
    tracker.Reset();

    // Opening / intro with 2.1s Novice budget -> 0% stress, not straining.
    auto s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.05, .init3D = true, .inIntro = true });
    CHECK(s.stress == 0.0);
    CHECK_FALSE(s.straining);

    // Resting / moving pick freely -> still 0% stress, not straining.
    s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.1, .init3D = true });
    CHECK(s.stress == 0.0);
    CHECK_FALSE(s.straining);

    // Turning cylinder smoothly inside sweet spot (turningLock = true, tensionSound = false) -> still 0%, steady.
    s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.2, .lockDeg = 35.0, .turningLock = true });
    CHECK(s.stress == 0.0);
    CHECK_FALSE(s.straining);

    // Cylinder jams: turningLock && tensionSound -> stress climbs smoothly in 0.21s steps (= 10% per step of 2.1s).
    s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.21, .lockDeg = 35.0, .turningLock = true, .tensionSound = true });
    CHECK(s.straining);
    CHECK(s.stress == 0.1);

    s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.21, .lockDeg = 35.0, .turningLock = true, .tensionSound = true });
    CHECK(s.straining);
    CHECK(s.stress == 0.2);

    // Player releases Turn Lock: straining stops immediately while 20% accumulated wear remains visible.
    s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.2, .lockDeg = 0.0, .turningLock = false, .tensionSound = false });
    CHECK_FALSE(s.straining);
    CHECK(s.stress == 0.2);

    // Straining resumes from 20% and climbs toward 99% cap until Skyrim triggers pickBreak.
    for (int i = 0; i < 10; ++i) {
        s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.21, .lockDeg = 12.0, .turningLock = true, .tensionSound = true });
    }
    CHECK(s.straining);
    CHECK(s.stress == 0.99);

    // Pick breaks -> hits 100%, then fresh pick resets cleanly to 0%.
    s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.016, .inBreakAnim = true });
    CHECK_FALSE(s.straining);
    CHECK(s.stress == 1.0);

    s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.016, .brokenCount = 1, .inIntro = true });
    CHECK_FALSE(s.straining);
    CHECK(s.stress == 0.0);

    s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.016, .brokenCount = 1 });
    CHECK_FALSE(s.straining);
    CHECK(s.stress == 0.0);
}

TEST_CASE("PickDamageTracker keeps Skeleton Key at 0% stress while still reporting resistance", "[lockpicking]")
{
    PickDamageTracker tracker;
    tracker.Reset();

    auto s = tracker.Update({ .pickBreakSeconds = 2.1f, .dtSeconds = 0.2, .turningLock = true, .tensionSound = true, .skeletonKey = true });
    CHECK(s.straining);
    CHECK(s.stress == 0.0);
}

TEST_CASE("Lockpicking Model produces tactile stress labels and quantizes frames", "[lockpicking]")
{
    CHECK(StressLabel(0.0, false, 0.0, false, false) == "Steady");
    CHECK(StressLabel(0.0, false, 24.0, false, false) == "Turning Cylinder");
    CHECK(StressLabel(0.15, true, 12.0, false, false) == "Resistance");
    CHECK(StressLabel(0.5, true, 12.0, false, false) == "Straining");
    CHECK(StressLabel(0.85, true, 12.0, false, false) == "Critical — Pick Bending!");
    CHECK(StressLabel(0.5, false, 0.0, false, false) == "Worn");
    CHECK(StressLabel(0.85, false, 0.0, false, false) == "Fragile — Almost Snapped");
    CHECK(StressLabel(0.0, false, 0.0, true, false) == "Skeleton Key — Unbreakable");
    CHECK(StressLabel(0.0, true, 12.0, true, false) == "Resistance — Adjust Pick");
    CHECK(StressLabel(0.9, false, 90.0, false, true) == "Lock Opened");

    const auto a = Quantize(12.01, 0.0, 0.0, false, 14, 0, false, false, false, 64, 0.5, false, true, true);
    const auto b = Quantize(12.04, 0.0, 0.0, false, 14, 0, false, false, false, 64, 0.5, false, true, true);
    const auto c = Quantize(12.04, 0.0, 0.0, true, 14, 0, false, false, false, 64, 0.5, false, true, true);
    CHECK(a == b);
    CHECK(a != c);
}
