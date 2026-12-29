#include "surfaces/cheats/Model.h"

#include <algorithm>
#include <array>
#include <charconv>

namespace Lodestar::Cheats::Model
{
    namespace
    {
        char Fold(char a_char)
        {
            return (a_char >= 'A' && a_char <= 'Z') ? static_cast<char>(a_char - 'A' + 'a') : a_char;
        }

        bool EqualsIgnoringCase(std::string_view a_left, std::string_view a_right)
        {
            if (a_left.size() != a_right.size()) {
                return false;
            }
            for (std::size_t i = 0; i < a_left.size(); ++i) {
                if (Fold(a_left[i]) != Fold(a_right[i])) {
                    return false;
                }
            }
            return true;
        }

        bool StartsWithIgnoringCase(std::string_view a_text, std::string_view a_prefix)
        {
            return a_text.size() >= a_prefix.size() && EqualsIgnoringCase(a_text.substr(0, a_prefix.size()), a_prefix);
        }

        bool IsTemplateTag(std::string_view a_tag)
        {
            if (EqualsIgnoringCase(a_tag, "basename")) {
                return true;
            }
            for (const std::string_view kind : { std::string_view{ "alias" }, std::string_view{ "global" }, std::string_view{ "token" } }) {
                if (!StartsWithIgnoringCase(a_tag, kind) || a_tag.size() <= kind.size()) {
                    continue;
                }
                const char sep = a_tag[kind.size()];
                if (sep == '=') {
                    return true;
                }
                if (sep == '.' && a_tag.find('=', kind.size() + 1) != std::string_view::npos) {
                    return true;
                }
            }
            return false;
        }

        // The plugins that hold at least one item and pass a_keep, in a_order.
        template <class Keep>
        std::vector<Entry> Rows(const Catalog& a_catalog, Order a_order,
            std::span<const std::string_view> a_categoryPlugins, Keep a_keep)
        {
            const auto pluginCount = a_catalog.plugins.size();
            const bool hasCached = a_catalog.pluginCounts.size() == pluginCount &&
                                   a_catalog.categoryCounts.size() == pluginCount;

            std::vector<std::array<std::size_t, kCategoryCount>> localPerCategory;
            std::vector<std::size_t>                             localTotal;
            if (!hasCached) {
                localPerCategory.assign(pluginCount, std::array<std::size_t, kCategoryCount>{});
                localTotal.assign(pluginCount, 0);
                for (const auto& item : a_catalog.items) {
                    if (item.plugin >= pluginCount) {
                        continue;
                    }
                    ++localPerCategory[item.plugin][static_cast<std::size_t>(item.category)];
                    ++localTotal[item.plugin];
                }
            }
            const auto& perCategory = hasCached ? a_catalog.categoryCounts : localPerCategory;
            const auto& total = hasCached ? a_catalog.pluginCounts : localTotal;

            std::vector<std::uint32_t> order;
            for (std::uint32_t i = 0; i < pluginCount; ++i) {
                if (total[i] > 0 && a_keep(a_catalog.plugins[i])) {
                    order.push_back(i);
                }
            }

            const auto& plugins = a_catalog.plugins;
            const bool byName = a_order == Order::kName || a_order == Order::kNameDesc;
            std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a_a, std::uint32_t a_b) {
                const auto& left = plugins[a_a];
                const auto& right = plugins[a_b];
                if (byName) {
                    if (LessIgnoringCase(left.file, right.file)) {
                        return true;
                    }
                    if (LessIgnoringCase(right.file, left.file)) {
                        return false;
                    }
                }
                if (left.light != right.light) {
                    return !left.light;
                }
                return left.loadIndex < right.loadIndex;
            });
            if (a_order == Order::kLoadDesc || a_order == Order::kNameDesc) {
                std::reverse(order.begin(), order.end());
            }

