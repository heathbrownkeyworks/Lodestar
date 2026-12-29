#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <span>
#include <string_view>

// Pure item type classification for RE::TESObjectBOOK (Spell Tome, Recipe, Note, Book) and RE::TESObjectMISC
// (Gold, Lockpick, Gem, Ore, Ingot, Misc). Uses Object Categorization Framework (OCF) and vanilla vendor keywords
// first, then engine/asset signals (note pickup sound, parchment meshes) and word-boundary name fallbacks.
// No game headers so unit tests exercise it directly without RE types.
namespace Lodestar::ItemTypeRules
{
    inline constexpr std::uint32_t kNotePickupSoundFormID = 0x000C7A54u;

    enum class BookKind
    {
        kBook,
        kSpellTome,
        kRecipe,
        kNote,
    };

    [[nodiscard]] constexpr const char* BookArtOf(BookKind a_kind) noexcept
    {
        switch (a_kind) {
        case BookKind::kSpellTome: return "spell-tome";
        case BookKind::kRecipe:
        case BookKind::kNote: return "note";
        case BookKind::kBook:
        default: return "cat-books";
        }
    }

    [[nodiscard]] constexpr const char* BookLabelOf(BookKind a_kind) noexcept
    {
        switch (a_kind) {
        case BookKind::kSpellTome: return "Spell Tome";
        case BookKind::kRecipe: return "Recipe";
        case BookKind::kNote: return "Note";
        case BookKind::kBook:
        default: return "Book";
        }
    }

    enum class MiscKind
    {
        kMisc,
        kGold,
        kLockpick,
        kGem,
        kOre,
        kIngot,
    };

    [[nodiscard]] constexpr const char* MiscArtOf(MiscKind a_kind) noexcept
    {
        switch (a_kind) {
        case MiscKind::kGold: return "gold";
        case MiscKind::kLockpick: return "lockpick";
        case MiscKind::kGem: return "gem";
        case MiscKind::kOre: return "ore";
        case MiscKind::kIngot: return "ingot";
        case MiscKind::kMisc:
        default: return "";
        }
    }

    [[nodiscard]] constexpr const char* MiscLabelOf(MiscKind a_kind) noexcept
    {
        switch (a_kind) {
        case MiscKind::kGold: return "Gold";
        case MiscKind::kLockpick: return "Lockpick";
        case MiscKind::kGem: return "Gem";
        case MiscKind::kOre: return "Ore";
        case MiscKind::kIngot: return "Ingot";
        case MiscKind::kMisc:
        default: return "Misc";
        }
    }

    namespace Detail
    {
        [[nodiscard]] inline char Lower(char a_ch) noexcept
        {
            return static_cast<char>(std::tolower(static_cast<unsigned char>(a_ch)));
        }

        [[nodiscard]] inline bool IsWordChar(char a_ch) noexcept
        {
            return std::isalnum(static_cast<unsigned char>(a_ch)) != 0;
        }

        [[nodiscard]] inline bool EqualsCI(std::string_view a_lhs, std::string_view a_rhs) noexcept
        {
            return a_lhs.size() == a_rhs.size() &&
                   std::equal(a_lhs.begin(), a_lhs.end(), a_rhs.begin(),
                       [](char a_l, char a_r) { return Lower(a_l) == Lower(a_r); });
        }

        [[nodiscard]] inline bool StartsWithCI(std::string_view a_text, std::string_view a_prefix) noexcept
        {
            return a_text.size() >= a_prefix.size() &&
                   std::equal(a_prefix.begin(), a_prefix.end(), a_text.begin(),
                       [](char a_l, char a_r) { return Lower(a_l) == Lower(a_r); });
        }

        [[nodiscard]] inline bool ContainsCI(std::string_view a_haystack, std::string_view a_needle) noexcept
        {
            if (a_needle.empty() || a_haystack.size() < a_needle.size()) {
                return false;
            }
            const auto it = std::search(a_haystack.begin(), a_haystack.end(), a_needle.begin(), a_needle.end(),
                [](char a_l, char a_r) { return Lower(a_l) == Lower(a_r); });
            return it != a_haystack.end();
        }

        [[nodiscard]] inline bool ContainsPhraseCI(std::string_view a_text, std::string_view a_phrase) noexcept
        {
            if (a_phrase.empty() || a_text.size() < a_phrase.size()) {
                return false;
            }
            for (std::size_t pos = 0; pos + a_phrase.size() <= a_text.size(); ++pos) {
                const bool leftOk = pos == 0 || !IsWordChar(a_text[pos - 1]);
                const bool rightOk = pos + a_phrase.size() == a_text.size() || !IsWordChar(a_text[pos + a_phrase.size()]);
                if (leftOk && rightOk && EqualsCI(a_text.substr(pos, a_phrase.size()), a_phrase)) {
                    return true;
                }
            }
            return false;
        }

