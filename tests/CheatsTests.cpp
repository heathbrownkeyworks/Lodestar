#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string_view>

#include "core/KeyNames.h"
#include "surfaces/cheats/Model.h"

using namespace Lodestar::Cheats::Model;

namespace
{
    constexpr std::array<std::string_view, 2> kCategoryPlugins{ "Skyrim.esm", "Dawnguard.esm" };

    Facts Armor(bool a_world, bool a_addon)
    {
        Facts facts;
        facts.type = Type::kArmor;
        facts.armorWorldModel = a_world;
        facts.armorAddonModel = a_addon;
        facts.named = true;
        return facts;
    }

    // A form of a_type that has a model and a name (and, read only for a book, its inventory art).
    Facts With(Type a_type)
    {
        Facts facts;
        facts.type = a_type;
        facts.hasModel = true;
        facts.named = true;
        facts.inventoryArt = true;
        return facts;
    }

    Item MakeItem(std::uint32_t a_id, const char* a_name, Category a_category, std::uint32_t a_plugin)
    {
        return Item{ a_id, a_name, a_category, a_plugin };
    }

    // Skyrim.esm (weapons 2, misc 1), A.esp (armor 1), Empty.esp (nothing), L.esl (a key and a light), the items
    // in name order.
    Catalog Sample()
    {
        Catalog catalog;
        catalog.plugins = { { "Skyrim.esm", false, 0 }, { "A.esp", false, 1 }, { "Empty.esp", false, 2 },
            { "L.esl", true, 0 } };
        catalog.items = {
            MakeItem(0x1, "Amulet strap", Category::kArmor, 1),
            MakeItem(0x2, "Gold", Category::kMisc, 0),
            MakeItem(0x3, "Iron Sword", Category::kWeapons, 0),
            MakeItem(0x4, "Key of Doom", Category::kKeys, 3),
            MakeItem(0x5, "Rusty iron mace", Category::kWeapons, 0),
            MakeItem(0x6, "Torch", Category::kLights, 3),
        };
        return catalog;
    }

    std::vector<Entry> Plain(const Catalog& a_catalog, Order a_order)
    {
        return Entries(a_catalog, a_order, kCategoryPlugins);
    }
}

TEST_CASE("An armor with no world model is an item when a playable race's addon has a model", "[cheats]")
{
    CHECK(CategoryOf(Armor(false, true)) == Category::kArmor);
    CHECK(CategoryOf(Armor(true, false)) == Category::kArmor);
    CHECK_FALSE(CategoryOf(Armor(false, false)).has_value());

    Facts dummy = Armor(false, true);
    dummy.dummy = true;
    CHECK_FALSE(CategoryOf(dummy).has_value());
}

TEST_CASE("Every type but armor needs a model", "[cheats]")
{
    Facts weapon;
    weapon.type = Type::kWeapon;
    weapon.named = true;
    CHECK_FALSE(CategoryOf(weapon).has_value());
    weapon.hasModel = true;
    CHECK(CategoryOf(weapon) == Category::kWeapons);

    weapon.dummy = true;
    CHECK_FALSE(CategoryOf(weapon).has_value());

    Facts key = With(Type::kKey);
    CHECK(CategoryOf(key) == Category::kKeys);
    key.hasModel = false;
    CHECK_FALSE(CategoryOf(key).has_value());
}

TEST_CASE("Books that teach a spell are spell tomes, unless the spell has no effects", "[cheats]")
{
    Facts book = With(Type::kBook);
    CHECK(CategoryOf(book) == Category::kBooks);

    book.teachesSpell = true;
    book.spellEffects = 2;
    CHECK(CategoryOf(book) == Category::kSpellTomes);

    book.spellEffects = 0;
    CHECK_FALSE(CategoryOf(book).has_value());

    book.teachesSpell = false;
    book.dummy = true;
    CHECK_FALSE(CategoryOf(book).has_value());
}

TEST_CASE("A book needs its inventory art", "[cheats]")
{
    Facts book = With(Type::kBook);
    CHECK(CategoryOf(book) == Category::kBooks);
    book.inventoryArt = false;
    CHECK_FALSE(CategoryOf(book).has_value());

    Facts tome = With(Type::kBook);
    tome.teachesSpell = true;
    tome.spellEffects = 1;
    CHECK(CategoryOf(tome) == Category::kSpellTomes);
    tome.inventoryArt = false;
    CHECK_FALSE(CategoryOf(tome).has_value());

    // Only books read it.
    Facts misc = With(Type::kMisc);
    misc.inventoryArt = false;
    CHECK(CategoryOf(misc) == Category::kMisc);
}

