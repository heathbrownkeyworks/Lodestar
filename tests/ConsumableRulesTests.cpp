#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string_view>

#include "surfaces/hud/ConsumableRules.h"

namespace
{
    using namespace Lodestar::ConsumableRules;

    Kind ClassifyWith(bool a_isPoison, bool a_isFood, std::initializer_list<std::string_view> a_keywords,
        std::string_view a_name)
    {
        KeywordFlags flags;
        for (const std::string_view kw : a_keywords) {
            flags.Inspect(kw);
        }
        return Classify(a_isPoison, a_isFood, flags, a_name);
    }
}

TEST_CASE("ConsumableRules uses OCF alcohol and drink keywords first", "[consumables][art]")
{
    SECTION("OCF_AlchDrinkAlcohol classifies mead, wine, ale and non-obvious names as Alcohol")
    {
        const auto mead = ClassifyWith(false, true,
            { "OCF_AlchDrinkAlcohol", "OCF_AlchDrink", "OCF_AlchFoodAndDrink", "VendorItemFood" }, "Nord Mead");
        CHECK(mead == Kind::kAlcohol);
        CHECK(std::string_view{ ArtOf(mead) } == "drink");
        CHECK(std::string_view{ LabelOf(mead) } == "Alcohol");

        // Riften specials have no alcohol word in their name, so OCF keyword is decisive.
        const auto special = ClassifyWith(false, true, { "OCF_AlchDrinkAlcohol", "OCF_AlchDrink" }, "Velvet LeChance");
        CHECK(special == Kind::kAlcohol);
        CHECK(std::string_view{ ArtOf(special) } == "drink");
        CHECK(std::string_view{ LabelOf(special) } == "Alcohol");
    }

    SECTION("VendorItemDrinkAlcoholModerate and Strong (CACO/Apothecary/OCF exclusions) classify as Alcohol")
    {
        CHECK(ClassifyWith(false, true, { "VendorItemDrinkAlcoholModerate", "OCF_AlchDrink" }, "Cliff Racer") == Kind::kAlcohol);
        CHECK(ClassifyWith(false, true, { "VendorItemDrinkAlcoholStrong", "OCF_AlchDrink" }, "Cyrodilic Brandy") == Kind::kAlcohol);
        CHECK(ClassifyWith(false, false, { "VendorItemDrinkAlcohol" }, "Custom Elixir") == Kind::kAlcohol);
    }

    SECTION("OCF soft drink keywords classify milk, water, tea, juice and coffee as Drink")
    {
        const auto milk = ClassifyWith(false, true,
            { "OCF_AlchDrink_Milk", "OCF_AlchDrinkSoft", "OCF_AlchDrink", "VendorItemFood" }, "Jug of Milk");
        CHECK(milk == Kind::kDrink);
        CHECK(std::string_view{ ArtOf(milk) } == "drink");
        CHECK(std::string_view{ LabelOf(milk) } == "Drink");

        CHECK(ClassifyWith(false, true, { "OCF_AlchDrink_Water" }, "Waterskin") == Kind::kDrink);
        CHECK(ClassifyWith(false, true, { "OCF_AlchDrink_Tea" }, "Canis Root Tea") == Kind::kDrink);
        CHECK(ClassifyWith(false, true, { "OCF_AlchDrink_Juice" }, "Snowberry Juice") == Kind::kDrink);
        CHECK(ClassifyWith(false, true, { "OCF_AlchDrink_Coffee" }, "Morning Brew") == Kind::kDrink);
        CHECK(ClassifyWith(false, true, { "OCF_AlchDrinkSoft" }, "Spiced Nectar") == Kind::kDrink);
        CHECK(ClassifyWith(false, true, { "_SHSaltWaterKeyword" }, "Salt Water") == Kind::kDrink);
    }

    SECTION("Generic drink keywords refine to Alcohol when the name is alcoholic, otherwise Drink")
    {
        CHECK(ClassifyWith(false, true, { "VendorItemDrink" }, "Honningbrew Mead") == Kind::kAlcohol);
        CHECK(ClassifyWith(false, true, { "OCF_AlchDrink" }, "Mystery Refreshment") == Kind::kDrink);
    }

    SECTION("Explicit OCF food keywords keep alcohol-flavored dishes classified as Food")
    {
        const auto wineCheese = ClassifyWith(false, true,
            { "OCF_AlchFood_Cheese", "OCF_AlchFood", "OCF_AlchFoodAndDrink", "VendorItemFood" }, "Spiced Wine Cheese");
        CHECK(wineCheese == Kind::kFood);
        CHECK(std::string_view{ ArtOf(wineCheese) } == "food-meat");
        CHECK(std::string_view{ LabelOf(wineCheese) } == "Food");

        CHECK(ClassifyWith(false, true, { "OCF_AlchFood_Baked" }, "Brandy Apple Tart") == Kind::kFood);
        CHECK(ClassifyWith(false, true, { "OCF_AlchFood_Stew" }, "Beef Stew") == Kind::kFood);
    }

    SECTION("Poison flag takes priority over food and drink keywords")
    {
        const auto poisonedSujamma = ClassifyWith(true, false,
            { "OCF_AlchPoison_Food", "OCF_AlchDrinkAlcohol", "VendorItemPoison" }, "Poisoned Sujamma");
        CHECK(poisonedSujamma == Kind::kPoison);
        CHECK(std::string_view{ ArtOf(poisonedSujamma) } == "poison");
        CHECK(std::string_view{ LabelOf(poisonedSujamma) } == "Poison");
    }

    SECTION("Non-food potions and drugs without drink keywords stay Potion")
    {
        const auto healing = ClassifyWith(false, false, { "VendorItemPotion" }, "Potion of Healing");
        CHECK(healing == Kind::kPotion);
        CHECK(std::string_view{ ArtOf(healing) } == "potion-health");
        CHECK(std::string_view{ LabelOf(healing) } == "Potion");

        CHECK(ClassifyWith(false, false, { "OCF_AlchDrugSkooma", "OCF_AlchDrug" }, "Skooma") == Kind::kPotion);
        CHECK(ClassifyWith(false, false, { "OCF_AlchBlood", "_SHBloodDrink" }, "Potion of Blood") == Kind::kPotion);
    }
}

