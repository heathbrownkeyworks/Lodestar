#include <catch2/catch_test_macros.hpp>

#include <string_view>

#include "surfaces/hud/ItemTypeRules.h"

namespace
{
    using namespace Lodestar::ItemTypeRules;

    BookKind ClassifyBookWith(BookInput a_input, std::initializer_list<std::string_view> a_keywords)
    {
        for (const std::string_view kw : a_keywords) {
            a_input.keywords.Inspect(kw);
        }
        return ClassifyBook(a_input);
    }

    MiscKind ClassifyMiscWith(bool a_isGold, bool a_isLockpick, std::initializer_list<std::string_view> a_keywords,
        std::string_view a_name)
    {
        MiscKeywordFlags flags;
        for (const std::string_view kw : a_keywords) {
            flags.Inspect(kw);
        }
        return ClassifyMisc(a_isGold, a_isLockpick, flags, a_name);
    }
}

TEST_CASE("ItemTypeRules classifies Spell Tomes, Recipes, Notes, and Books accurately", "[itemtypes][art]")
{
    SECTION("Spell Tomes classify via teachesSpell or keywords")
    {
        BookInput taught;
        taught.teachesSpell = true;
        taught.name = "Spell Tome: Flames";
        CHECK(ClassifyBook(taught) == BookKind::kSpellTome);
        CHECK(std::string_view{ BookArtOf(BookKind::kSpellTome) } == "spell-tome");
        CHECK(std::string_view{ BookLabelOf(BookKind::kSpellTome) } == "Spell Tome");

        BookInput byVendor;
        byVendor.name = "Custom Tome";
        CHECK(ClassifyBookWith(byVendor, { "VendorItemSpellTome" }) == BookKind::kSpellTome);
        CHECK(ClassifyBookWith(byVendor, { "OCF_BookSpellTomeDestruction" }) == BookKind::kSpellTome);
    }

    SECTION("Recipes take priority over parchment/note pickup sound signals")
    {
        BookInput fearPoison;
        fearPoison.name = "Fear Poison Recipe";
        fearPoison.pickupSoundFormID = kNotePickupSoundFormID;
        fearPoison.worldModel = "Clutter\\Books\\Note01.nif";
        fearPoison.isNoteScroll = true;
        CHECK(ClassifyBook(fearPoison) == BookKind::kRecipe);
        CHECK(std::string_view{ BookArtOf(BookKind::kRecipe) } == "note");
        CHECK(std::string_view{ BookLabelOf(BookKind::kRecipe) } == "Recipe");

        BookInput byKw;
        byKw.name = "Alchemical Notes";
        CHECK(ClassifyBookWith(byKw, { "VendorItemRecipe" }) == BookKind::kRecipe);
        CHECK(ClassifyBookWith(byKw, { "OCF_BookTextRecipeAlchemy" }) == BookKind::kRecipe);
    }

    SECTION("Notes classify via keywords, engine flags, sound, mesh, or title fallbacks")
    {
        BookInput pamphlet;
        pamphlet.name = "Crafting Pamphlet";
        CHECK(ClassifyBook(pamphlet) == BookKind::kNote);

        BookInput auryen;
        auryen.name = "Letter from Auryen Morellus";
        CHECK(ClassifyBook(auryen) == BookKind::kNote);

        BookInput siddgeir;
        siddgeir.name = "Letter from Jarl Siddgeir of Falkreath";
        CHECK(ClassifyBook(siddgeir) == BookKind::kNote);

        BookInput bySound;
        bySound.name = "Torn Scrap";
        bySound.pickupSoundFormID = kNotePickupSoundFormID;
        CHECK(ClassifyBook(bySound) == BookKind::kNote);

        BookInput byMesh;
        byMesh.name = "Sealed Dispatch";
        byMesh.worldModel = "Clutter\\Books\\Parchment01.nif";
        CHECK(ClassifyBook(byMesh) == BookKind::kNote);

        BookInput byKw;
        byKw.name = "Strange Missive";
        CHECK(ClassifyBookWith(byKw, { "OCF_BookTextNote_Generic" }) == BookKind::kNote);
        CHECK(ClassifyBookWith(byKw, { "VendorItemNote" }) == BookKind::kNote);
        CHECK(std::string_view{ BookArtOf(BookKind::kNote) } == "note");
        CHECK(std::string_view{ BookLabelOf(BookKind::kNote) } == "Note");
    }

    SECTION("Bound books, journals, and skill books stay Book")
    {
        BookInput skill;
        skill.name = "Note on Alchemy";
        skill.teachesSkill = true;
        CHECK(ClassifyBook(skill) == BookKind::kBook);

        BookInput notebook;
        notebook.name = "Explorer's Notebook";
        notebook.worldModel = "Clutter\\Books\\Notebook01.nif";
        CHECK(ClassifyBook(notebook) == BookKind::kBook);

        BookInput lore;
        lore.name = "The Lusty Argonian Maid";
        CHECK(ClassifyBookWith(lore, { "OCF_BookTextLore" }) == BookKind::kBook);
        CHECK(std::string_view{ BookArtOf(BookKind::kBook) } == "cat-books");
        CHECK(std::string_view{ BookLabelOf(BookKind::kBook) } == "Book");
    }
}

