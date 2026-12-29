#include <catch2/catch_test_macros.hpp>

#include "surfaces/mcm/Helper.h"

using namespace Lodestar::Mcm;
using namespace Lodestar::Mcm::Helper;

namespace
{
    const auto kAsIs = [](const std::string& a_text) { return a_text; };
    const auto kAllOn = [](int) { return true; };
}

TEST_CASE("settings: the defaults' file, then the player's over it, by name:section without regard to case")
{
    Settings settings;
    settings.LoadDefaults("[General]\nbEnableBossBars = 1\nfScale = 0.75 ; a comment\nsName = \"Torso\"\n\n[Other]\niCount=3\n");
    settings.LoadUser("[general]\nfScale = 1.5\n");
    CHECK(settings.Get("bEnableBossBars:General") == "1");
    CHECK(settings.Get("fscale:GENERAL") == "1.5");
    CHECK(settings.Default("fScale:General") == "0.75");
    CHECK(settings.Get("sName:General") == "Torso");
    CHECK(settings.Get("iCount:Other") == "3");
    CHECK_FALSE(settings.Get("nope:General"));
}

TEST_CASE("settings: setting a value keeps it for the player's file, by section, as the files spell the names")
{
    Settings settings;
    settings.LoadDefaults("[General]\nbEnableBossBars = 1\n");
    CHECK_FALSE(settings.Set("bEnableBossBars:General", "1"));
    CHECK(settings.Set("bEnableBossBars:General", "0"));
    CHECK(settings.Set("iNew:Extra", "4"));
    CHECK(settings.UserIni() == "[Extra]\niNew = 4\n\n[General]\nbEnableBossBars = 0\n\n");
}

TEST_CASE("settings: values as their kind")
{
    CHECK(Settings::AsBool("1"));
    CHECK(Settings::AsBool("true"));
    CHECK_FALSE(Settings::AsBool("0"));
    CHECK_FALSE(Settings::AsBool("false"));
    CHECK(Settings::AsInt("12") == 12);
    CHECK(Settings::AsInt("3.0") == 3);
    CHECK(Settings::AsInt("0xFF") == 255);
    CHECK(Settings::AsInt("0X10") == 16);
    CHECK(Settings::AsInt("12abc") == 0);
    CHECK(Settings::AsFloat("0.75") == 0.75f);
    CHECK(Settings::AsFloat("1.5xyz") == 0.0f);
    CHECK(Settings::FromFloat(0.75f) == "0.75");
    CHECK(Settings::FromFloat(2.0f) == "2");

    Settings bom;
    bom.LoadDefaults("\xEF\xBB\xBF[General]\niVal = 0x2A\n");
    CHECK(bom.Get("iVal:General") == "0x2A");
    CHECK(Settings::AsInt(bom.Get("iVal:General").value()) == 42);
}

TEST_CASE("groupCondition: a group, all of an array, AND, OR and NOT")
{
    const auto on = [](int a_group) { return a_group == 1 || a_group == 3; };
    CHECK(Holds(Json(1), on));
    CHECK_FALSE(Holds(Json(2), on));
    CHECK(Holds(Json::array({ 1, 3 }), on));
    CHECK_FALSE(Holds(Json::array({ 1, 2 }), on));
    CHECK(Holds(Json{ { "AND", { 1, 3 } } }, on));
    CHECK_FALSE(Holds(Json{ { "AND", { 1, 2 } } }, on));
    CHECK(Holds(Json{ { "OR", { 2, 3 } } }, on));
    CHECK(Holds(Json{ { "NOT", 2 } }, on));
    CHECK_FALSE(Holds(Json{ { "NOT", { { "OR", { 1, 2 } } } } }, on));
}

