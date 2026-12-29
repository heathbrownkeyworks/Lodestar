#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/TdmRules.h"

using Catch::Approx;
using namespace Lodestar::TdmRules;

TEST_CASE("TdmRules::AnchorPoint prefers torso bone, falls back to chest height", "[tdm]")
{
    const Vec3 feet{ 100.0f, 200.0f, 0.0f };
    const Vec3 look{ 100.0f, 200.0f, 120.0f };

    SECTION("uses plausible bone directly")
    {
        const Vec3 bone{ 102.0f, 198.0f, 82.0f };
        const Vec3 pt = AnchorPoint(feet, look, 128.0f, bone);
        CHECK(pt.x == Approx(102.0f));
        CHECK(pt.y == Approx(198.0f));
        CHECK(pt.z == Approx(82.0f));
    }

    SECTION("ignores implausibly far bone and interpolates look point to chest")
    {
        const Vec3 wildBone{ 5000.0f, 200.0f, 0.0f };
        const Vec3 pt = AnchorPoint(feet, look, 128.0f, wildBone);
        CHECK(pt.x == Approx(100.0f));
        CHECK(pt.y == Approx(200.0f));
        CHECK(pt.z == Approx(78.0f));  // 0.65 * 120
    }

    SECTION("falls back to height when bone and look are absent or zero")
    {
        const Vec3 pt = AnchorPoint(feet, Vec3{}, 140.0f, std::nullopt);
        CHECK(pt.x == Approx(100.0f));
        CHECK(pt.y == Approx(200.0f));
        CHECK(pt.z == Approx(84.0f));  // 0.60 * 140
    }

    SECTION("falls back to default height when height is invalid")
    {
        const Vec3 pt = AnchorPoint(feet, Vec3{}, 0.0f, std::nullopt);
        CHECK(pt.z == Approx(kDefaultHeight * 0.6f));
    }
}

TEST_CASE("TdmRules::PlaceReticle converts screen space and rejects off-screen/behind points", "[tdm]")
{
    SECTION("valid front point flips y to top-down and scales by distance")
    {
        const auto spot = PlaceReticle(true, 0.6f, 0.3f, 700.0f);
        REQUIRE(spot.has_value());
        CHECK(spot->x == Approx(0.6f));
        CHECK(spot->y == Approx(0.7f));
        CHECK(spot->scale == Approx(1.0f));
    }

    SECTION("rejects behind camera or past screen margin")
    {
        CHECK_FALSE(PlaceReticle(false, 0.5f, 0.5f, 500.0f).has_value());
        CHECK_FALSE(PlaceReticle(true, -0.2f, 0.5f, 500.0f).has_value());
        CHECK_FALSE(PlaceReticle(true, 0.5f, 1.2f, 500.0f).has_value());
    }

    SECTION("clamps reticle scale cleanly across near and far ranges")
    {
        CHECK(Scale(50.0f) == Approx(kLargest));
        CHECK(Scale(5000.0f) == Approx(kSmallest));
    }
}

TEST_CASE("TdmRules::Tone classifies teammate, hostile, and calm", "[tdm]")
{
    CHECK(Tone(true, false) == "foe");
    CHECK(Tone(false, true) == "friend");
    CHECK(Tone(true, true) == "friend");
    CHECK(Tone(false, false) == "calm");
}
