#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "surfaces/effects/SurvivalLevelRules.h"
#include "surfaces/effects/SurvivalRules.h"

using namespace Lodestar::Effects::Survival;

TEST_CASE("a need's bar is the way from its stage's start to the next")
{
    // CC hunger: 40, 80, 140, 240, 360, most 468.
    const std::vector<float> hunger{ 40, 80, 140, 240, 360 };
    CHECK(Part(180, hunger, 468) == 0.4f);  // Hungry, 140 to 240
    CHECK(Part(140, hunger, 468) == 0.0f);  // just come to it
    CHECK(Part(20, hunger, 468) == 0.5f);   // below the first stage: from 0 to 40
    CHECK(Part(414, hunger, 468) == 0.5f);  // the last stage runs to the most
    CHECK(Part(600, hunger, 468) == 1.0f);
    // Bathing in Skyrim's last tier starts at its most: full.
    const std::vector<float> dirt{ 0.2f, 0.6f, 0.98f, 1.0f };
    CHECK(Part(1.0f, dirt, 1.0f) == 1.0f);
    CHECK_FALSE(Part(5, std::vector<float>{}, 10).has_value());
}

TEST_CASE("the player is warming while the cold value last fell")
{
    Trend cold;
    CHECK_FALSE(cold.Falling());
    cold.See(300);
    CHECK_FALSE(cold.Falling());  // nothing to compare yet
    cold.See(290);
    CHECK(cold.Falling());
    cold.See(290);  // between the mod's updates the value holds, and so does the way it went
    CHECK(cold.Falling());
    cold.See(295);
    CHECK_FALSE(cold.Falling());
}

TEST_CASE("survival rows come first, the needs worst first, then the timed ones soonest first")
{
    std::vector<std::pair<std::string, Place>> rows{
        { "Oakflesh", { false, Need::kHunger, 0, 19 } },
        { "Rockjoint", { true, Need::kDisease, 0, 0 } },
        { "Hungry", { true, Need::kHunger, 3, 0 } },
        { "Poison", { false, Need::kHunger, 0, 7 } },
        { "Fear of Wolves", { true, Need::kFear, 0, 0 } },
        { "Very Cold", { true, Need::kCold, 3, 0 } },
        { "Weakened", { true, Need::kAffliction, 0, 0 } },
        { "Parched", { true, Need::kThirst, 4, 0 } },
        { "Freezing Water", { true, Need::kWater, 6, 0 } },
    };
    std::ranges::stable_sort(rows, [](const auto& a, const auto& b) { return Sooner(a.second, b.second); });
    std::vector<std::string> names;
    for (const auto& row : rows) {
        names.push_back(row.first);
    }
    CHECK(names == std::vector<std::string>{ "Freezing Water", "Parched", "Hungry", "Very Cold", "Weakened", "Rockjoint",
                       "Fear of Wolves", "Poison", "Oakflesh" });
}

TEST_CASE("every known spell is known once, and each need has its name")
{
    std::set<std::pair<std::string, std::uint32_t>> seen;
    for (const Known& known : KnownSpells()) {
        std::string file{ known.spell.file };
        std::ranges::transform(file, file.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        CHECK(seen.insert({ file, known.spell.local }).second);
        CHECK_FALSE(NameOf(known.need).empty());
        if (known.ladder) {
            CHECK(std::ranges::any_of(Ladders(), [&](const Ladder& ladder) { return ladder.need == known.need; }));
        }
    }
    CHECK(NameOf(Need::kDisease) == "disease");
    CHECK(ModeSwitch().local == 0x826);
    CHECK(ModeToggle().local == 0x828);
    CHECK(CcSurvivalActive(false, false, false) == false);
    CHECK(CcSurvivalActive(true, false, false) == true);
    CHECK(CcSurvivalActive(false, true, false) == true);
    CHECK(CcSurvivalActive(false, false, true) == true);
}

TEST_CASE("SurvivalLevel gates level-up and locates StatsMenu sleep check", "[survival]")
{
    using Lodestar::Effects::SurvivalLevel::CanLevelUpNow;
    using Lodestar::Effects::SurvivalLevel::DecodeStaticPatch;
    using Lodestar::Effects::SurvivalLevel::FindStatsMenuSleepCheckOffset;
    using Lodestar::Effects::SurvivalLevel::NeedsSleepToLevelUp;

    CHECK_FALSE(CanLevelUpNow(false, false, false));
    CHECK(CanLevelUpNow(true, false, false));
    CHECK_FALSE(CanLevelUpNow(true, true, false));
    CHECK(CanLevelUpNow(true, true, true));

    CHECK_FALSE(NeedsSleepToLevelUp(false, true, false));
    CHECK_FALSE(NeedsSleepToLevelUp(true, false, false));
    CHECK(NeedsSleepToLevelUp(true, true, false));
    CHECK_FALSE(NeedsSleepToLevelUp(true, true, true));

    // Exact byte shape verified in SkyrimSE.unpacked.exe at 0x1409606BC..0x1409606D6.
    const std::vector<std::uint8_t> code{
        0x90, 0x90,                               // leading padding
        0x84, 0xC0, 0x74, 0x7D,                   // test al, al; je +0x7D
        0xE8, 0xAB, 0xA9, 0x01, 0x00,             // call SurvivalCheck
        0x84, 0xC0, 0x74, 0x10,                   // test al, al; je +0x10
        0x48, 0x8B, 0x05, 0x28, 0x6E, 0x82, 0x02, // mov rax, [PlayerCharacter]
        0xF6, 0x80, 0xE1, 0x0B, 0x00, 0x00, 0x04, // test byte ptr [rax+0xBE1], 4
    };
    const auto off = FindStatsMenuSleepCheckOffset(code);
    REQUIRE(off.has_value());
    CHECK(*off == 6);
    CHECK_FALSE(DecodeStaticPatch(code[*off], code[*off + 1]).has_value());
    CHECK(DecodeStaticPatch(0x30, 0xC0) == std::optional<bool>{ false });
    CHECK(DecodeStaticPatch(0x32, 0xC0) == std::optional<bool>{ false });
    CHECK(DecodeStaticPatch(0xB0, 0x01) == std::optional<bool>{ true });
}
