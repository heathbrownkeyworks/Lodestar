#include <catch2/catch_test_macros.hpp>

#include "surfaces/hud/CarryWeightRules.h"

using namespace Lodestar::CarryWeightRules;

TEST_CASE("CarryWeightRules parses visibility modes with always fallback")
{
    CHECK(ParseVisibility("always") == Visibility::kAlways);
    CHECK(ParseVisibility("near") == Visibility::kNear);
    CHECK(ParseVisibility("change") == Visibility::kChange);
    CHECK(ParseVisibility("unknown") == Visibility::kAlways);
}

TEST_CASE("CarryWeightRules always mode reports ratio, warning, and over-encumbered states")
{
    Watch  w;
    Config cfg{ .visibility = Visibility::kAlways, .thresholdPct = 80 };

    auto calm = Evaluate(w, { .carried = 120.0, .max = 300.0, .still = false }, cfg, 1.0);
    REQUIRE(calm);
    CHECK(calm->carried == 120);
    CHECK(calm->max == 300);
    CHECK_FALSE(calm->warn);
    CHECK_FALSE(calm->over);

    auto warn = Evaluate(w, { .carried = 240.0, .max = 300.0, .still = true }, cfg, 1.5);
    REQUIRE(warn);
    CHECK(warn->warn);
    CHECK_FALSE(warn->over);
    CHECK(warn->still);

    auto over = Evaluate(w, { .carried = 305.0, .max = 300.0, .still = true }, cfg, 2.0);
    REQUIRE(over);
    CHECK_FALSE(over->warn);
    CHECK(over->over);
    CHECK_FALSE(over->still);  // over-encumbered stays visible
}

TEST_CASE("CarryWeightRules near and change modes gate visibility")
{
    Watch  w;
    Config nearCfg{ .visibility = Visibility::kNear, .thresholdPct = 75 };
    CHECK_FALSE(Evaluate(w, { .carried = 100.0, .max = 300.0 }, nearCfg, 1.0));
    CHECK(Evaluate(w, { .carried = 225.0, .max = 300.0 }, nearCfg, 1.5));

    Watch  cw;
    Config changeCfg{ .visibility = Visibility::kChange, .thresholdPct = 75 };
    CHECK_FALSE(Evaluate(cw, { .carried = 100.0, .max = 300.0 }, changeCfg, 1.0));
    CHECK(Evaluate(cw, { .carried = 105.0, .max = 300.0 }, changeCfg, 1.2));
    CHECK(Evaluate(cw, { .carried = 105.0, .max = 300.0 }, changeCfg, 2.8));
    CHECK(Evaluate(cw, { .carried = 105.0, .max = 300.0 }, changeCfg, 4.4));
    CHECK(Evaluate(cw, { .carried = 105.0, .max = 300.0 }, changeCfg, 5.0));
    CHECK_FALSE(Evaluate(cw, { .carried = 105.0, .max = 300.0 }, changeCfg, 5.3));
    CHECK(Evaluate(cw, { .carried = 305.0, .max = 300.0 }, changeCfg, 6.0));
}
