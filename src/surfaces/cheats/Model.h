#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The Cheat Menu's rules that need no game: which forms count as items and in which category, how the plugins and
// their categories are listed and ordered, how the two searches match, and the key combinations of the Cheats
// Pure item filtering and sorting rules.
//
// No game or host headers, so it is unit tested (tests/CheatsTests.cpp).
namespace Lodestar::Cheats::Model
{
    // The categories an item can be in, in the order the lists show them.
    enum class Category : std::uint8_t
    {
        kWeapons,
        kArmor,
        kAmmo,
        kPotions,
        kIngredients,
        kScrolls,
        kBooks,
        kSpellTomes,
        kKeys,
        kLights,
        kSoulGems,
        kIngots,
        kMisc
    };

    // The category's id on the page ("weapons") and its label ("Weapons").
    [[nodiscard]] std::string_view IdOf(Category a_category);
    [[nodiscard]] std::string_view LabelOf(Category a_category);

    // The kinds of form that can be an item.
    enum class Type : std::uint8_t
    {
        kWeapon,
        kArmor,
        kAmmo,
        kPotion,
        kIngredient,
        kScroll,
        kBook,
        kKey,
        kLight,
        kSoulGem,
        kMisc
    };

    // What the reader learns of one form.
    struct Facts
    {
        Type type = Type::kMisc;
        bool hasModel = false;           // its model path is not empty
        bool dummy = false;              // it has the Dummy keyword
        bool armorWorldModel = false;    // an armor's male or female world model is set
        bool armorAddonModel = false;    // an armor has an addon for a playable race with a body model
        bool hasProjectile = false;      // an ammo's projectile is set
        std::uint32_t effects = 0;       // how many effects a potion, ingredient or scroll has
        bool inventoryArt = false;       // a book's inventory art (INAM) is set, its own model unchecked; books only
        bool teachesSpell = false;       // a book that teaches a spell
        std::uint32_t spellEffects = 0;  // how many effects that spell has
        bool carryable = false;          // a light that can be carried
        bool oreIngot = false;           // a misc item with the VendorItemOreIngot keyword
        bool named = false;              // its name is not empty
        bool templateName = false;       // its name holds an unresolved quest text-replacement tag (<Alias=...>, <Global=...>, ...)
        bool playable = false;           // it has the Playable flag
    };

    // Whether a form's base name holds an unresolved quest text-replacement tag (<Alias=...>, <Global=...>,
    // <Token=...>, <BaseName>). Such forms are quest templates meant to be filled on a runtime reference.
    [[nodiscard]] bool HasTemplateTag(std::string_view a_name);

    // The category a form belongs in, or nothing when it is not an item.
    [[nodiscard]] std::optional<Category> CategoryOf(const Facts& a_facts);

    // The game's inventory category flag a form of a_type is listed under (the page's kinds.js reads them): weapons
    // and ammo 0x2, armor 0x4, potions and poisons 0x8, scrolls 0x10, food 0x20, ingredients 0x40, books 0x80,
    // keys 0x100, and lights, soul gems and misc forms (ingots among them) 0x200. a_food and a_poison are read
    // for a potion only.
    [[nodiscard]] std::uint32_t FilterOf(Type a_type, bool a_food, bool a_poison);

    // A loaded plugin. loadIndex is its compile index, or its small index when it is a light plugin.
    struct Plugin
    {
        std::string file;
        bool light = false;
        std::uint32_t loadIndex = 0;
    };

    // One item: plugin is the index in Catalog::plugins of the plugin its form ID names.
    struct Item
    {
        std::uint32_t formId = 0;
        std::string name;
        Category category = Category::kMisc;
        std::uint32_t plugin = 0;
    };

    inline constexpr std::size_t kCategoryCount = 13;

    // Every plugin and every item, the items sorted by name ignoring case.
    struct Catalog
    {
        std::vector<Plugin> plugins;
        std::vector<Item> items;
        std::vector<std::size_t> pluginCounts;
        std::vector<std::array<std::size_t, kCategoryCount>> categoryCounts;
    };