TEST_CASE("Quest template items with unresolved text-replacement tags are dropped", "[cheats]")
{
    CHECK(HasTemplateTag("<Alias=Husband>'s Journal"));
    CHECK(HasTemplateTag("<Alias=Wife>'s Journal"));
    CHECK(HasTemplateTag("Letter from <Alias.ShortName=Friend>"));
    CHECK(HasTemplateTag("Bounty (<Global=BountyGold> Gold)"));
    CHECK(HasTemplateTag("<Global.Time=Deadline> Notice"));
    CHECK(HasTemplateTag("<Token.Name=Boss>'s Key"));
    CHECK(HasTemplateTag("<BaseName>"));
    CHECK(HasTemplateTag("<alias=target>'s Note"));
    CHECK(HasTemplateTag("a < b <Alias=Target>"));

    CHECK_FALSE(HasTemplateTag(""));
    CHECK_FALSE(HasTemplateTag("Adonato Leotelli's Journal"));
    CHECK_FALSE(HasTemplateTag("<3 Heart Amulet"));
    CHECK_FALSE(HasTemplateTag("<CBBE> Ranger Armor"));
    CHECK_FALSE(HasTemplateTag("<font color='#FF0000'>Bloodblade</font>"));
    CHECK_FALSE(HasTemplateTag("<Alias=Unclosed"));
    CHECK(HasTemplateTag("<Alias=>"));

    Facts book = With(Type::kBook);
    book.templateName = true;
    book.playable = true;
    CHECK_FALSE(CategoryOf(book).has_value());
}

TEST_CASE("Ore and ingots are their own category", "[cheats]")
{
    Facts misc = With(Type::kMisc);
    CHECK(CategoryOf(misc) == Category::kMisc);
    misc.oreIngot = true;
    CHECK(CategoryOf(misc) == Category::kIngots);
}

TEST_CASE("Potions, ingredients and scrolls need an effect; lights must be carryable; ammo needs a projectile",
    "[cheats]")
{
    const std::array<std::pair<Type, Category>, 3> withEffects{ { { Type::kPotion, Category::kPotions },
        { Type::kIngredient, Category::kIngredients }, { Type::kScroll, Category::kScrolls } } };
    for (const auto& [type, category] : withEffects) {
        Facts facts = With(type);
        CHECK_FALSE(CategoryOf(facts).has_value());
        facts.effects = 1;
        CHECK(CategoryOf(facts) == category);
    }

    Facts light = With(Type::kLight);
    CHECK_FALSE(CategoryOf(light).has_value());
    light.carryable = true;
    CHECK(CategoryOf(light) == Category::kLights);

    Facts ammo = With(Type::kAmmo);
    CHECK_FALSE(CategoryOf(ammo).has_value());
    ammo.hasProjectile = true;
    CHECK(CategoryOf(ammo) == Category::kAmmo);

    CHECK(CategoryOf(With(Type::kSoulGem)) == Category::kSoulGems);
}

TEST_CASE("A nameless item is dropped only when it is not playable", "[cheats]")
{
    Facts facts = With(Type::kMisc);
    facts.named = false;
    facts.playable = false;
    CHECK_FALSE(CategoryOf(facts).has_value());
    facts.playable = true;
    CHECK(CategoryOf(facts) == Category::kMisc);
    facts.named = true;
    facts.playable = false;
    CHECK(CategoryOf(facts) == Category::kMisc);
}

TEST_CASE("Category ids and labels", "[cheats]")
{
    CHECK(IdOf(Category::kWeapons) == "weapons");
    CHECK(IdOf(Category::kMisc) == "misc");
    CHECK(LabelOf(Category::kWeapons) == "Weapons");
    CHECK(LabelOf(Category::kIngots) == "Ingots & Ore");
    CHECK(LabelOf(Category::kSpellTomes) == "Spell Tomes");
}