TEST_CASE("a config page laid out: fill, position, every kind, and the conditions")
{
    const auto config = Json::parse(R"({
        "modName": "Test", "displayName": "$Test",
        "pages": [ { "pageDisplayName": "General", "cursorFillMode": "topToBottom", "content": [
            { "type": "header", "text": "Head" },
            { "type": "toggle", "text": "On", "id": "bOn:General", "groupControl": 1, "valueOptions": { "sourceType": "ModSettingBool" } },
            { "type": "slider", "text": "Scale", "id": "fScale:General", "groupCondition": 1, "valueOptions": { "min": 0, "max": 2, "step": 0.1, "formatString": "{1}", "sourceType": "ModSettingFloat" } },
            { "type": "enum", "text": "Mode", "id": "iMode:General", "groupCondition": { "NOT": 1 }, "groupBehavior": "hide", "valueOptions": { "options": [ "A", "B" ], "sourceType": "ModSettingInt" } },
            { "type": "hiddenToggle", "id": "bSecret:General", "groupControl": 2 },
            { "type": "keymap", "text": "Key", "id": "iKey:General", "position": 1, "valueOptions": { "sourceType": "ModSettingInt" } },
            { "type": "menu", "text": "Anchor", "id": "sAnchor:General", "groupCondition": 2, "groupBehavior": "skip", "valueOptions": { "options": [ "Torso" ], "sourceType": "ModSettingString" } },
            { "type": "input", "text": "Label", "id": "sLabel:General", "valueOptions": { "sourceType": "ModSettingString" } },
            { "type": "text", "text": "Reset", "action": { "type": "CallFunction", "function": "Reset" } }
        ] } ] })");
    const auto* general = PageOf(config, "General");
    REQUIRE(general);
    CHECK_FALSE(PageOf(config, "Missing"));

    const ValueOf value = [](const Json& a_control) -> std::optional<Shown> {
        const auto id = IdOf(a_control);
        if (id == "bOn:General") return Shown{ "", 1.0f };
        if (id == "fScale:General") return Shown{ "", 1.5f };
        if (id == "iMode:General") return Shown{ "", 1.0f };
        if (id == "iKey:General") return Shown{ "", 34.0f };
        if (id == "sLabel:General") return Shown{ "Hi", 0.0f };
        return std::nullopt;
    };
    const auto group = [](int a_group) { return a_group == 1; };

    Page page;
    page.Begin("General", 0, "Test");
    const auto placed = Build(page, config, *general, value, group, {});
    page.End();

    // Top to bottom: 0, 2, 4, 6; the key map jumps to place 1, and the input follows it at 3.
    CHECK(page.At(0)->type == Type::kHeader);
    CHECK(page.At(2)->type == Type::kToggle);
    CHECK(page.At(2)->numValue == 1.0f);
    CHECK(page.At(4)->type == Type::kSlider);
    CHECK(page.At(4)->strValue == "{1}");
    CHECK(page.At(4)->numValue == 1.5f);
    CHECK(page.At(4)->flags == Flag::kNone);
    CHECK(page.At(6)->type == Type::kMenu);
    CHECK(page.At(6)->strValue == "B");
    CHECK(page.At(6)->flags == Flag::kHidden);
    CHECK(page.At(1)->type == Type::kKeyMap);
    CHECK(page.At(1)->numValue == 34.0f);
    // The menu whose group is off is left out; the input and the text follow the key map down the right.
    CHECK(page.At(3)->type == Type::kInput);
    CHECK(page.At(3)->strValue == "Hi");
    CHECK(page.At(5)->type == Type::kText);
    CHECK(placed.at(5)->at("action").at("function") == "Reset");
    CHECK(placed.size() == 7);
}