    // Precomputes per-plugin and per-category item counts on a_catalog so Entries and NamedPlugins
    // avoid rescanning all items on every query.
    void BuildCounts(Catalog& a_catalog);

    // The four orders Mod Search goes round.
    enum class Order : std::uint8_t
    {
        kLoad,
        kLoadDesc,
        kName,
        kNameDesc
    };

    // The order the page names ("load", "loadDesc", "name", "nameDesc"), or nothing for any other text.
    [[nodiscard]] std::optional<Order> OrderOf(std::string_view a_text);

    // One row of the mod list: a plugin, or one category of a plugin that is listed by category.
    struct Entry
    {
        std::uint32_t plugin = 0;
        std::optional<Category> category;  // empty: all of the plugin's items
        std::size_t count = 0;
    };

    // The entry a mod list row's id names: "<plugin index>" for all of a plugin's items, "<plugin index>:<category
    // id>" for one category of it ("3:weapons"), count left 0. Nothing for any other text. The plugin index is not
    // checked against a catalog.
    [[nodiscard]] std::optional<Entry> EntryOfId(std::string_view a_id);

    // The rows of Mod Search: every plugin that holds an item, in a_order. A plugin whose file is one of
    // a_categoryPlugins (compared exactly, as the game does) gets a row per category that has items, in category order.
    [[nodiscard]] std::vector<Entry> Entries(
        const Catalog& a_catalog, Order a_order, std::span<const std::string_view> a_categoryPlugins);

    // The same rows, only of the plugins whose file name holds a_text (ignoring case).
    [[nodiscard]] std::vector<Entry> NamedPlugins(const Catalog& a_catalog, Order a_order, std::string_view a_text,
        std::span<const std::string_view> a_categoryPlugins);

    // The indices into Catalog::items of an entry's items, in name order.
    [[nodiscard]] std::vector<std::size_t> ItemsOf(const Catalog& a_catalog, const Entry& a_entry);

    // The indices into Catalog::items of every item whose name holds a_text (ignoring case), in name order.
    [[nodiscard]] std::vector<std::size_t> ItemsNamed(const Catalog& a_catalog, std::string_view a_text);

    // How many items in Catalog::items have a name holding a_text (ignoring case), without allocating.
    [[nodiscard]] std::size_t CountItemsNamed(const Catalog& a_catalog, std::string_view a_text);

    // Whether a_haystack holds a_needle, folding ASCII letters only.
    [[nodiscard]] bool Contains(std::string_view a_haystack, std::string_view a_needle);

    // Whether a_left sorts before a_right, folding ASCII letters only: the order of item names and of file names.
    [[nodiscard]] bool LessIgnoringCase(std::string_view a_left, std::string_view a_right);

    // The modifier keys of a combination.
    enum Modifier : std::uint8_t
    {
        kShift = 1,
        kCtrl = 2,
        kAlt = 4
    };

    // A key with the modifiers held for it. key is a page key name such as "Digit5".
    struct Combo
    {
        std::uint8_t modifiers = 0;
        std::string key;

        bool operator==(const Combo&) const = default;
    };

    // "Shift+Digit5" as a combination. Nothing for empty text, a missing key ("Shift+"), a modifier as the key,
    // a repeated modifier, or a word before the key that is no modifier ("Foo+KeyA").
    [[nodiscard]] std::optional<Combo> ParseCombo(std::string_view a_text);

    // A combination as text, its modifiers in the order Shift, Ctrl, Alt.
    [[nodiscard]] std::string TextOf(const Combo& a_combo);

    // The keyboard scan codes to take from the game now: a combination's key while all its modifiers are held
    // (others may be held too), a plain key always, each code once, in the bindings' order. a_held is the
    // modifiers held now; codeOf gives a key name's scan code, 0 for a key with none, which is never taken.
    [[nodiscard]] std::vector<std::uint32_t> KeysToTake(std::span<const Combo> bindings, std::uint8_t a_held,
        std::uint32_t (*codeOf)(std::string_view));
}