        template <std::size_t N>
        [[nodiscard]] inline bool HasAnyWord(std::string_view a_name, const std::array<std::string_view, N>& a_words) noexcept
        {
            std::size_t pos = 0;
            while (pos < a_name.size()) {
                while (pos < a_name.size() && !IsWordChar(a_name[pos])) {
                    ++pos;
                }
                const std::size_t start = pos;
                while (pos < a_name.size() && IsWordChar(a_name[pos])) {
                    ++pos;
                }
                if (start < pos) {
                    const std::string_view token = a_name.substr(start, pos - start);
                    for (const std::string_view word : a_words) {
                        if (EqualsCI(token, word)) {
                            return true;
                        }
                    }
                }
            }
            return false;
        }

        [[nodiscard]] inline bool HasRecipeWord(std::string_view a_name) noexcept
        {
            static constexpr std::array<std::string_view, 5> kWords{
                "recipe", "cookbook", "formula", "schematic", "schematics",
            };
            return HasAnyWord(a_name, kWords);
        }

        [[nodiscard]] inline bool HasNoteWord(std::string_view a_name) noexcept
        {
            static constexpr std::array<std::string_view, 13> kWords{
                "letter", "note", "bounty", "warrant", "writ", "notice", "pamphlet",
                "missive", "contract", "dossier", "decree", "manifest", "orders",
            };
            return HasAnyWord(a_name, kWords);
        }

        [[nodiscard]] inline bool ModelIndicatesNote(std::string_view a_modelPath) noexcept
        {
            if (a_modelPath.empty()) {
                return false;
            }
            if (ContainsCI(a_modelPath, "notebook") || ContainsCI(a_modelPath, "elderscroll")) {
                return false;
            }
            static constexpr std::array<std::string_view, 9> kNeedles{
                "note", "letter", "parchment", "tornpage", "rollofpaper", "bounty", "missive", "writ", "scroll",
            };
            for (const std::string_view needle : kNeedles) {
                if (ContainsCI(a_modelPath, needle)) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] inline bool HasIngotWord(std::string_view a_name) noexcept
        {
            static constexpr std::array<std::string_view, 3> kWords{ "ingot", "bar", "plate" };
            return HasAnyWord(a_name, kWords);
        }

        [[nodiscard]] inline bool HasOreWord(std::string_view a_name) noexcept
        {
            static constexpr std::array<std::string_view, 2> kWords{ "ore", "stalhrim" };
            return HasAnyWord(a_name, kWords) || ContainsPhraseCI(a_name, "heart stone");
        }

        [[nodiscard]] inline bool HasGemWord(std::string_view a_name) noexcept
        {
            if (ContainsPhraseCI(a_name, "soul gem")) {
                return false;
            }
            static constexpr std::array<std::string_view, 17> kWords{
                "amethyst", "bloodstone", "diamond", "emerald", "garnet", "gem", "gemstone",
                "jade", "onyx", "opal", "pearl", "quartz", "ruby", "sapphire", "skyshard",
                "topaz", "turquoise",
            };
            return HasAnyWord(a_name, kWords);
        }
    }

    struct BookKeywordFlags
    {
        bool spellTome = false;
        bool recipe = false;
        bool note = false;
        bool explicitBook = false;

        void Inspect(std::string_view a_keyword) noexcept
        {
            if (a_keyword.empty()) {
                return;
            }
            if (Detail::EqualsCI(a_keyword, "VendorItemSpellTome") ||
                Detail::StartsWithCI(a_keyword, "OCF_BookSpellTome")) {
                spellTome = true;
                return;
            }
            if (Detail::EqualsCI(a_keyword, "VendorItemRecipe") ||
                Detail::StartsWithCI(a_keyword, "OCF_BookTextRecipe")) {
                recipe = true;
                return;
            }
            if (Detail::EqualsCI(a_keyword, "VendorItemNote") ||
                Detail::EqualsCI(a_keyword, "OCF_BookTextNote") ||
                Detail::StartsWithCI(a_keyword, "OCF_BookTextNote_") ||
                Detail::EqualsCI(a_keyword, "OCF_BookTextMissive") ||
                Detail::StartsWithCI(a_keyword, "OCF_BookTextMissive_") ||
                Detail::EqualsCI(a_keyword, "OCF_BookTextRansom") ||
                Detail::EqualsCI(a_keyword, "OCF_BookTextDocument") ||
                Detail::StartsWithCI(a_keyword, "OCF_BookTextDocument_") ||
                Detail::EqualsCI(a_keyword, "OCF_BookBindingNote")) {
                note = true;
                return;
            }
            if (Detail::EqualsCI(a_keyword, "OCF_BookBindingBook") ||
                Detail::EqualsCI(a_keyword, "OCF_BookTextJournal") ||
                Detail::EqualsCI(a_keyword, "OCF_BookTextLore") ||
                Detail::EqualsCI(a_keyword, "OCF_BookSkill")) {
                explicitBook = true;
            }
        }
    };