            std::vector<Entry> entries;
            for (const auto index : order) {
                const bool byCategory = std::any_of(a_categoryPlugins.begin(), a_categoryPlugins.end(),
                    [&](std::string_view a_file) { return a_file == plugins[index].file; });
                if (!byCategory) {
                    entries.push_back(Entry{ index, std::nullopt, total[index] });
                    continue;
                }
                for (std::size_t c = 0; c < kCategoryCount; ++c) {
                    if (perCategory[index][c] > 0) {
                        entries.push_back(Entry{ index, static_cast<Category>(c), perCategory[index][c] });
                    }
                }
            }
            return entries;
        }

        // The modifier a word names, or 0.
        std::uint8_t ModifierOf(std::string_view a_word)
        {
            if (a_word == "Shift") {
                return kShift;
            }
            if (a_word == "Ctrl") {
                return kCtrl;
            }
            if (a_word == "Alt") {
                return kAlt;
            }
            return 0;
        }

        // Whether a key name is one of the modifier keys themselves, which cannot be the key of a combination.
        bool IsModifierKey(std::string_view a_key)
        {
            static constexpr std::array<std::string_view, 10> kNames{ "Shift", "ShiftLeft", "ShiftRight", "Ctrl",
                "Control", "ControlLeft", "ControlRight", "Alt", "AltLeft", "AltRight" };
            return std::find(kNames.begin(), kNames.end(), a_key) != kNames.end();
        }
    }

    bool LessIgnoringCase(std::string_view a_left, std::string_view a_right)
    {
        return std::lexicographical_compare(a_left.begin(), a_left.end(), a_right.begin(), a_right.end(),
            [](char a_a, char a_b) { return Fold(a_a) < Fold(a_b); });
    }

    std::string_view IdOf(Category a_category)
    {
        switch (a_category) {
        case Category::kWeapons:
            return "weapons";
        case Category::kArmor:
            return "armor";
        case Category::kAmmo:
            return "ammo";
        case Category::kPotions:
            return "potions";
        case Category::kIngredients:
            return "ingredients";
        case Category::kScrolls:
            return "scrolls";
        case Category::kBooks:
            return "books";
        case Category::kSpellTomes:
            return "spelltomes";
        case Category::kKeys:
            return "keys";
        case Category::kLights:
            return "lights";
        case Category::kSoulGems:
            return "soulgems";
        case Category::kIngots:
            return "ingots";
        case Category::kMisc:
            return "misc";
        }
        return "misc";
    }

    std::uint32_t FilterOf(Type a_type, bool a_food, bool a_poison)
    {
        switch (a_type) {
        case Type::kWeapon:
        case Type::kAmmo:
            return 0x2;
        case Type::kArmor:
            return 0x4;
        case Type::kPotion:
            return a_food && !a_poison ? 0x20 : 0x8;
        case Type::kScroll:
            return 0x10;
        case Type::kIngredient:
            return 0x40;
        case Type::kBook:
            return 0x80;
        case Type::kKey:
            return 0x100;
        case Type::kLight:
        case Type::kSoulGem:
        case Type::kMisc:
            return 0x200;
        }
        return 0x200;
    }

    std::string_view LabelOf(Category a_category)
    {
        switch (a_category) {
        case Category::kWeapons:
            return "Weapons";
        case Category::kArmor:
            return "Armor";
        case Category::kAmmo:
            return "Ammo";
        case Category::kPotions:
            return "Potions";
        case Category::kIngredients:
            return "Ingredients";
        case Category::kScrolls:
            return "Scrolls";
        case Category::kBooks:
            return "Books";
        case Category::kSpellTomes:
            return "Spell Tomes";
        case Category::kKeys:
            return "Keys";
        case Category::kLights:
            return "Lights";
        case Category::kSoulGems:
            return "Soul Gems";
        case Category::kIngots:
            return "Ingots & Ore";
        case Category::kMisc:
            return "Misc";
        }
        return "Misc";
    }

    bool HasTemplateTag(std::string_view a_name)
    {
        std::size_t pos = 0;
        while (pos < a_name.size()) {
            const auto open = a_name.find('<', pos);
            if (open == std::string_view::npos) {
                return false;
            }
            const auto close = a_name.find('>', open + 1);
            if (close == std::string_view::npos) {
                return false;
            }
            const auto inner = a_name.substr(open + 1, close - open - 1);
            if (const auto nested = inner.find('<'); nested != std::string_view::npos) {
                pos = open + 1 + nested;
                continue;
            }
            if (IsTemplateTag(inner)) {
                return true;
            }
            pos = close + 1;
        }
        return false;
    }

    std::optional<Category> CategoryOf(const Facts& a_facts)
    {
        if (a_facts.templateName) {
            return std::nullopt;
        }
        std::optional<Category> category;
        switch (a_facts.type) {
        case Type::kWeapon:
            if (a_facts.hasModel && !a_facts.dummy) {
                category = Category::kWeapons;
            }
            break;
        case Type::kArmor:
            // An armor's model test is its own: a world model, or a playable race's addon with a body model.
            if ((a_facts.armorWorldModel || a_facts.armorAddonModel) && !a_facts.dummy) {
                category = Category::kArmor;
            }
            break;
        case Type::kAmmo:
            if (a_facts.hasModel && a_facts.hasProjectile && !a_facts.dummy) {
                category = Category::kAmmo;
            }
            break;
        case Type::kPotion:
            if (a_facts.hasModel && a_facts.effects > 0 && !a_facts.dummy) {
                category = Category::kPotions;
            }
            break;
        case Type::kIngredient:
            if (a_facts.hasModel && a_facts.effects > 0) {
                category = Category::kIngredients;
            }
            break;
        case Type::kScroll:
            if (a_facts.hasModel && a_facts.effects > 0) {
                category = Category::kScrolls;
            }
            break;
        case Type::kBook:
            if (a_facts.hasModel && a_facts.inventoryArt && !a_facts.dummy) {
                if (!a_facts.teachesSpell) {
                    category = Category::kBooks;
                } else if (a_facts.spellEffects > 0) {
                    category = Category::kSpellTomes;
                }
            }
            break;
        case Type::kKey:
            if (a_facts.hasModel) {
                category = Category::kKeys;
            }
            break;
        case Type::kLight:
            if (a_facts.hasModel && a_facts.carryable) {
                category = Category::kLights;
            }
            break;
        case Type::kSoulGem:
            if (a_facts.hasModel && !a_facts.dummy) {
                category = Category::kSoulGems;
            }
            break;
        case Type::kMisc:
            if (a_facts.hasModel) {
                category = a_facts.oreIngot ? Category::kIngots : Category::kMisc;
            }
            break;
        }

        // A nameless item that is not playable is dropped.
        if (category && !a_facts.named && !a_facts.playable) {
            return std::nullopt;
        }
        return category;
    }

    std::optional<Order> OrderOf(std::string_view a_text)
    {
        if (a_text == "load") {
            return Order::kLoad;
        }
        if (a_text == "loadDesc") {
            return Order::kLoadDesc;
        }
        if (a_text == "name") {
            return Order::kName;
        }
        if (a_text == "nameDesc") {
            return Order::kNameDesc;
        }
        return std::nullopt;
    }

    std::optional<Entry> EntryOfId(std::string_view a_id)
    {
        const auto colon = a_id.find(':');
        const auto digits = a_id.substr(0, colon);
        if (digits.empty() || !std::ranges::all_of(digits, [](char a_char) { return a_char >= '0' && a_char <= '9'; })) {
            return std::nullopt;
        }
        Entry entry;
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), entry.plugin);
        if (error != std::errc{} || end != digits.data() + digits.size()) {
            return std::nullopt;
        }
        if (colon == std::string_view::npos) {
            return entry;
        }
        const auto id = a_id.substr(colon + 1);
        for (std::size_t i = 0; i < kCategoryCount; ++i) {
            const auto category = static_cast<Category>(i);
            if (IdOf(category) == id) {
                entry.category = category;
                return entry;
            }
        }
        return std::nullopt;
    }

    void BuildCounts(Catalog& a_catalog)
    {
        const auto pluginCount = a_catalog.plugins.size();
        a_catalog.pluginCounts.assign(pluginCount, 0);
        a_catalog.categoryCounts.assign(pluginCount, std::array<std::size_t, kCategoryCount>{});
        for (const auto& item : a_catalog.items) {
            if (item.plugin >= pluginCount) {
                continue;
            }
            ++a_catalog.pluginCounts[item.plugin];
            ++a_catalog.categoryCounts[item.plugin][static_cast<std::size_t>(item.category)];
        }
    }

    std::vector<Entry> Entries(
        const Catalog& a_catalog, Order a_order, std::span<const std::string_view> a_categoryPlugins)
    {
        return Rows(a_catalog, a_order, a_categoryPlugins, [](const Plugin&) { return true; });
    }

    std::vector<Entry> NamedPlugins(const Catalog& a_catalog, Order a_order, std::string_view a_text,
        std::span<const std::string_view> a_categoryPlugins)
    {
        return Rows(a_catalog, a_order, a_categoryPlugins,
            [a_text](const Plugin& a_plugin) { return Contains(a_plugin.file, a_text); });
    }

    std::vector<std::size_t> ItemsOf(const Catalog& a_catalog, const Entry& a_entry)
    {
        std::vector<std::size_t> indices;
        for (std::size_t i = 0; i < a_catalog.items.size(); ++i) {
            const auto& item = a_catalog.items[i];
            if (item.plugin == a_entry.plugin && (!a_entry.category || item.category == *a_entry.category)) {
                indices.push_back(i);
            }
        }
        return indices;
    }

    std::vector<std::size_t> ItemsNamed(const Catalog& a_catalog, std::string_view a_text)
    {
        std::vector<std::size_t> indices;
        for (std::size_t i = 0; i < a_catalog.items.size(); ++i) {
            if (Contains(a_catalog.items[i].name, a_text)) {
                indices.push_back(i);
            }
        }
        return indices;
    }

    std::size_t CountItemsNamed(const Catalog& a_catalog, std::string_view a_text)
    {
        if (a_text.empty()) {
            return a_catalog.items.size();
        }
        std::size_t count = 0;
        for (const auto& item : a_catalog.items) {
            if (Contains(item.name, a_text)) {
                ++count;
            }
        }
        return count;
    }

    bool Contains(std::string_view a_haystack, std::string_view a_needle)
    {
        if (a_needle.empty()) {
            return true;
        }
        const auto found = std::search(a_haystack.begin(), a_haystack.end(), a_needle.begin(), a_needle.end(),
            [](char a_a, char a_b) { return Fold(a_a) == Fold(a_b); });
        return found != a_haystack.end();
    }

    std::optional<Combo> ParseCombo(std::string_view a_text)
    {
        Combo combo;
        while (true) {
            const auto plus = a_text.find('+');
            if (plus == std::string_view::npos) {
                break;
            }
            const auto modifier = ModifierOf(a_text.substr(0, plus));
            if (modifier == 0 || (combo.modifiers & modifier) != 0) {
                return std::nullopt;
            }
            combo.modifiers |= modifier;
            a_text.remove_prefix(plus + 1);
        }
        if (a_text.empty() || IsModifierKey(a_text)) {
            return std::nullopt;
        }
        combo.key = std::string(a_text);
        return combo;
    }

    std::string TextOf(const Combo& a_combo)
    {
        std::string text;
        if (a_combo.modifiers & kShift) {
            text += "Shift+";
        }
        if (a_combo.modifiers & kCtrl) {
            text += "Ctrl+";
        }
        if (a_combo.modifiers & kAlt) {
            text += "Alt+";
        }
        text += a_combo.key;
        return text;
    }

    std::vector<std::uint32_t> KeysToTake(std::span<const Combo> bindings, std::uint8_t a_held,
        std::uint32_t (*codeOf)(std::string_view))
    {
        std::vector<std::uint32_t> codes;
        for (const Combo& combo : bindings) {
            const std::uint32_t code = codeOf(combo.key);
            if (code == 0 || combo.modifiers != a_held || std::ranges::find(codes, code) != codes.end()) {
                continue;
            }
            codes.push_back(code);
        }
        return codes;
    }
}