TEST_CASE("Inventory filter flags", "[cheats]")
{
    CHECK(FilterOf(Type::kWeapon, false, false) == 0x2);
    CHECK(FilterOf(Type::kAmmo, false, false) == 0x2);
    CHECK(FilterOf(Type::kArmor, false, false) == 0x4);
    CHECK(FilterOf(Type::kPotion, false, false) == 0x8);
    CHECK(FilterOf(Type::kPotion, true, false) == 0x20);
    CHECK(FilterOf(Type::kPotion, false, true) == 0x8);
    CHECK(FilterOf(Type::kScroll, false, false) == 0x10);
    CHECK(FilterOf(Type::kIngredient, false, false) == 0x40);
    CHECK(FilterOf(Type::kBook, false, false) == 0x80);
    CHECK(FilterOf(Type::kKey, false, false) == 0x100);
    CHECK(FilterOf(Type::kMisc, false, false) == 0x200);  // ingots and ore are misc forms too
    CHECK(FilterOf(Type::kLight, false, false) == 0x200);
    CHECK(FilterOf(Type::kSoulGem, false, false) == 0x200);
    // Food and poison are read only for a potion.
    CHECK(FilterOf(Type::kWeapon, true, true) == 0x2);
}

TEST_CASE("Entries: only plugins with items, category plugins split by category in the category order", "[cheats]")
{
    const Catalog catalog = Sample();
    const auto entries = Plain(catalog, Order::kLoad);

    REQUIRE(entries.size() == 4);
    CHECK(entries[0].plugin == 0);
    CHECK(entries[0].category == Category::kWeapons);
    CHECK(entries[0].count == 2);
    CHECK(entries[1].plugin == 0);
    CHECK(entries[1].category == Category::kMisc);
    CHECK(entries[1].count == 1);
    CHECK(entries[2].plugin == 1);
    CHECK_FALSE(entries[2].category.has_value());
    CHECK(entries[2].count == 1);
    CHECK(entries[3].plugin == 3);
    CHECK_FALSE(entries[3].category.has_value());
    CHECK(entries[3].count == 2);
}

TEST_CASE("Orders", "[cheats]")
{
    Catalog catalog = Sample();
    catalog.plugins[1].file = "b.esp";
    catalog.plugins[3].file = "a.esl";

    const auto desc = Plain(catalog, Order::kLoadDesc);
    REQUIRE(desc.size() == 4);
    CHECK(desc[0].plugin == 3);
    CHECK(desc[1].plugin == 1);
    // A category plugin keeps its categories in category order when the plugins are reversed.
    CHECK(desc[2].category == Category::kWeapons);
    CHECK(desc[3].category == Category::kMisc);

    const auto name = Plain(catalog, Order::kName);
    REQUIRE(name.size() == 4);
    CHECK(name[0].plugin == 3);  // a.esl: light plugins sort with the rest, and case is ignored
    CHECK(name[1].plugin == 1);  // b.esp
    CHECK(name[2].plugin == 0);  // Skyrim.esm

    const auto nameDesc = Plain(catalog, Order::kNameDesc);
    REQUIRE(nameDesc.size() == 4);
    CHECK(nameDesc[0].plugin == 0);
    CHECK(nameDesc[2].plugin == 1);
    CHECK(nameDesc[3].plugin == 3);
}

TEST_CASE("Load order lists full plugins before light ones", "[cheats]")
{
    Catalog catalog;
    catalog.plugins = { { "Light.esl", true, 0 }, { "Full.esp", false, 5 } };
    catalog.items = { MakeItem(1, "A", Category::kMisc, 0), MakeItem(2, "B", Category::kMisc, 1) };
    const auto entries = Plain(catalog, Order::kLoad);
    REQUIRE(entries.size() == 2);
    CHECK(entries[0].plugin == 1);
    CHECK(entries[1].plugin == 0);
}

TEST_CASE("OrderOf reads the page's names", "[cheats]")
{
    CHECK(OrderOf("load") == Order::kLoad);
    CHECK(OrderOf("loadDesc") == Order::kLoadDesc);
    CHECK(OrderOf("name") == Order::kName);
    CHECK(OrderOf("nameDesc") == Order::kNameDesc);
    CHECK_FALSE(OrderOf("Load").has_value());
    CHECK_FALSE(OrderOf("").has_value());
}

