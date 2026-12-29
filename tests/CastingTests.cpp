#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "surfaces/hud/CastingRules.h"

using namespace Lodestar::CastingRules;

TEST_CASE("spell visual mapping resolves elements, schools, scrolls, and staves")
{
    const auto fire = SpellVisual(kAvResistFire, kAvDestruction, false, false);
    CHECK(fire.icon == "fire");
    CHECK(fire.tone == "fire");

    const auto frost = SpellVisual(kAvResistFrost, kAvDestruction, false, false);
    CHECK(frost.icon == "frost");
    CHECK(frost.tone == "frost");

    const auto shock = SpellVisual(kAvResistShock, kAvDestruction, false, false);
    CHECK(shock.icon == "shock");
    CHECK(shock.tone == "shock");

    const auto conjure = SpellVisual(-1, kAvConjuration, false, false);
    CHECK(conjure.icon == "skill-conjuration");
    CHECK(conjure.tone == "conjure");

    const auto scroll = SpellVisual(kAvResistFire, kAvDestruction, true, false);
    CHECK(scroll.icon == "cat-scrolls");
    CHECK(scroll.tone == "fire");

    const auto staff = SpellVisual(kAvResistShock, kAvDestruction, false, true);
    CHECK(staff.icon == "staff");
    CHECK(staff.tone == "shock");
}

TEST_CASE("casting bar tracks single, dual-cast, ready, channeling, and split-hand spells")
{
    Watch      watch;
    Settings   settings;
    ShoutInput noShout;
    BowInput   noBow;

    // Single right-hand Fireball charging (0.4s left of 1.0s => 60%).
    SpellInput right{
        .active = true,
        .charging = true,
        .remaining = 0.4,
        .chargeTime = 1.0,
        .name = "Fireball",
        .icon = "fire",
        .tone = "fire",
    };
    const auto msg = nlohmann::json::parse(Step(watch, {}, right, noShout, noBow, settings, 10.0));
    CHECK(msg["kind"] == "spell");
    REQUIRE(msg["bars"].size() == 1);
    CHECK(msg["bars"][0]["label"] == "Fireball");
    CHECK(msg["bars"][0]["part"] == 0.6);
    CHECK(msg["bars"][0]["left"] == 0.4);
    CHECK(msg["bars"][0]["ready"] == false);

    // Dual-cast Ice Storm held ready merges into a single DUAL bar.
    SpellInput leftDual{
        .active = true,
        .ready = true,
        .dual = true,
        .name = "Ice Storm",
        .icon = "frost",
        .tone = "frost",
    };
    SpellInput rightDual = leftDual;
    const auto dualMsg = nlohmann::json::parse(Step(watch, leftDual, rightDual, noShout, noBow, settings, 10.1));
    REQUIRE(dualMsg["bars"].size() == 1);
    CHECK(dualMsg["bars"][0]["badge"] == "DUAL");
    CHECK(dualMsg["bars"][0]["ready"] == true);
    CHECK(dualMsg["bars"][0]["part"] == 1.0);

    // Independent dual-hand casting stacks two bars with L and R badges.
    SpellInput leftHeal{
        .active = true,
        .channeling = true,
        .name = "Fast Healing",
        .icon = "skill-restoration",
        .tone = "restore",
    };
    const auto split = nlohmann::json::parse(Step(watch, leftHeal, right, noShout, noBow, settings, 10.2));
    REQUIRE(split["bars"].size() == 2);
    CHECK(split["bars"][0]["badge"] == "L");
    CHECK(split["bars"][0]["channel"] == true);
    CHECK(split["bars"][1]["badge"] == "R");
    CHECK(split["bars"][1]["label"] == "Fireball");
}

TEST_CASE("casting bar segments 1..3 shout words and learns bow full-draw timing")
{
    Watch    watch;
    Settings settings;

    // 3-word shout held at 0.55s (past t1=0.2s, halfway to t2=0.9s => 2 words lit, 3rd segment 50%).
    ShoutInput shout{
        .active = true,
        .held = 0.55,
        .time1 = 0.2,
        .time2 = 0.9,
        .knownWords = 3,
        .name = "Unrelenting Force",
        .words = { "FUS", "RO", "DAH" },
    };
    const auto shoutMsg = nlohmann::json::parse(Step(watch, {}, {}, shout, {}, settings, 20.0));
    CHECK(shoutMsg["kind"] == "shout");
    CHECK(shoutMsg["lit"] == 2);
    CHECK(shoutMsg["ready"] == false);
    REQUIRE(shoutMsg["segs"].size() == 3);
    CHECK(shoutMsg["segs"][0] == 1.0);
    CHECK(shoutMsg["segs"][1] == 1.0);
    CHECK(shoutMsg["segs"][2] == 0.5);

    // Full 3 words at 0.95s => ready=true.
    shout.held = 0.95;
    const auto shoutFull = nlohmann::json::parse(Step(watch, {}, {}, shout, {}, settings, 20.1));
    CHECK(shoutFull["lit"] == 3);
    CHECK(shoutFull["ready"] == true);

    // Bow draw starts, progresses, and hits full draw.
    BowInput bow{ .drawing = true, .full = false, .estDrawTime = 1.0, .name = "Nightingale Bow" };
    const auto draw0 = nlohmann::json::parse(Step(watch, {}, {}, {}, bow, settings, 30.0));
    CHECK(draw0["kind"] == "bow");
    CHECK(draw0["bars"][0]["pct"] == 0);
    const auto drawMid = nlohmann::json::parse(Step(watch, {}, {}, {}, bow, settings, 30.5));
    CHECK(drawMid["bars"][0]["pct"] == 50);
    bow.drawing = false;
    bow.full = true;
    const auto drawFull = nlohmann::json::parse(Step(watch, {}, {}, {}, bow, settings, 30.9));
    CHECK(drawFull["bars"][0]["ready"] == true);
    CHECK(drawFull["bars"][0]["pct"] == 100);

    // Disabling bow draw in settings suppresses the bar.
    settings.bows = false;
    CHECK(Step(watch, {}, {}, {}, bow, settings, 31.0).empty());
}