TEST_CASE("ItemTypeRules classifies Gold, Lockpick, Gems, Ore, Ingots, and Misc accurately", "[itemtypes][art]")
{
    CHECK(ClassifyMiscWith(true, false, {}, "Gold") == MiscKind::kGold);
    CHECK(ClassifyMiscWith(false, true, {}, "Lockpick") == MiscKind::kLockpick);

    SECTION("Gems classify via keywords and name fallbacks including Skyshards")
    {
        CHECK(ClassifyMiscWith(false, false, { "VendorItemGem" }, "Flawless Garnet") == MiscKind::kGem);
        CHECK(ClassifyMiscWith(false, false, { "OCF_MiscGemPrecious" }, "Starstone") == MiscKind::kGem);
        for (const std::string_view name : {
                 "Amethyst", "Bloodstone", "Flawless Garnet", "Garnet", "Ruby", "Skyshard", "Skyshard Splinter" }) {
            INFO("gem: " << name);
            CHECK(ClassifyMiscWith(false, false, {}, name) == MiscKind::kGem);
        }
        CHECK(std::string_view{ MiscArtOf(MiscKind::kGem) } == "gem");
        CHECK(std::string_view{ MiscLabelOf(MiscKind::kGem) } == "Gem");
        CHECK(ClassifyMiscWith(false, false, {}, "Grand Soul Gem") == MiscKind::kMisc);
    }

    SECTION("Ore and Ingot separate cleanly even under shared VendorItemOreIngot keyword")
    {
        CHECK(ClassifyMiscWith(false, false, { "OCF_MiscMaterial_Ore" }, "Raw Iron") == MiscKind::kOre);
        CHECK(ClassifyMiscWith(false, false, { "VendorItemOreIngot" }, "Iron Ore") == MiscKind::kOre);
        CHECK(ClassifyMiscWith(false, false, { "VendorItemOreIngot" }, "Malachite Ore") == MiscKind::kOre);
        CHECK(ClassifyMiscWith(false, false, {}, "Moonstone Ore") == MiscKind::kOre);
        CHECK(ClassifyMiscWith(false, false, {}, "Stalhrim") == MiscKind::kOre);
        CHECK(std::string_view{ MiscArtOf(MiscKind::kOre) } == "ore");
        CHECK(std::string_view{ MiscLabelOf(MiscKind::kOre) } == "Ore");

        CHECK(ClassifyMiscWith(false, false, { "OCF_MiscMaterial_Ingot" }, "Metal Bar") == MiscKind::kIngot);
        CHECK(ClassifyMiscWith(false, false, { "VendorItemOreIngot" }, "Iron Ingot") == MiscKind::kIngot);
        CHECK(ClassifyMiscWith(false, false, { "VendorItemOreIngot" }, "Dwarven Metal Ingot") == MiscKind::kIngot);
        CHECK(ClassifyMiscWith(false, false, {}, "Corundum Ingot") == MiscKind::kIngot);
        CHECK(std::string_view{ MiscArtOf(MiscKind::kIngot) } == "ingot");
        CHECK(std::string_view{ MiscLabelOf(MiscKind::kIngot) } == "Ingot");
    }

    SECTION("Generic clutter stays Misc")
    {
        for (const std::string_view name : { "Basket", "Iron Kettle", "Silver Goblet", "Bucket" }) {
            INFO("clutter: " << name);
            CHECK(ClassifyMiscWith(false, false, {}, name) == MiscKind::kMisc);
            CHECK(std::string_view{ MiscArtOf(MiscKind::kMisc) }.empty());
            CHECK(std::string_view{ MiscLabelOf(MiscKind::kMisc) } == "Misc");
        }
    }
}