TEST_CASE("EntryOfId reads a mod list row's id back", "[cheats]")
{
    const auto plugin = EntryOfId("3");
    REQUIRE(plugin.has_value());
    CHECK(plugin->plugin == 3);
    CHECK_FALSE(plugin->category.has_value());

    const auto weapons = EntryOfId("0:weapons");
    REQUIRE(weapons.has_value());
    CHECK(weapons->plugin == 0);
    CHECK(weapons->category == Category::kWeapons);

    const auto tomes = EntryOfId("12:spelltomes");
    REQUIRE(tomes.has_value());
    CHECK(tomes->category == Category::kSpellTomes);
    CHECK(EntryOfId("1:misc")->category == Category::kMisc);
    CHECK(EntryOfId("1:ingots")->category == Category::kIngots);

    for (const std::string_view bad : { "", "x", "3:", ":weapons", "3:Weapons", "3:foo", "-1", "+1", " 3", "3 ",
             "3:weapons:x", "3:weapons ", "0x3", "99999999999", "named" }) {
        CAPTURE(bad);
        CHECK_FALSE(EntryOfId(bad).has_value());
    }
}

TEST_CASE("Search: plugins whose file name holds the text, and items whose name does", "[cheats]")
{
    const Catalog catalog = Sample();

    const auto plugins = NamedPlugins(catalog, Order::kLoad, "sKy", kCategoryPlugins);
    REQUIRE(plugins.size() == 2);
    CHECK(plugins[0].plugin == 0);
    CHECK(plugins[1].plugin == 0);
    CHECK(NamedPlugins(catalog, Order::kLoad, "nothing here", kCategoryPlugins).empty());

    const auto items = ItemsNamed(catalog, "IRON");
    REQUIRE(items.size() == 2);
    CHECK(catalog.items[items[0]].name == "Iron Sword");
    CHECK(catalog.items[items[1]].name == "Rusty iron mace");
}

TEST_CASE("Search finds items of two plugins in name order", "[cheats]")
{
    Catalog catalog;
    catalog.plugins = { { "Skyrim.esm", false, 0 }, { "Mod.esp", false, 1 } };
    catalog.items = { MakeItem(1, "Iron Sword", Category::kWeapons, 0),
        MakeItem(2, "Rusty iron mace", Category::kWeapons, 1) };
    const auto items = ItemsNamed(catalog, "iron");
    REQUIRE(items.size() == 2);
    CHECK(catalog.items[items[0]].plugin == 0);
    CHECK(catalog.items[items[1]].plugin == 1);
}

TEST_CASE("ItemsOf filters by plugin and category in name order", "[cheats]")
{
    const Catalog catalog = Sample();
    const auto weapons = ItemsOf(catalog, Entry{ 0, Category::kWeapons, 2 });
    REQUIRE(weapons.size() == 2);
    CHECK(catalog.items[weapons[0]].name == "Iron Sword");
    CHECK(catalog.items[weapons[1]].name == "Rusty iron mace");

    const auto light = ItemsOf(catalog, Entry{ 3, std::nullopt, 2 });
    REQUIRE(light.size() == 2);
    CHECK(catalog.items[light[0]].name == "Key of Doom");
    CHECK(catalog.items[light[1]].name == "Torch");
}

TEST_CASE("Combinations", "[cheats]")
{
    const auto shift = ParseCombo("Shift+Digit5");
    REQUIRE(shift.has_value());
    CHECK(shift->modifiers == kShift);
    CHECK(shift->key == "Digit5");

    const auto both = ParseCombo("Alt+Ctrl+KeyK");
    REQUIRE(both.has_value());
    CHECK(both->modifiers == (kCtrl | kAlt));
    CHECK(TextOf(*both) == "Ctrl+Alt+KeyK");

    const auto plain = ParseCombo("KeyR");
    REQUIRE(plain.has_value());
    CHECK(*plain == Combo{ 0, "KeyR" });
    CHECK(TextOf(*plain) == "KeyR");

    for (const char* bad : { "", "Shift+", "Shift", "Hyper+KeyA", "Shift+ShiftLeft", "Shift+Shift+KeyA" }) {
        INFO(bad);
        CHECK_FALSE(ParseCombo(bad).has_value());
    }
}

TEST_CASE("Names with separators and non-ASCII are kept as they are", "[cheats]")
{
    Catalog catalog;
    catalog.plugins = { { "X.esp", false, 0 } };
    catalog.items = { MakeItem(1, "a|b;c\"d \xC3\xA9", Category::kMisc, 0) };

    CHECK(ItemsNamed(catalog, "\xC3\x89").empty());  // upper case E acute: only ASCII letters fold
    CHECK(ItemsNamed(catalog, "\xC3\xA9").size() == 1);
    CHECK(ItemsNamed(catalog, "|B;").size() == 1);
    CHECK(Contains("Iron", ""));
    CHECK_FALSE(Contains("", "a"));
}