TEST_CASE("ConsumableRules falls back cleanly when OCF is not installed", "[consumables][art]")
{
    SECTION("Vanilla and common modded alcoholic drinks classify as Alcohol")
    {
        for (const std::string_view name : {
                 "Nord Mead", "Black-Briar Mead", "Black-Briar Reserve", "Honningbrew Mead", "Ale",
                 "Alto Wine", "Spiced Wine", "Firebrand Wine", "Argonian Bloodwine", "Cyrodilic Brandy",
                 "Stros M'Kai Rum", "Apple Cider", "Sujamma", "Flin", "Shein", "Mazte", "Greef",
                 "Nordic Whiskey", "High Rock Vodka" }) {
            INFO("item: " << name);
            const auto kind = ClassifyWith(false, true, { "VendorItemFood" }, name);
            CHECK(kind == Kind::kAlcohol);
            CHECK(std::string_view{ ArtOf(kind) } == "drink");
        }
    }

    SECTION("Vanilla and modded non-alcoholic beverages classify as Drink")
    {
        for (const std::string_view name : {
                 "Jug of Milk", "Goat Milk", "Fresh Water", "Waterskin", "Canis Root Tea",
                 "Carrot Juice", "Hot Chocolate", "Coffee Tankard" }) {
            INFO("item: " << name);
            const auto kind = ClassifyWith(false, true, { "VendorItemFood" }, name);
            CHECK(kind == Kind::kDrink);
            CHECK(std::string_view{ ArtOf(kind) } == "drink");
        }
    }

    SECTION("Solid foods and alcohol-infused dishes stay Food")
    {
        for (const std::string_view name : {
                 "Sweet Roll", "Apple Pie", "Bread", "Eidar Cheese Wedge", "Venison Chop",
                 "Salmon Steak", "Beef Stew", "Vegetable Soup", "Elsweyr Fondue", "Watermelon",
                 "Wine Cheese Wedge", "Mead Cheese", "Beer Bread", "Brandy Apple Tart", "Rum Cake",
                 "Tea Cake", "Cabbage" }) {
            INFO("item: " << name);
            const auto kind = ClassifyWith(false, true, { "VendorItemFood" }, name);
            CHECK(kind == Kind::kFood);
            CHECK(std::string_view{ ArtOf(kind) } == "food-meat");
        }
    }

    SECTION("SunHelm vessel keywords alone do not force milk or water to Alcohol")
    {
        CHECK(ClassifyWith(false, true, { "_SH_MeadBottleKeyword", "VendorItemFood" }, "Milk") == Kind::kDrink);
        CHECK(ClassifyWith(false, true, { "_SH_WineBottleKeyword", "VendorItemFood" }, "Water") == Kind::kDrink);
    }
}
