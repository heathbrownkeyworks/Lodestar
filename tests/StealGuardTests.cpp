#include <catch2/catch_test_macros.hpp>

#include "surfaces/hud/StealGuardRules.h"

using namespace Lodestar::StealGuardRules;

TEST_CASE("StealGuardRules classifies stealable item and container types accurately")
{
    CHECK(IsStealableFormType(kWeapon, false));
    CHECK(IsStealableFormType(kArmor, false));
    CHECK(IsStealableFormType(kMisc, false));
    CHECK(IsStealableFormType(kBook, false));
    CHECK(IsStealableFormType(kContainer, false));
    CHECK(IsStealableFormType(kFlora, false));
    CHECK(IsStealableFormType(kAlchemyItem, false));
    CHECK(IsStealableFormType(kSoulGem, false));

    // Dead bodies, doors (29), NPCs (43), activators (24), and furniture (40) are never blocked here.
    CHECK_FALSE(IsStealableFormType(kContainer, true));
    CHECK_FALSE(IsStealableFormType(29, false));
    CHECK_FALSE(IsStealableFormType(43, false));
    CHECK_FALSE(IsStealableFormType(24, false));
    CHECK_FALSE(IsStealableFormType(40, false));
}

TEST_CASE("StealGuardRules blocks only owned stealable targets when enabled and standing")
{
    CHECK(ShouldBlockSteal(true, true, false, true));
    CHECK_FALSE(ShouldBlockSteal(false, true, false, true));
    CHECK_FALSE(ShouldBlockSteal(true, false, false, true));
    CHECK_FALSE(ShouldBlockSteal(true, true, true, true));
    CHECK_FALSE(ShouldBlockSteal(true, true, false, false));
}

TEST_CASE("StealGuardRules permits Shift+E read-only opening for non-spell books only")
{
    CHECK(CanReadBookWithoutStealing(true, false));
    CHECK_FALSE(CanReadBookWithoutStealing(true, true));
    CHECK_FALSE(CanReadBookWithoutStealing(false, false));
}

TEST_CASE("StealGuardRules splits Read vs Shift+E Take/Steal only for takeable non-spell books")
{
    CHECK(CanSplitBookPrompt(true, false, true));
    CHECK_FALSE(CanSplitBookPrompt(true, true, true));
    CHECK_FALSE(CanSplitBookPrompt(true, false, false));
    CHECK_FALSE(CanSplitBookPrompt(false, false, true));

    // Primary E (Read) on split world books is never blocked by "Stealing requires sneaking".
    CHECK_FALSE(ShouldBlockPrimaryActivate(true, true, false, true, true));
    // Non-split stealable items (and Shift+E Steal via ShouldBlockSteal) stay blocked while standing.
    CHECK(ShouldBlockPrimaryActivate(true, true, false, true, false));
    CHECK_FALSE(ShouldBlockPrimaryActivate(true, true, true, true, false));
    CHECK_FALSE(ShouldBlockPrimaryActivate(false, true, false, true, false));
}