TEST_CASE("a menu with no pages: its content is its opening page; a script's options replace the config's")
{
    const auto config = Json::parse(R"({ "modName": "One", "content": [
        { "type": "stepper", "text": "Size", "id": "iSize:Main", "valueOptions": { "options": [ "Small", "Big" ] } } ] })");
    REQUIRE(PageOf(config, "") == &config);
    std::map<std::string, std::vector<std::string>> menus{ { "iSize:Main", { "Tiny", "Huge" } } };
    Page page;
    page.Begin("", -1, "One");
    Build(page, config, config, [](const Json&) { return Shown{ "", 1.0f }; }, kAllOn, menus);
    page.End();
    CHECK(page.At(0)->strValue == "Huge");
    CHECK(OptionsOf(config["content"][0], {}) == std::vector<std::string>{ "Small", "Big" });
}

TEST_CASE("every control of a config, in every page")
{
    const auto config = Json::parse(R"({ "content": [ { "id": "a" } ], "pages": [ { "content": [ { "id": "b" }, { "id": "c" } ] } ] })");
    std::vector<std::string> ids;
    EachControl(config, [&](const Json& a_control) { ids.push_back(IdOf(a_control)); });
    CHECK(ids == std::vector<std::string>{ "a", "b", "c" });
    (void)kAsIs;
}

TEST_CASE("page lookup ignores case and mistyped numeric fields never throw")
{
    const auto config = Json::parse(R"({
        "pages": [ {
            "pageDisplayName": "General",
            "customContent": { "source": "logo.dds", "x": null, "y": "12.5" },
            "content": [
                { "type": "slider", "text": "Step", "valueOptions": { "min": "0.5", "max": null, "step": "bad" } }
            ]
        } ] })");
    const auto* pageJson = PageOf(config, "general");
    REQUIRE(pageJson);
    CHECK(FloatOf((*pageJson)["customContent"], "x", 3.0f) == 3.0f);
    CHECK(FloatOf((*pageJson)["customContent"], "y", 0.0f) == 12.5f);
    const auto& opts = (*pageJson)["content"][0]["valueOptions"];
    CHECK(FloatOf(opts, "min", 0.0f) == 0.5f);
    CHECK(FloatOf(opts, "max", 100.0f) == 100.0f);
    CHECK(FloatOf(opts, "step", 1.0f) == 1.0f);

    Page page;
    page.Begin("general", 0, "Test");
    Build(page, config, *pageJson, [](const Json&) { return Shown{ "", 1.0f }; }, kAllOn, {});
    page.End();
    CHECK(page.At(0)->type == Type::kSlider);
}

TEST_CASE("MCM Helper resolves plugin stem for quests with empty ModName and falls back display names cleanly")
{
    CHECK(PluginStem("PhotoMode.esp") == "PhotoMode");
    CHECK(PluginStem("Crafting Grants XP.esp") == "Crafting Grants XP");
    CHECK(PluginStem("Some.Mod.ESL") == "Some.Mod");
    CHECK(PluginStem("Master.ESM") == "Master");
    CHECK(PluginStem("Data\\PhotoMode.esp") == "PhotoMode");
    CHECK(PluginStem("NoExtension") == "NoExtension");
    CHECK(PluginStem("").empty());

    CHECK(DisplayNameOf(Json{ { "displayName", "Crafting XP" }, { "modName", "Crafting Grants XP" } }, "Fallback") == "Crafting XP");
    CHECK(DisplayNameOf(Json{ { "modName", "Crafting Grants XP" } }, "Fallback") == "Crafting Grants XP");
    CHECK(DisplayNameOf(Json::object(), "PhotoMode") == "PhotoMode");

    // Single-page top-level "content" config (Crafting Grants XP layout).
    const Json singlePage = Json::parse(R"({
        "modName": "Crafting Grants XP",
        "displayName": "Crafting XP",
        "cursorFillMode": "topToBottom",
        "content": [
            { "id": "iAlchemyXP:Main", "text": "$CRAFTXP_ALCH", "type": "slider", "valueOptions": { "min": 0, "max": 20, "step": 1, "sourceType": "ModSettingInt" } },
            { "id": "iSmithingXP:Main", "text": "$CRAFTXP_SMITH", "type": "slider", "valueOptions": { "min": 0, "max": 20, "step": 1, "sourceType": "ModSettingInt" } }
        ]
    })");
    const auto* pageJson = PageOf(singlePage, "");
    REQUIRE(pageJson != nullptr);
    Page page;
    page.Begin("", -1, "Crafting XP");
    const auto placed = Build(page, singlePage, *pageJson, [](const Json&) { return Shown{ "", 5.0f }; }, kAllOn, {});
    page.End();
    CHECK(placed.size() == 2);
    CHECK(page.At(0)->type == Type::kSlider);
    CHECK(page.At(0)->text == "$CRAFTXP_ALCH");
    CHECK(page.At(2)->type == Type::kSlider);
    CHECK(page.At(2)->text == "$CRAFTXP_SMITH");
}