    struct BookInput
    {
        bool             teachesSpell = false;
        bool             teachesSkill = false;
        bool             isNoteScroll = false;
        std::uint32_t    pickupSoundFormID = 0;
        std::string_view worldModel;
        std::string_view inventoryModel;
        std::string_view name;
        BookKeywordFlags keywords;
    };

    [[nodiscard]] inline BookKind ClassifyBook(const BookInput& a_input) noexcept
    {
        if (a_input.teachesSpell || a_input.keywords.spellTome) {
            return BookKind::kSpellTome;
        }
        if (a_input.keywords.recipe) {
            return BookKind::kRecipe;
        }
        // Check recipe names before note signals because recipes commonly reuse parchment meshes and ITMNoteUp.
        if (!a_input.teachesSkill && Detail::HasRecipeWord(a_input.name)) {
            return BookKind::kRecipe;
        }
        if (a_input.keywords.note) {
            return BookKind::kNote;
        }
        if (a_input.keywords.explicitBook) {
            return BookKind::kBook;
        }
        if (a_input.isNoteScroll || a_input.pickupSoundFormID == kNotePickupSoundFormID ||
            Detail::ModelIndicatesNote(a_input.worldModel) || Detail::ModelIndicatesNote(a_input.inventoryModel)) {
            return BookKind::kNote;
        }
        if (!a_input.teachesSkill && Detail::HasNoteWord(a_input.name)) {
            return BookKind::kNote;
        }
        return BookKind::kBook;
    }

    struct MiscKeywordFlags
    {
        bool gem = false;
        bool ore = false;
        bool ingot = false;
        bool oreIngot = false;

        void Inspect(std::string_view a_keyword) noexcept
        {
            if (a_keyword.empty()) {
                return;
            }
            if (Detail::EqualsCI(a_keyword, "VendorItemGem") ||
                Detail::StartsWithCI(a_keyword, "OCF_MiscGem") ||
                Detail::StartsWithCI(a_keyword, "OCF_Gem")) {
                gem = true;
                return;
            }
            if (Detail::EqualsCI(a_keyword, "OCF_MiscMaterial_Ore") ||
                Detail::StartsWithCI(a_keyword, "OCF_MiscOre")) {
                ore = true;
                return;
            }
            if (Detail::EqualsCI(a_keyword, "OCF_MiscMaterial_Ingot") ||
                Detail::StartsWithCI(a_keyword, "OCF_MiscIngot")) {
                ingot = true;
                return;
            }
            if (Detail::EqualsCI(a_keyword, "VendorItemOreIngot")) {
                oreIngot = true;
            }
        }
    };

    [[nodiscard]] inline MiscKind ClassifyMisc(bool a_isGold, bool a_isLockpick, const MiscKeywordFlags& a_flags,
        std::string_view a_name) noexcept
    {
        if (a_isGold) {
            return MiscKind::kGold;
        }
        if (a_isLockpick) {
            return MiscKind::kLockpick;
        }
        if (a_flags.gem) {
            return MiscKind::kGem;
        }
        if (a_flags.ore) {
            return MiscKind::kOre;
        }
        if (a_flags.ingot) {
            return MiscKind::kIngot;
        }
        if (a_flags.oreIngot) {
            const bool hasOre = Detail::HasOreWord(a_name);
            if (!hasOre && Detail::HasIngotWord(a_name)) {
                return MiscKind::kIngot;
            }
            if (hasOre) {
                return MiscKind::kOre;
            }
            return MiscKind::kIngot;
        }
        if (Detail::HasAnyWord(a_name, std::array<std::string_view, 1>{ "ingot" })) {
            return MiscKind::kIngot;
        }
        if (Detail::HasOreWord(a_name)) {
            return MiscKind::kOre;
        }
        if (Detail::HasGemWord(a_name)) {
            return MiscKind::kGem;
        }
        return MiscKind::kMisc;
    }

    [[nodiscard]] inline MiscKind ClassifyMisc(bool a_isGold, bool a_isLockpick,
        std::span<const std::string_view> a_keywords, std::string_view a_name) noexcept
    {
        MiscKeywordFlags flags;
        for (const std::string_view kw : a_keywords) {
            flags.Inspect(kw);
        }
        return ClassifyMisc(a_isGold, a_isLockpick, flags, a_name);
    }
}
