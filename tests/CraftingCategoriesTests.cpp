#include <catch2/catch_test_macros.hpp>

#include "surfaces/crafting/Categories.h"

using namespace Lodestar::CraftingCategories;

TEST_CASE("SanitizeJson handles BOM, comments, URLs in strings, trailing commas, and missing EOF brace", "[crafting][cocks]")
{
    const std::string raw =
        "\xEF\xBB\xBF{\n"
        "  \"$schema\": \"https://raw.githubusercontent.com/Exit-9B/CraftingCategories/main/docs/CraftingCategories.schema.json\",\n"
        "  // line comment\n"
        "  \"categories\": {\n"
        "    \"$FoodBread\": { \"section\": \"$FOOD\", \"keywords\": [ \"COCK_KYWD_Food_Bread\", ] },\n"
        "  },\n";  // intentionally missing root closing brace

    Catalog     catalog;
    std::string err;
    REQUIRE(MergeJson(catalog, raw, &err));
    REQUIRE(catalog.categories.size() == 1);
    CHECK(catalog.categories[0].key == "$FoodBread");
    CHECK(catalog.categories[0].section == "$FOOD");
    CHECK(catalog.categories[0].keywords == std::vector<std::string>{ "COCK_KYWD_Food_Bread" });
}

TEST_CASE("SortFilenames orders base masters before CC and community JSONs", "[crafting][cocks]")
{
    std::vector<std::string> files{
        "Sentinel.json",
        "Dragonborn.json",
        "ccBGSSSE025-AdvDSGS.json",
        "Skyrim.json",
        "Brewer.json",
        "Dawnguard.json",
        "Unofficial Skyrim Special Edition Patch.json",
        "HearthFires.json",
    };
    SortFilenames(files);
    CHECK(files == std::vector<std::string>{
                       "Skyrim.json",
                       "Dawnguard.json",
                       "HearthFires.json",
                       "Dragonborn.json",
                       "Unofficial Skyrim Special Edition Patch.json",
                       "ccBGSSSE025-AdvDSGS.json",
                       "Brewer.json",
                       "Sentinel.json",
                   });
}

TEST_CASE("DisplayName uses translator first and falls back cleanly on untranslated $keys", "[crafting][cocks]")
{
    const TranslatorFn tr = [](std::string_view a_key) -> std::string {
        if (a_key == "$FoodBread") {
            return "Bread & Pastries";
        }
        return {};
    };
    CHECK(DisplayName("$FoodBread", tr) == "Bread & Pastries");
    CHECK(DisplayName("$WEAPONS & ARMOR", tr) == "Weapons & Armor");
    CHECK(DisplayName("$AncientNord", tr) == "Ancient Nord");
    CHECK(DisplayName("$WImperial", tr) == "Imperial");
    CHECK(DisplayName("Meat Pies", tr) == "Meat Pies");
}

TEST_CASE("Categorize groups recipes by COCKS sections and categories with priority and Misc fallback", "[crafting][cocks]")
{
    Catalog catalog;
    REQUIRE(MergeJson(catalog, R"({
        "sections": {
            "$WEAPONS & ARMOR": { "priority": 10, "keywords": ["WeapTypeSword", "ArmorHeavy"], "icon": { "label": "armor_head" } },
            "$FOOD": { "priority": 40, "keywords": ["VendorItemFood"], "icon": { "label": "default_food" } }
        },
        "categories": {
            "$Iron": { "section": "$WEAPONS & ARMOR", "keywords": ["WeapMaterialIron", "ArmorMaterialIron"] },
            "$Steel": { "section": "$WEAPONS & ARMOR", "keywords": ["WeapMaterialSteel"] },
            "$FoodSoup": { "section": "$FOOD", "keywords": ["COCK_Food_Soup"] }
        }
    })"));
    // Gourmet-style standalone section with higher priority than $FOOD.
    REQUIRE(MergeJson(catalog, R"({
        "sections": {
            "Meat": { "priority": 1, "keywords": ["MAG_FoodTypeMeat"], "icon": { "label": "gourmet_meat" } }
        }
    })"));

    const std::vector<std::vector<std::string>> recipes{
        { "WeapTypeSword", "WeapMaterialIron" },    // 0: Iron (under Weapons & Armor)
        { "WeapTypeSword", "WeapMaterialSteel" },   // 1: Steel (under Weapons & Armor)
        { "VendorItemFood", "COCK_Food_Soup" },     // 2: Food Soup (under Food)
        { "VendorItemFood", "MAG_FoodTypeMeat" },   // 3: Meat (priority 1 beats $FOOD priority 40)
        { "SomeRandomUnmatchedKeyword" },           // 4: Misc
    };

    const Result res = Categorize(catalog, recipes);
    REQUIRE(res.categories.size() == 5);
    REQUIRE(res.recipeCats.size() == 5);

    // Priority order: Meat (1) -> Weapons & Armor: Iron, Steel (10) -> Food: Food Soup (40) -> Misc (last).
    CHECK(res.categories[0].text == "Meat");
    CHECK(res.categories[0].art == "cat-food");
    CHECK(res.categories[1].section == "Weapons & Armor");
    CHECK(res.categories[1].text == "Iron");
    CHECK(res.categories[2].section == "Weapons & Armor");
    CHECK(res.categories[2].text == "Steel");
    CHECK(res.categories[3].section == "Food");
    CHECK(res.categories[3].text == "Food Soup");
    CHECK(res.categories[4].text == "Misc");

    CHECK(res.recipeCats[0] == std::vector<int>{ 1 });
    CHECK(res.recipeCats[1] == std::vector<int>{ 2 });
    CHECK(res.recipeCats[2] == std::vector<int>{ 3 });
    CHECK(res.recipeCats[3] == std::vector<int>{ 0 });
    CHECK(res.recipeCats[4] == std::vector<int>{ 4 });
}

