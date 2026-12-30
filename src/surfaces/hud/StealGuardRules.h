#pragma once

#include <cstdint>

// Pure rules for "stealing requires sneaking" and Shift+E reading books without stealing.
// No RE/ or SKSE/ headers, so unit tests build it directly (tests/StealGuardTests.cpp).
namespace Lodestar::StealGuardRules
{
    // RE::FormType numeric values in Skyrim SE/AE.
    inline constexpr std::uint32_t kScroll = 23;
    inline constexpr std::uint32_t kArmor = 26;
    inline constexpr std::uint32_t kBook = 27;
    inline constexpr std::uint32_t kContainer = 28;
    inline constexpr std::uint32_t kIngredient = 30;
    inline constexpr std::uint32_t kLight = 31;
    inline constexpr std::uint32_t kMisc = 32;
    inline constexpr std::uint32_t kTree = 38;
    inline constexpr std::uint32_t kFlora = 39;
    inline constexpr std::uint32_t kWeapon = 41;
    inline constexpr std::uint32_t kAmmo = 42;
    inline constexpr std::uint32_t kKeyMaster = 45;
    inline constexpr std::uint32_t kAlchemyItem = 46;
    inline constexpr std::uint32_t kSoulGem = 52;

    [[nodiscard]] inline bool IsStealableFormType(std::uint32_t a_formType, bool a_isDeadActor)
    {
        if (a_isDeadActor) {
            return false;
        }
        switch (a_formType) {
        case kScroll:
        case kArmor:
        case kBook:
        case kContainer:
        case kIngredient:
        case kLight:
        case kMisc:
        case kTree:
        case kFlora:
        case kWeapon:
        case kAmmo:
        case kKeyMaster:
        case kAlchemyItem:
        case kSoulGem:
            return true;
        default:
            return false;
        }
    }

    [[nodiscard]] inline bool ShouldBlockSteal(bool a_enabled, bool a_isCrime, bool a_isSneaking, bool a_isStealableTarget)
    {
        return a_enabled && a_isCrime && !a_isSneaking && a_isStealableTarget;
    }

    [[nodiscard]] inline bool CanReadBookWithoutStealing(bool a_isBook, bool a_teachesSpell)
    {
        return a_isBook && !a_teachesSpell;
    }

    // World books that open BookMenu on normal E (Read) and support Shift+E for direct Take/Steal.
    // Spell tomes are excluded because vanilla E consumes/learns them immediately.
    [[nodiscard]] inline bool CanSplitBookPrompt(bool a_isBook, bool a_teachesSpell, bool a_canBeTaken)
    {
        return a_isBook && !a_teachesSpell && a_canBeTaken;
    }

    // Reading a non-spell world book opens BookMenu without committing a crime, so "Stealing requires sneaking"
    // must not block primary E (Read) on those books; it still blocks Shift+E (Steal) and in-book Steal Book.
    [[nodiscard]] inline bool ShouldBlockPrimaryActivate(
        bool a_enabled, bool a_isCrime, bool a_isSneaking, bool a_isStealableTarget, bool a_isSplitBook)
    {
        if (a_isSplitBook) {
            return false;
        }
        return ShouldBlockSteal(a_enabled, a_isCrime, a_isSneaking, a_isStealableTarget);
    }
}
