#include <catch2/catch_test_macros.hpp>

#include <limits>

#include "surfaces/magic/Rules.h"

using namespace Lodestar::MagicRules;

// The flags are the game's for the magic menu's categories (SkyUI's Inventory.as, FILTERFLAG_MAGIC_*). The
// names are the game's own, most of them from a list a game sent: the player's spells, powers and abilities.
namespace
{
    constexpr std::uint32_t kFavorites = 0x1;
    constexpr std::uint32_t kAlteration = 0x2;
    constexpr std::uint32_t kIllusion = 0x4;
    constexpr std::uint32_t kDestruction = 0x8;
    constexpr std::uint32_t kConjuration = 0x10;
    constexpr std::uint32_t kRestoration = 0x20;
    constexpr std::uint32_t kShouts = 0x40;
    constexpr std::uint32_t kPowers = 0x80;
    constexpr std::uint32_t kActiveEffects = 0x100;
}

TEST_CASE("the spells, powers and shouts the player knows are sent")
{
    CHECK(Listed(kIllusion, "Pay Attention, Remi"));
    CHECK(Listed(kDestruction | kFavorites, "Flames"));
    CHECK(Listed(kAlteration, "Candlelight"));
    CHECK(Listed(kConjuration, "Conjure Familiar"));
    CHECK(Listed(kRestoration | kFavorites, "Healing"));
    CHECK(Listed(kPowers, "Battle Cry"));  // the race's
    CHECK(Listed(kPowers, "Summon Arvak"));  // a DLC's
    CHECK(Listed(kPowers, "Effigy: Save Spawn Spot"));  // a mod's, meant to be cast
    CHECK(Listed(kPowers | kFavorites, "Horde: Follow"));
    CHECK(Listed(kShouts | kFavorites, "Unrelenting Force"));
    CHECK(Listed(0xffffffff, "Listed under everything"));
}

TEST_CASE("an active effect the game lists is sent")
{
    CHECK(Listed(kActiveEffects, "Child of the Sky"));
}

TEST_CASE("an ability, listed under no category, is not sent")
{
    CHECK_FALSE(Listed(0, "Nord Ancestry"));  // the race's
    CHECK_FALSE(Listed(0, "1stPCheckSpell"));
    CHECK_FALSE(Listed(0, "Hunger Controller Spell"));
    CHECK_FALSE(Listed(0, "Combat Heal Rate"));
    CHECK_FALSE(Listed(0, "Well Fed Controller Spell"));
}

TEST_CASE("an entry with no name is not sent, whatever it is listed under")
{
    CHECK_FALSE(Listed(0, ""));
    CHECK_FALSE(Listed(kDestruction, ""));
    CHECK_FALSE(Listed(kActiveEffects, ""));
}

TEST_CASE("ResolveRow falls back to GFx object fields without exposing hidden abilities")
{
    // Standard spell uses dataFilter and dataName directly.
    const auto standard = ResolveRow(kDestruction, kActiveEffects, "Flames", "ObjText", "CardName");
    CHECK(standard.filter == kDestruction);
    CHECK(standard.name == "Flames");

    // Empty dataName falls back to objText.
    const auto textFallback = ResolveRow(kActiveEffects, 0, "", "Blessing of Talos", "Talos");
    CHECK(textFallback.filter == kActiveEffects);
    CHECK(textFallback.name == "Blessing of Talos");

    // Empty dataName and objText on an active effect falls back to objCardName.
    const auto cardFallback = ResolveRow(kActiveEffects, 0, "", "", "The Lover Stone");
    CHECK(cardFallback.filter == kActiveEffects);
    CHECK(cardFallback.name == "The Lover Stone");
    CHECK(Listed(cardFallback.filter, cardFallback.name));

    // Non-active-effect spell does NOT fall back to objCardName.
    const auto nonEffect = ResolveRow(kDestruction, 0, "", "", "CardNameOnly");
    CHECK(nonEffect.filter == kDestruction);
    CHECK(nonEffect.name.empty());
    CHECK_FALSE(Listed(nonEffect.filter, nonEffect.name));

    // Zero dataFilter falls back to objFilter.
    const auto filterFallback = ResolveRow(0, kActiveEffects, "Wintersun Blessing", "", "");
    CHECK(filterFallback.filter == kActiveEffects);
    CHECK(filterFallback.name == "Wintersun Blessing");
    CHECK(Listed(filterFallback.filter, filterFallback.name));

    // Hidden ability with both filters 0 stays unlisted.
    const auto hidden = ResolveRow(0, 0, "Nord Ancestry", "Nord Ancestry", "Nord Ancestry");
    CHECK(hidden.filter == 0u);
    CHECK_FALSE(Listed(hidden.filter, hidden.name));
}

TEST_CASE("dragon soul count floors to whole spendable souls")
{
    CHECK(DragonSouls(0.0f) == 0);
    CHECK(DragonSouls(0.99f) == 0);
    CHECK(DragonSouls(-3.0f) == 0);
    CHECK(DragonSouls(std::numeric_limits<float>::quiet_NaN()) == 0);
    CHECK(DragonSouls(1.0f) == 1);
    CHECK(DragonSouls(4.8f) == 4);
}

TEST_CASE("next locked word finds the first known word not yet unlocked")
{
    CHECK(NextLockedWord({ { { "Zul", "Voice", false }, { "Mey", "Fool", false }, { "Gut", "Far", false } } }) == 0u);
    CHECK(NextLockedWord({ { { "Yol", "Fire", true }, { "Toor", "Inferno", false }, { "Shul", "Sun", false } } }) == 1u);
    CHECK(NextLockedWord({ { { "Wuld", "Whirlwind", true }, { "Nah", "Fury", true }, { "Kest", "Tempest", false } } }) == 2u);
    CHECK_FALSE(NextLockedWord({ { { "Fus", "Force", true }, { "Ro", "Balance", true }, { "Dah", "Push", true } } }).has_value());
    // Partially discovered shout: word 0 unlocked, words 1-2 not yet learned from word walls.
    CHECK_FALSE(NextLockedWord({ { { "Fus", "Force", true }, { "", "", false }, { "", "", false } } }).has_value());
    // Not a shout at all.
    CHECK_FALSE(NextLockedWord({ { { "", "", false }, { "", "", false }, { "", "", false } } }).has_value());
}

TEST_CASE("matching a locked card slot to a shout variation handles exact, compacted, and partial shouts")
{
    const std::array<VariationWord, 3> standard{ {
        { true, "Wuld", "Whirlwind" },
        { true, "Nah", "Fury" },
        { true, "Kest", "Tempest" },
    } };
    CHECK(MatchVariation(2, { "Kest", "Tempest", false }, standard) == 2u);
    CHECK(MatchVariation(1, { "kest", "Tempest", false }, standard) == 2u);  // compacted or case-folded

    // Modded 1-word shout with null variations 1 and 2 must never return a missing slot.
    const std::array<VariationWord, 3> oneWord{ {
        { true, "Zul", "Voice" },
        { false, "", "" },
        { false, "", "" },
    } };
    CHECK(MatchVariation(0, { "Zul", "Voice", false }, oneWord) == 0u);
    CHECK_FALSE(MatchVariation(1, { "Mey", "Fool", false }, oneWord).has_value());
}
