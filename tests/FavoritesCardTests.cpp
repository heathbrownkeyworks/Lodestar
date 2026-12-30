#include <catch2/catch_test_macros.hpp>

#include <array>
#include <vector>

#include "surfaces/favorites/CardRules.h"

using namespace Lodestar::FavoritesCardRules;

TEST_CASE("FavoritesCardRules expands spell and effect description placeholders")
{
    CHECK(FormatEffectDescription("Deals <mag> points of fire damage per second for <dur> seconds.", 8.0f, 5, 0) ==
          "Deals 8 points of fire damage per second for 5 seconds.");
    CHECK(FormatEffectDescription("Targets in a <AREA> foot radius take <MAG> frost damage for <DUR>s.", 12.5f, 3, 15) ==
          "Targets in a 15 foot radius take 12.5 frost damage for 3s.");
    CHECK(FormatEffectDescription("Heals <font color='#00ff00'><mag></font> points.", 25.02f, 0, 0) ==
          "Heals <font color='#00ff00'>25</font> points.");
    CHECK(FormatEffectDescription("  Plain effect text.  ", 0.0f, 0, 0) == "Plain effect text.");
    CHECK(FormatEffectDescription("", 10.0f, 5, 0).empty());
}

TEST_CASE("FavoritesCardRules joins unique non-empty effect lines")
{
    const std::vector<std::string> lines{
        "Deals 8 fire damage.",
        "",
        "   ",
        "Deals 8 fire damage.",
        "Targets on fire take extra damage.",
    };
    CHECK(JoinEffects(lines) == "Deals 8 fire damage. Targets on fire take extra damage.");
}

TEST_CASE("FavoritesCardRules maps Skyrim ActorValue codes to school and skill names")
{
    CHECK(MagicSchoolName(18) == "Alteration");
    CHECK(MagicSchoolName(19) == "Conjuration");
    CHECK(MagicSchoolName(20) == "Destruction");
    CHECK(MagicSchoolName(21) == "Illusion");
    CHECK(MagicSchoolName(22) == "Restoration");
    CHECK(MagicSchoolName(0).empty());

    CHECK(CombatSkillName(6) == "One-Handed");
    CHECK(CombatSkillName(7) == "Two-Handed");
    CHECK(CombatSkillName(8) == "Archery");
    CHECK(CombatSkillName(9) == "Block");
    CHECK(CombatSkillName(11) == "Heavy Armor");
    CHECK(CombatSkillName(12) == "Light Armor");
    CHECK(CombatSkillName(18).empty());
}

TEST_CASE("FavoritesCardRules formats shout cooldown strings")
{
    const std::array<float, 3> fus{ 15.0f, 20.0f, 45.0f };
    CHECK(FormatShoutCooldowns(fus) == "15,20,45");

    const std::array<float, 3> zero{ 0.0f, 0.0f, 0.0f };
    CHECK(FormatShoutCooldowns(zero).empty());
}
