#include <limits>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "surfaces/nameplates/Plates.h"

using namespace Lodestar::Nameplates;
using Catch::Approx;

namespace
{
    Who Foe(float a_distance)
    {
        return { .distance = a_distance, .hostile = true, .combat = true };
    }

    struct Plate
    {
        std::uint32_t id;
        float         distance;
        bool          aimed;
    };

    std::vector<std::uint32_t> Ids(const std::vector<Plate>& a_plates)
    {
        std::vector<std::uint32_t> ids;
        for (const Plate& plate : a_plates) {
            ids.push_back(plate.id);
        }
        return ids;
    }
}

TEST_CASE("enemies only have a plate once in combat with the player; allies and passive actors show in combat or under the crosshair")
{
    CHECK(Wanted(Foe(500.0f)));
    CHECK_FALSE(Wanted({ .distance = 500.0f, .hostile = true }));
    CHECK_FALSE(Wanted({ .distance = 500.0f, .hostile = true, .aimed = true }));
    CHECK(Wanted({ .distance = 500.0f, .combat = true }));
    CHECK(Wanted({ .distance = 500.0f, .aimed = true }));
    CHECK_FALSE(Wanted({ .distance = 500.0f }));
}

TEST_CASE("ParseShowMode maps known mode strings and defaults unknown values")
{
    CHECK(ParseShowMode("default") == ShowMode::kDefault);
    CHECK(ParseShowMode("always") == ShowMode::kAlways);
    CHECK(ParseShowMode("combat") == ShowMode::kCombat);
    CHECK(ParseShowMode("hostile") == ShowMode::kHostile);
    CHECK(ParseShowMode("") == ShowMode::kDefault);
    CHECK(ParseShowMode("unknown") == ShowMode::kDefault);
}

TEST_CASE("show mode filters who gets a floating bar")
{
    const Who idleNpc{ .distance = 500.0f };
    const Who aimedNpc{ .distance = 500.0f, .aimed = true };
    const Who combatAlly{ .distance = 500.0f, .combat = true };
    const Who idleFoe{ .distance = 500.0f, .hostile = true };
    const Who combatFoe{ .distance = 500.0f, .hostile = true, .combat = true };
    const Who idleFollower{ .distance = 500.0f, .teammate = true };
    const Who aimedFollower{ .distance = 500.0f, .aimed = true, .teammate = true };
    const Who combatFollower{ .distance = 500.0f, .combat = true, .teammate = true };

    // Always: every nearby living actor within reach.
    const Filter always{ .mode = ShowMode::kAlways, .followers = true };
    CHECK(Wanted(idleNpc, always));
    CHECK(Wanted(aimedNpc, always));
    CHECK(Wanted(combatAlly, always));
    CHECK(Wanted(idleFoe, always));
    CHECK(Wanted(combatFoe, always));
    CHECK(Wanted(idleFollower, always));
    CHECK(Wanted(combatFollower, always));

    // In combat: only actors actively in combat (no idle or aimed-at bystanders).
    const Filter combat{ .mode = ShowMode::kCombat, .followers = true };
    CHECK_FALSE(Wanted(idleNpc, combat));
    CHECK_FALSE(Wanted(aimedNpc, combat));
    CHECK(Wanted(combatAlly, combat));
    CHECK_FALSE(Wanted(idleFoe, combat));
    CHECK(Wanted(combatFoe, combat));
    CHECK_FALSE(Wanted(idleFollower, combat));
    CHECK_FALSE(Wanted(aimedFollower, combat));
    CHECK(Wanted(combatFollower, combat));

    // Hostile only: strictly hostile enemies in combat.
    const Filter hostile{ .mode = ShowMode::kHostile, .followers = true };
    CHECK_FALSE(Wanted(idleNpc, hostile));
    CHECK_FALSE(Wanted(aimedNpc, hostile));
    CHECK_FALSE(Wanted(combatAlly, hostile));
    CHECK_FALSE(Wanted(idleFoe, hostile));
    CHECK(Wanted(combatFoe, hostile));
    CHECK_FALSE(Wanted(idleFollower, hostile));
    CHECK_FALSE(Wanted(aimedFollower, hostile));
    CHECK_FALSE(Wanted(combatFollower, hostile));
}