TEST_CASE("Categorize supports more than 32 categories without bitmask truncation and falls back if fewer than 2 match", "[crafting][cocks]")
{
    Catalog catalog;
    std::string json = R"({"categories":{)";
    std::vector<std::vector<std::string>> recipes;
    for (int i = 0; i < 40; ++i) {
        if (i > 0) {
            json += ",";
        }
        json += "\"Cat" + std::to_string(i) + "\":{\"keywords\":[\"KW_" + std::to_string(i) + "\"]}";
        recipes.push_back({ "KW_" + std::to_string(i) });
    }
    json += "}}";
    REQUIRE(MergeJson(catalog, json));

    const Result many = Categorize(catalog, recipes);
    CHECK(many.categories.size() == 40);

    // When all recipes fall into Misc (only 1 bucket), Categorize returns empty so vanilla fallback runs.
    const Result unmatched = Categorize(catalog, { { "UnknownA" }, { "UnknownB" } });
    CHECK(unmatched.categories.empty());
}

TEST_CASE("Categorize merges distinct keys that resolve to the same section and display label", "[crafting][cocks]")
{
    // Reproduces Sentinel.json's $DarkB / $CDarkB and $Dunmer / $CDunmer under $ARMOR & CLOTHING:
    // PrettifyKey strips leading C/A/W prefixes so both keys display identically and must merge
    // into one bucket rather than emitting duplicate category keys to the UI.
    Catalog catalog;
    REQUIRE(MergeJson(catalog, R"({
        "sections": {
            "$ARMOR & CLOTHING": { "priority": 10, "keywords": ["ArmorHeavy", "ArmorClothing"], "icon": { "label": "armor_head" } }
        },
        "categories": {
            "$DarkB":  { "section": "$ARMOR & CLOTHING", "keywords": ["ArmorDarkBrotherhood"] },
            "$CDarkB": { "section": "$ARMOR & CLOTHING", "keywords": ["MCE_ClothingDBRobes"] },
            "$Dunmer":  { "section": "$ARMOR & CLOTHING", "keywords": ["DLC2ArmorMaterialBonemoldHeavy"] },
            "$CDunmer": { "section": "$ARMOR & CLOTHING", "keywords": ["MCE_ClothingDunmer"] }
        }
    })"));

    const std::vector<std::vector<std::string>> recipes{
        { "ArmorHeavy", "ArmorDarkBrotherhood" },
        { "ArmorClothing", "MCE_ClothingDBRobes" },
        { "ArmorHeavy", "DLC2ArmorMaterialBonemoldHeavy" },
        { "ArmorClothing", "MCE_ClothingDunmer" },
    };

    const Result res = Categorize(catalog, recipes);
    REQUIRE(res.categories.size() == 2);
    CHECK(res.categories[0].section == "Armor & Clothing");
    CHECK(res.categories[0].text == "Dark B");
    CHECK(res.categories[1].section == "Armor & Clothing");
    CHECK(res.categories[1].text == "Dunmer");
    CHECK(res.recipeCats[0] == std::vector<int>{ 0 });
    CHECK(res.recipeCats[1] == std::vector<int>{ 0 });
    CHECK(res.recipeCats[2] == std::vector<int>{ 1 });
    CHECK(res.recipeCats[3] == std::vector<int>{ 1 });
}