TEST_CASE("settings: UserIni quotes values containing semicolons or outer whitespace so they round-trip")
{
    Settings settings;
    settings.Set("sNote:General", "one;two");
    settings.Set("sPadded:General", " spaced ");
    settings.Set("sPlain:General", "clean");
    const auto ini = settings.UserIni();
    CHECK(ini.find("sNote = \"one;two\"\n") != std::string::npos);
    CHECK(ini.find("sPadded = \" spaced \"\n") != std::string::npos);
    CHECK(ini.find("sPlain = clean\n") != std::string::npos);

    Settings reloaded;
    reloaded.LoadUser(ini);
    CHECK(reloaded.Get("sNote:General") == "one;two");
    CHECK(reloaded.Get("sPadded:General") == " spaced ");
    CHECK(reloaded.Get("sPlain:General") == "clean");
}

TEST_CASE("helper: PageOf falls back to root config on empty opening page even when pages array exists")
{
    const auto multiPage = Json::parse(R"({
        "modName": "LogoMod",
        "displayName": "Logo Mod",
        "customContent": { "source": "logo.dds" },
        "pages": [
            { "pageDisplayName": "General", "content": [] }
        ]
    })");
    const auto* opening = PageOf(multiPage, "");
    REQUIRE(opening == &multiPage);
    const auto* general = PageOf(multiPage, "General");
    REQUIRE(general != nullptr);
    CHECK(general->at("pageDisplayName") == "General");
}

TEST_CASE("helper: OptionsOf matches lowercase-stored SetMenuOptions keys case-insensitively")
{
    const auto control = Json::parse(R"({
        "id": "iMode:General",
        "type": "menu",
        "valueOptions": { "options": ["Static"] }
    })");
    const std::map<std::string, std::vector<std::string>> menus{
        { "imode:general", { "DynamicA", "DynamicB" } }
    };
    const auto opts = OptionsOf(control, menus);
    CHECK(opts == std::vector<std::string>{ "DynamicA", "DynamicB" });
}

TEST_CASE("helper: Holds evaluates every key in multi-key condition objects")
{
    // Valhalla Combat pattern: {"OR":[3,4],"AND":[6]} must require BOTH the OR and AND clauses.
    const auto cond = Json::parse(R"({ "OR": [3, 4], "AND": [6] })");
    CHECK(Holds(cond, [](int g) { return g == 3 || g == 6; }));
    CHECK(Holds(cond, [](int g) { return g == 4 || g == 6; }));
    CHECK_FALSE(Holds(cond, [](int g) { return g == 6; }));
    CHECK_FALSE(Holds(cond, [](int g) { return g == 3 || g == 4; }));

    const auto withNot = Json::parse(R"({ "OR": [1, 2], "NOT": 3 })");
    CHECK(Holds(withNot, [](int g) { return g == 1; }));
    CHECK_FALSE(Holds(withNot, [](int g) { return g == 1 || g == 3; }));
    CHECK_FALSE(Holds(withNot, [](int g) { return g == 9; }));
}