TEST_CASE("followers toggle hides follower bars in every mode when disabled")
{
    const Who idleFollower{ .distance = 300.0f, .teammate = true };
    const Who aimedFollower{ .distance = 300.0f, .aimed = true, .teammate = true };
    const Who combatFollower{ .distance = 300.0f, .combat = true, .aimed = true, .teammate = true };
    const Who combatFoe{ .distance = 500.0f, .hostile = true, .combat = true };

    for (const ShowMode mode : { ShowMode::kDefault, ShowMode::kAlways, ShowMode::kCombat, ShowMode::kHostile }) {
        const Filter noFollowers{ .mode = mode, .followers = false };
        CHECK_FALSE(Wanted(idleFollower, noFollowers));
        CHECK_FALSE(Wanted(aimedFollower, noFollowers));
        CHECK_FALSE(Wanted(combatFollower, noFollowers));
        CHECK(Wanted(combatFoe, noFollowers));
    }

    const std::vector<Who> all{ combatFollower, combatFoe, aimedFollower };
    CHECK(Choose(all, { .mode = ShowMode::kDefault, .followers = false }) == std::vector<std::size_t>{ 1 });
    CHECK(Choose(all, { .mode = ShowMode::kDefault, .followers = true }) == std::vector<std::size_t>{ 0, 2, 1 });
}

TEST_CASE("the dead, the unloaded, the player and those out of reach have no plate")
{
    Who dead = Foe(500.0f);
    dead.alive = false;
    CHECK_FALSE(Wanted(dead));

    Who unloaded = Foe(500.0f);
    unloaded.loaded = false;
    CHECK_FALSE(Wanted(unloaded));

    Who player = Foe(0.0f);
    player.player = true;
    CHECK_FALSE(Wanted(player));

    CHECK(Wanted(Foe(kReach)));
    CHECK_FALSE(Wanted(Foe(kReach + 1.0f)));
    CHECK_FALSE(Wanted({ .distance = kReach + 1.0f, .aimed = true }));
    CHECK_FALSE(Wanted(Foe(std::numeric_limits<float>::quiet_NaN())));
}

TEST_CASE("the chosen are the aimed one and then the nearest")
{
    const std::vector<Who> all{
        Foe(900.0f),
        { .distance = 300.0f },                  // a bystander
        Foe(200.0f),
        { .distance = 2500.0f, .aimed = true },  // a bystander, aimed at
        { .distance = 600.0f, .combat = true },
    };
    CHECK(Choose(all) == std::vector<std::size_t>{ 3, 2, 4, 0 });
    CHECK(Choose({}).empty());
}

TEST_CASE("no more are followed than kMostTracked, and the aimed one is never the one cut")
{
    std::vector<Who> all;
    for (std::size_t i = 0; i < kMostTracked + 8; ++i) {
        all.push_back(Foe(100.0f + static_cast<float>(i)));
    }
    all.back().aimed = true;

    const auto chosen = Choose(all);
    REQUIRE(chosen.size() == kMostTracked);
    CHECK(chosen[0] == all.size() - 1);
    CHECK(chosen[1] == 0);
    CHECK(chosen.back() == kMostTracked - 2);
}

TEST_CASE("the tone is red for enemies, gray for non-aggressive animals, and green for teammates and friendly NPCs")
{
    CHECK(Tone(true, false, false) == "foe");
    CHECK(Tone(true, true, false) == "friend");
    CHECK(Tone(true, true, true) == "friend");
    CHECK(Tone(false, true, true) == "friend");
    CHECK(Tone(false, true, false) == "friend");
    CHECK(Tone(false, false, false) == "friend");
    CHECK(Tone(false, false, true) == "passive");
}