TEST_CASE("Names sort ignoring case", "[cheats]")
{
    CHECK(LessIgnoringCase("apple", "Banana"));
    CHECK_FALSE(LessIgnoringCase("Banana", "apple"));
    CHECK_FALSE(LessIgnoringCase("Iron", "iron"));
    CHECK_FALSE(LessIgnoringCase("iron", "Iron"));
    CHECK(LessIgnoringCase("Iron", "Iron Sword"));
}

TEST_CASE("Category plugins are matched by their exact file name", "[cheats]")
{
    Catalog catalog;
    catalog.plugins = { { "skyrim.esm", false, 0 }, { "Skyrim.esm", false, 1 } };
    catalog.items = { MakeItem(1, "A", Category::kWeapons, 0), MakeItem(2, "B", Category::kMisc, 0),
        MakeItem(3, "C", Category::kWeapons, 1), MakeItem(4, "D", Category::kMisc, 1) };
    const auto entries = Plain(catalog, Order::kLoad);
    REQUIRE(entries.size() == 3);
    CHECK_FALSE(entries[0].category.has_value());  // skyrim.esm is one row
    CHECK(entries[0].count == 2);
    CHECK(entries[1].category == Category::kWeapons);  // Skyrim.esm is split
    CHECK(entries[2].category == Category::kMisc);
}

TEST_CASE("Shift+5 is taken only while Shift alone is held; a plain key only with no modifiers", "[cheats]")
{
    const std::array<Combo, 2> bindings{ Combo{ kShift, "Digit5" }, Combo{ 0, "KeyJ" } };
    CHECK(KeysToTake(bindings, 0, Lodestar::Core::KeyCode) == std::vector<std::uint32_t>{ 0x24 });
    CHECK(KeysToTake(bindings, kShift, Lodestar::Core::KeyCode) == std::vector<std::uint32_t>{ 0x06 });
    CHECK(KeysToTake(bindings, kShift | kCtrl, Lodestar::Core::KeyCode).empty());
    CHECK(KeysToTake(bindings, kCtrl, Lodestar::Core::KeyCode).empty());
}

TEST_CASE("Both modifiers are needed for Ctrl+Alt+K", "[cheats]")
{
    const std::array<Combo, 1> bindings{ Combo{ kCtrl | kAlt, "KeyK" } };
    CHECK(KeysToTake(bindings, kCtrl, Lodestar::Core::KeyCode).empty());
    CHECK(KeysToTake(bindings, kCtrl | kAlt, Lodestar::Core::KeyCode) == std::vector<std::uint32_t>{ 0x25 });
    CHECK(KeysToTake(bindings, kShift | kCtrl | kAlt, Lodestar::Core::KeyCode).empty());
}

TEST_CASE("A key named twice is taken once, and a key with no scan code not at all", "[cheats]")
{
    const std::array<Combo, 3> bindings{ Combo{ kShift, "Digit5" }, Combo{ kShift, "Digit5" }, Combo{ 0, "NoSuchKey" } };
    CHECK(KeysToTake(bindings, kShift, Lodestar::Core::KeyCode) == std::vector<std::uint32_t>{ 0x06 });
    CHECK(KeysToTake(bindings, kShift | kCtrl, Lodestar::Core::KeyCode).empty());
}

TEST_CASE("Shift+Digit6 never claims Numpad6 and never claims Digit6 without Shift", "[cheats]")
{
    const std::array<Combo, 1> bindings{ Combo{ kShift, "Digit6" } };
    CHECK(Lodestar::Core::KeyCode("Digit6") == 0x07);
    CHECK(Lodestar::Core::KeyCode("Numpad6") == 0x4D);
    CHECK(KeysToTake(bindings, 0, Lodestar::Core::KeyCode).empty());
    CHECK(KeysToTake(bindings, kShift, Lodestar::Core::KeyCode) == std::vector<std::uint32_t>{ 0x07 });
    CHECK(KeysToTake(bindings, kShift | kAlt, Lodestar::Core::KeyCode).empty());
}
