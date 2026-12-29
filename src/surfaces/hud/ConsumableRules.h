#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <span>
#include <string_view>

// Pure consumable classification for RE::AlchemyItem forms (potions, poisons, food, drinks, alcohol).
// Uses Object Categorization Framework (OCF) and common food/drink mod keywords when present, and falls back
// to word-boundary name checks for vanilla / non-OCF load orders. No game headers so unit tests exercise it
// directly without RE types.
namespace Lodestar::ConsumableRules
{
    enum class Kind
    {
        kPotion,
        kPoison,
        kFood,
        kDrink,
        kAlcohol,
    };

    [[nodiscard]] constexpr const char* ArtOf(Kind a_kind) noexcept
    {
        switch (a_kind) {
        case Kind::kPoison: return "poison";
        case Kind::kFood: return "food-meat";
        case Kind::kDrink:
        case Kind::kAlcohol: return "drink";
        case Kind::kPotion:
        default: return "potion-health";
        }
    }

    [[nodiscard]] constexpr const char* LabelOf(Kind a_kind) noexcept
    {
        switch (a_kind) {
        case Kind::kPoison: return "Poison";
        case Kind::kFood: return "Food";
        case Kind::kDrink: return "Drink";
        case Kind::kAlcohol: return "Alcohol";
        case Kind::kPotion:
        default: return "Potion";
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

        // Solid food words that prevent alcohol/drink fallback matches on dishes cooked with alcohol or drinks
        // (e.g. "Wine Cheese Wedge", "Mead Cheese", "Beer Bread", "Brandy Apple Tart", "Rum Cake", "Tea Cake").
        [[nodiscard]] inline bool HasSolidFoodWord(std::string_view a_name) noexcept
        {
            static constexpr std::array<std::string_view, 40> kSolidFoodWords{
                "bacon", "batter", "bisque", "bowl", "bread", "cake", "candy", "cheese", "chop", "chowder",
                "cookie", "croissant", "crostata", "dumpling", "fondue", "glaze", "ham", "honeycomb", "jam", "jelly",
                "jerky", "loaf", "marinade", "meat", "muffin", "omelette", "pasty", "pie", "pudding", "roast",
                "roll", "salad", "sandwich", "sauce", "sausage", "soup", "steak", "stew", "taffy", "tart",
            };
            return HasAnyWord(a_name, kSolidFoodWords);
        }

        [[nodiscard]] inline bool HasAlcoholWord(std::string_view a_name) noexcept
        {
            static constexpr std::array<std::string_view, 38> kAlcoholWords{
                "absinthe", "alcohol", "ale", "arkhi", "beer", "bloodwine", "booze", "bourbon", "brandy", "champagne",
                "cider", "flin", "gin", "greef", "grog", "jagga", "kumis", "kvass", "lager", "liqueur",
                "liquor", "matze", "mazte", "mead", "moonshine", "rotmeth", "rum", "sake", "sangria", "schnapps",
                "scotch", "shein", "stout", "sujamma", "tequila", "vodka", "whiskey", "whisky",
            };
            if (HasAnyWord(a_name, kAlcoholWords)) {
                return true;
            }
            // "wine" checked alongside the word list above, plus vanilla Black-Briar Reserve which omits "Mead".
            return ContainsPhraseCI(a_name, "wine") || ContainsPhraseCI(a_name, "black-briar reserve");
        }

        [[nodiscard]] inline bool HasDrinkWord(std::string_view a_name) noexcept
        {
            static constexpr std::array<std::string_view, 18> kDrinkWords{
                "beverage", "chai", "cocoa", "coffee", "drink", "espresso", "juice", "kefir", "latte", "lemonade",
                "matcha", "milk", "mocha", "nectar", "punch", "tea", "water", "waterskin",
            };
            return HasAnyWord(a_name, kDrinkWords) || ContainsPhraseCI(a_name, "hot chocolate");
        }
    }

    // Accumulated keyword signals inspected from a form's BGSKeyword list without heap allocation.
    struct KeywordFlags
    {
        bool alcohol = false;       // OCF_AlchDrinkAlcohol, VendorItemDrinkAlcohol*
        bool softDrink = false;     // OCF_AlchDrinkSoft, OCF_AlchDrink_*, _SHSaltWaterKeyword
        bool genericDrink = false;  // OCF_AlchDrink, VendorItemDrink
        bool explicitFood = false;  // OCF_AlchFood, OCF_AlchFood_*

        void Inspect(std::string_view a_keyword) noexcept
        {
            if (a_keyword.empty()) {
                return;
            }
            if (Detail::EqualsCI(a_keyword, "OCF_AlchDrinkAlcohol") ||
                Detail::StartsWithCI(a_keyword, "VendorItemDrinkAlcohol")) {
                alcohol = true;
                return;
            }
            if (Detail::EqualsCI(a_keyword, "OCF_AlchDrinkSoft") ||
                Detail::StartsWithCI(a_keyword, "OCF_AlchDrink_") ||
                Detail::EqualsCI(a_keyword, "_SHSaltWaterKeyword")) {
                softDrink = true;
                return;
            }
            if (Detail::EqualsCI(a_keyword, "OCF_AlchDrink") ||
                Detail::EqualsCI(a_keyword, "VendorItemDrink")) {
                genericDrink = true;
                return;
            }
            if (Detail::EqualsCI(a_keyword, "OCF_AlchFood") ||
                Detail::StartsWithCI(a_keyword, "OCF_AlchFood_")) {
                explicitFood = true;
            }
        }
    };

    // Priority:
    //  1. Poison flag always wins (keeps poisoned food/drinks clearly marked as Poison).
    //  2. Explicit alcohol keywords (OCF / CACO / Apothecary / survival frameworks).
    //  3. Explicit soft-drink keywords (OCF_AlchDrinkSoft, OCF_AlchDrink_*).
    //  4. Generic drink keywords (OCF_AlchDrink, VendorItemDrink): refine to Alcohol when the name is alcoholic.
    //  5. Explicit OCF food keywords (OCF_AlchFood, OCF_AlchFood_*): prevents name fallback misclassifying
    //     food cooked with alcohol (e.g. "Wine Cheese Wedge").
    //  6. Non-food potions (including Skooma / drugs / blood potions without drink keywords) remain Potion.
    //  7. Fallback for food items without OCF keywords: word-boundary name check for Alcohol / Drink, else Food.
    [[nodiscard]] inline Kind Classify(bool a_isPoison, bool a_isFood, const KeywordFlags& a_flags,
        std::string_view a_name) noexcept
    {
        if (a_isPoison) {
            return Kind::kPoison;
        }
        if (a_flags.alcohol) {
            return Kind::kAlcohol;
        }
        if (a_flags.softDrink) {
            return Kind::kDrink;
        }
        if (a_flags.genericDrink) {
            if (!Detail::HasSolidFoodWord(a_name) && Detail::HasAlcoholWord(a_name)) {
                return Kind::kAlcohol;
            }
            return Kind::kDrink;
        }
        if (a_flags.explicitFood) {
            return Kind::kFood;
        }
        if (!a_isFood) {
            return Kind::kPotion;
        }
        if (Detail::HasSolidFoodWord(a_name)) {
            return Kind::kFood;
        }
        if (Detail::HasAlcoholWord(a_name)) {
            return Kind::kAlcohol;
        }
        if (Detail::HasDrinkWord(a_name)) {
            return Kind::kDrink;
        }
        return Kind::kFood;
    }

    [[nodiscard]] inline Kind Classify(bool a_isPoison, bool a_isFood, std::span<const std::string_view> a_keywords,
        std::string_view a_name) noexcept
    {
        KeywordFlags flags;
        for (const std::string_view keyword : a_keywords) {
            flags.Inspect(keyword);
        }
        return Classify(a_isPoison, a_isFood, flags, a_name);
    }
}