TEST_CASE("a plate stands over where the game looks at an actor")
{
    const Vec3 point = Above({ 100.0f, 200.0f, 50.0f }, { 104.0f, 198.0f, 165.0f }, 128.0f);
    CHECK(point.x == 104.0f);
    CHECK(point.y == 198.0f);
    CHECK(point.z == 165.0f + kOverLook);
}

TEST_CASE("a looking-at point that cannot be believed gives way to the top of the bound")
{
    const Vec3 feet{ 100.0f, 200.0f, 50.0f };
    const float nan = std::numeric_limits<float>::quiet_NaN();

    for (const Vec3& look : { Vec3{ nan, 0.0f, 0.0f }, Vec3{ 0.0f, 0.0f, 0.0f }, Vec3{ 100.0f, 200.0f, 50.0f + kLookTrust + 1.0f } }) {
        const Vec3 point = Above(feet, look, 140.0f);
        CHECK(point.x == feet.x);
        CHECK(point.y == feet.y);
        CHECK(point.z == feet.z + 140.0f + kOverBound);
    }

    // And a height that cannot be believed gives way to a person's.
    for (const float height : { 0.0f, -5.0f, nan, 99999.0f }) {
        CHECK(Above(feet, { nan, nan, nan }, height).z == feet.z + kHeight + kOverBound);
    }
}

TEST_CASE("a plate is its own size at kFullSizeAt and shrinks far slower than the world")
{
    CHECK(Scale(kFullSizeAt) == Approx(1.0f));
    CHECK(Scale(kFullSizeAt * 2.0f) == Approx(0.7937f).margin(0.001));
    CHECK(Scale(100.0f) == kLargest);
    CHECK(Scale(0.0f) == kLargest);
    CHECK(Scale(kReach) == kSmallest);
    CHECK(Scale(std::numeric_limits<float>::infinity()) == kLargest);

    float last = Scale(1.0f);
    for (float distance = 50.0f; distance <= kReach; distance += 50.0f) {
        CHECK(Scale(distance) <= last);
        last = Scale(distance);
    }
}

TEST_CASE("the camera counts up from the bottom of the view and the page down from the top")
{
    const auto spot = Place(true, 0.25f, 0.9f, kFullSizeAt, false);
    REQUIRE(spot);
    CHECK(spot->x == Approx(0.25f));
    CHECK(spot->y == Approx(0.1f));
    CHECK(spot->scale == Approx(1.0f));
    CHECK_FALSE(spot->barOnly);
}

TEST_CASE("what is behind the camera or off the screen has no plate")
{
    CHECK_FALSE(Place(false, 0.5f, 0.5f, 500.0f, false));
    CHECK_FALSE(Place(true, std::numeric_limits<float>::quiet_NaN(), 0.5f, 500.0f, false));
    CHECK_FALSE(Place(true, 0.5f, 0.5f, std::numeric_limits<float>::infinity(), false));

    // A little past a side or the foot, some of the plate still shows. Past the top, none does.
    CHECK(Place(true, -kPastSide + 0.01f, 0.5f, 500.0f, false));
    CHECK_FALSE(Place(true, -kPastSide - 0.01f, 0.5f, 500.0f, false));
    CHECK(Place(true, 1.0f + kPastSide - 0.01f, 0.5f, 500.0f, false));
    CHECK_FALSE(Place(true, 1.0f + kPastSide + 0.01f, 0.5f, 500.0f, false));
    CHECK(Place(true, 0.5f, -kPastFoot + 0.01f, 500.0f, false));
    CHECK_FALSE(Place(true, 0.5f, -kPastFoot - 0.01f, 500.0f, false));
    CHECK(Place(true, 0.5f, 0.99f, 500.0f, false));
    CHECK_FALSE(Place(true, 0.5f, 1.01f, 500.0f, false));
}

TEST_CASE("a plate far off is the bar alone, unless the crosshair is on it")
{
    CHECK_FALSE(Place(true, 0.5f, 0.5f, kFarFrom, false)->barOnly);
    CHECK(Place(true, 0.5f, 0.5f, kFarFrom + 1.0f, false)->barOnly);
    CHECK_FALSE(Place(true, 0.5f, 0.5f, kFarFrom + 1.0f, true)->barOnly);
}