TEST_CASE("helper: PageOf trims outer whitespace without matching whitespace-only to empty opening page")
{
    const auto config = Json::parse(R"({
        "modName": "TrimTest",
        "pages": [
            { "pageDisplayName": " Crosshair ", "content": [] },
            { "pageDisplayName": "General", "content": [] }
        ]
    })");
    const auto* crosshair = PageOf(config, "crosshair");
    REQUIRE(crosshair != nullptr);
    CHECK(crosshair->at("pageDisplayName") == " Crosshair ");
    CHECK(PageOf(config, " general ") != nullptr);
    CHECK(PageOf(config, "   ") == nullptr);
    CHECK(PageOf(config, "") == &config);

    const auto single = Json::parse(R"({ "modName": "Single", "content": [] })");
    CHECK(PageOf(single, "") == &single);
    CHECK(PageOf(single, "   ") == nullptr);
}

TEST_CASE("helper: Build defaults unbacked keymap controls to -1 instead of 0")
{
    const auto config = Json::parse(R"({
        "modName": "KeyTest",
        "content": [
            { "type": "keymap", "text": "Unbacked", "id": "iMissing:Keys" },
            { "type": "keymap", "text": "Backed", "id": "iBound:Keys", "valueOptions": { "sourceType": "ModSettingInt" } }
        ]
    })");
    const ValueOf value = [](const Json& a_control) -> std::optional<Shown> {
        if (IdOf(a_control) == "iBound:Keys") {
            return Shown{ "", 34.0f };
        }
        return std::nullopt;
    };

    Page page;
    page.Begin("", -1, "KeyTest");
    Build(page, config, config, value, kAllOn, {});
    page.End();

    REQUIRE(page.At(0)->type == Type::kKeyMap);
    CHECK(page.At(0)->numValue == -1.0f);
    REQUIRE(page.At(1)->type == Type::kKeyMap);
    CHECK(page.At(1)->numValue == 34.0f);
}

TEST_CASE("settings: literal surrounding quotes round-trip and CR/LF characters are stripped in UserIni")
{
    Settings settings;
    settings.Set("sQuoted:General", "\"hello\"");
    settings.Set("sBackslashQuote:General", "\"a\\b\"");
    settings.Set("sMultiline:General", "line1\r\nline2");
    const auto ini = settings.UserIni();

    CHECK(ini.find("line1\r\nline2") == std::string::npos);
    CHECK(ini.find("sMultiline = line1line2\n") != std::string::npos);

    Settings reloaded;
    reloaded.LoadUser(ini);
    CHECK(reloaded.Get("sQuoted:General") == "\"hello\"");
    CHECK(reloaded.Get("sBackslashQuote:General") == "\"a\\b\"");
    CHECK(reloaded.Get("sMultiline:General") == "line1line2");
}

TEST_CASE("settings: AsFloat, AsInt, and FloatOf reject non-finite and out-of-range values")
{
    CHECK(Settings::AsFloat("nan") == 0.0f);
    CHECK(Settings::AsFloat("inf") == 0.0f);
    CHECK(Settings::AsFloat("-inf") == 0.0f);
    CHECK(Settings::AsFloat("2.5") == 2.5f);

    CHECK(Settings::AsInt("nan") == 0);
    CHECK(Settings::AsInt("inf") == 0);
    CHECK(Settings::AsInt("1e20") == 0);
    CHECK(Settings::AsInt("-1e20") == 0);
    CHECK(Settings::AsInt("42") == 42);

    const auto j = Json::parse(R"({ "a": "nan", "b": "inf", "c": "-inf", "d": "3.25" })");
    CHECK(FloatOf(j, "a", 7.0f) == 7.0f);
    CHECK(FloatOf(j, "b", 7.0f) == 7.0f);
    CHECK(FloatOf(j, "c", 7.0f) == 7.0f);
    CHECK(FloatOf(j, "d", 7.0f) == 3.25f);
}
