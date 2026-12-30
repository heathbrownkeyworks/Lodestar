#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>

// What the magic menu decides with no game in hand: which entries of the game's list the page is sent, how
// many dragon souls the player can spend, and which word of a shout is next to unlock. No game or host
// headers here, so the unit tests build it on their own.
namespace Lodestar::MagicRules
{
    constexpr std::uint32_t kActiveEffectsFlag = 0x100;

    struct ResolvedRow
    {
        std::uint32_t    filter = 0;
        std::string_view name;
    };

    // Prefer MagicItemData's filter flag and name; if either is missing, fall back to the GFx entry object's
    // filterFlag / text (and cardName for active effects) so modded effects populated on the movie object are
    // not silently dropped while hidden abilities (both filters 0) stay hidden.
    [[nodiscard]] constexpr ResolvedRow ResolveRow(
        std::uint32_t    a_dataFilter,
        std::uint32_t    a_objFilter,
        std::string_view a_dataName,
        std::string_view a_objText,
        std::string_view a_objCardName)
    {
        const std::uint32_t filter = a_dataFilter != 0 ? a_dataFilter : a_objFilter;
        std::string_view    name = a_dataName;
        if (name.empty()) {
            name = a_objText;
        }
        if (name.empty() && (filter & kActiveEffectsFlag) != 0) {
            name = a_objCardName;
        }
        return { filter, name };
    }

    // Whether an entry of the game's list goes to the page. The game lists every spell the player has, its
    // abilities too (the race's, and the hidden ones of quests and mods), and gives an ability no category's
    // flag. Its own movie shows an entry only under a category whose flag it has, "All" included, so an entry
    // with no flag is never seen there; nor is it here. An entry with no name is not sent either: there is
    // nothing on it to read.
    [[nodiscard]] constexpr bool Listed(std::uint32_t a_filter, std::string_view a_name)
    {
        return a_filter != 0 && !a_name.empty();
    }

    // Whole dragon souls available to spend (negative, NaN, or fractional < 1 counts as 0).
    [[nodiscard]] inline int DragonSouls(float a_value)
    {
        if (!(a_value >= 1.0f)) {
            return 0;
        }
        return static_cast<int>(std::floor(a_value));
    }

    // One word slot as the game's ItemCard reports it for a shout: non-empty dragon word or English
    // translation means the player knows the word; unlocked means a dragon soul has been spent on it (or it
    // was granted unlocked).
    struct WordState
    {
        std::string_view dragon;
        std::string_view meaning;
        bool             unlocked = false;
    };

    // The first known-but-locked word slot (0..2), or nullopt when nothing on the shout can be unlocked.
    [[nodiscard]] constexpr std::optional<std::uint32_t> NextLockedWord(const std::array<WordState, 3>& a_words)
    {
        for (std::uint32_t i = 0; i < 3; ++i) {
            const bool known = !a_words[i].dragon.empty() || !a_words[i].meaning.empty();
            if (known && !a_words[i].unlocked) {
                return i;
            }
        }
        return std::nullopt;
    }

    // One variation slot on a TESShout, stripped to whether it holds a word and that word's dragon text and
    // translation. Used to map a locked ItemCard slot back to the shout's actual variation safely (including
    // modded shouts with null word slots or compacted card slots).
    struct VariationWord
    {
        bool             present = false;
        std::string_view dragon;
        std::string_view meaning;
    };

    [[nodiscard]] constexpr bool EqualsIgnoreCase(std::string_view a_left, std::string_view a_right)
    {
        if (a_left.size() != a_right.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a_left.size(); ++i) {
            auto lower = [](unsigned char a_ch) -> unsigned char {
                return (a_ch >= 'A' && a_ch <= 'Z') ? static_cast<unsigned char>(a_ch + ('a' - 'A')) : a_ch;
            };
            if (lower(static_cast<unsigned char>(a_left[i])) != lower(static_cast<unsigned char>(a_right[i]))) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] constexpr std::optional<std::uint32_t> MatchVariation(
        std::uint32_t a_slot, const WordState& a_locked, const std::array<VariationWord, 3>& a_variations)
    {
        auto matches = [&](const VariationWord& a_var) {
            if (!a_var.present) {
                return false;
            }
            if (!a_locked.dragon.empty() && !a_var.dragon.empty() && EqualsIgnoreCase(a_var.dragon, a_locked.dragon)) {
                return true;
            }
            if (!a_locked.meaning.empty() && !a_var.meaning.empty() && EqualsIgnoreCase(a_var.meaning, a_locked.meaning)) {
                return true;
            }
            return false;
        };

        if (a_slot < 3 && matches(a_variations[a_slot])) {
            return a_slot;
        }
        for (std::uint32_t i = 0; i < 3; ++i) {
            if (matches(a_variations[i])) {
                return i;
            }
        }
        if (a_slot < 3 && a_variations[a_slot].present) {
            return a_slot;
        }
        return std::nullopt;
    }
}