TEST_CASE("the plates drawn are the aimed one and the nearest, in the order of their ids")
{
    std::vector<Plate> few{ { 30, 900.0f, false }, { 10, 100.0f, false }, { 20, 500.0f, true } };
    Keep(few);
    CHECK(Ids(few) == std::vector<std::uint32_t>{ 10, 20, 30 });

    // Fifteen, the higher the id the nearer, and the farthest of them aimed at.
    std::vector<Plate> many;
    for (std::uint32_t id = 1; id <= 15; ++id) {
        many.push_back({ id, 2000.0f - 100.0f * static_cast<float>(id), id == 1 });
    }
    Keep(many);
    REQUIRE(many.size() == kMostPlates);
    CHECK(Ids(many) == std::vector<std::uint32_t>{ 1, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 });
}

TEST_CASE("a bar is as full as the health is of its most")
{
    CHECK(Share(50.0f, 200.0f) == 0.25f);
    CHECK(Share(250.0f, 200.0f) == 1.0f);
    CHECK(Share(-5.0f, 200.0f) == 0.0f);
    CHECK(Share(50.0f, 0.0f) == 0.0f);
    CHECK(Share(std::numeric_limits<float>::quiet_NaN(), 100.0f) == 0.0f);
}

TEST_CASE("numbers are cut short for the message")
{
    CHECK(Rounded(0.123456f, 4) == 0.1235);
    CHECK(Rounded(0.5f, 4) == 0.5);
    CHECK(Rounded(0.8249f, 2) == 0.82);
    CHECK_FALSE(std::signbit(Rounded(-0.00001f, 4)));
}

TEST_CASE("an actor not asked about yet is not shown, and one seen is")
{
    Sight sight;
    CHECK_FALSE(sight.Shows(7));
    sight.Note(7, false);
    CHECK_FALSE(sight.Shows(7));
    sight.Note(7, true);
    CHECK(sight.Shows(7));
}

TEST_CASE("one miss does not hide a plate, two in a row do, and one sighting brings it back")
{
    Sight sight;
    sight.Note(7, true);
    sight.Note(7, false);
    CHECK(sight.Shows(7));
    sight.Note(7, true);
    sight.Note(7, false);
    CHECK(sight.Shows(7));
    sight.Note(7, false);
    CHECK_FALSE(sight.Shows(7));
    sight.Note(7, false);
    CHECK_FALSE(sight.Shows(7));
    sight.Note(7, true);
    CHECK(sight.Shows(7));
}

TEST_CASE("the actors are asked about in turn, those never asked about first")
{
    Sight                            sight;
    const std::vector<std::uint32_t> ids{ 1, 2, 3, 4, 5 };

    CHECK(sight.Due(ids, 2) == std::vector<std::uint32_t>{ 1, 2 });
    sight.Note(1, true);
    sight.Note(2, true);
    CHECK(sight.Due(ids, 2) == std::vector<std::uint32_t>{ 3, 4 });
    sight.Note(3, true);
    sight.Note(4, true);
    CHECK(sight.Due(ids, 2) == std::vector<std::uint32_t>{ 5, 1 });
    sight.Note(5, true);
    sight.Note(1, true);
    CHECK(sight.Due(ids, 2) == std::vector<std::uint32_t>{ 2, 3 });

    // Someone new goes to the front, and no more are asked about than there are.
    CHECK(sight.Due({ 1, 2, 9 }, 2) == std::vector<std::uint32_t>{ 9, 2 });
    CHECK(sight.Due({ 4 }, 2) == std::vector<std::uint32_t>{ 4 });
    CHECK(sight.Due({}, 2).empty());
}

TEST_CASE("an actor no longer followed is forgotten")
{
    Sight sight;
    sight.Note(1, true);
    sight.Note(2, true);
    sight.Keep({ 2 });
    CHECK_FALSE(sight.Shows(1));
    CHECK(sight.Shows(2));

    sight.Clear();
    CHECK_FALSE(sight.Shows(2));
}
