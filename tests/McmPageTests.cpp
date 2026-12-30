#include <catch2/catch_test_macros.hpp>

#include <unordered_map>

#include "surfaces/mcm/Page.h"
#include "surfaces/mcm/Translate.h"

using namespace Lodestar::Mcm;

namespace
{
    // As the game's translator would: "$" keys are left as they are here.
    const auto kAsIs = [](const std::string& a_text) { return a_text; };
}

TEST_CASE("options are placed left to right by default, two to a row, and their ids carry the page")
{
    Page page;
    page.Begin("General", 0, "My Mod");
    CHECK(page.Add(Type::kHeader, "Head", "", 0, 0, "") == 256 + 0);
    CHECK(page.Add(Type::kToggle, "On", "", 1, 0, "") == 256 + 1);
    CHECK(page.Add(Type::kText, "Name", "Value", 0, 0, "") == 256 + 2);
    page.End();
    CHECK(page.Number() == 1);
    CHECK(page.At(1)->type == Type::kToggle);
}

TEST_CASE("the opening page is page 0, and its title is the mod's name")
{
    Page page;
    page.Begin("", -1, "My Mod");
    CHECK(page.Add(Type::kText, "Hi", "", 0, 0, "") == 0);
    page.End();
    CHECK(page.ToJson(kAsIs)["title"] == "My Mod");
    CHECK(page.ToJson(kAsIs)["number"] == 0);
}

TEST_CASE("top to bottom fills the left column first: the cursor moves two places at a time")
{
    Page page;
    page.Begin("P", 1, "M");
    page.SetCursorFillMode(kTopToBottom);
    CHECK(page.Add(Type::kText, "a", "", 0, 0, "") % 256 == 0);
    CHECK(page.Add(Type::kText, "b", "", 0, 0, "") % 256 == 2);
    page.SetCursorPosition(1);
    CHECK(page.Add(Type::kText, "c", "", 0, 0, "") % 256 == 1);
    CHECK(page.Add(Type::kText, "d", "", 0, 0, "") % 256 == 3);
}

TEST_CASE("a fill mode that is not SkyUI's is ignored, as is a cursor place at or past 128")
{
    Page page;
    page.Begin("P", 0, "M");
    page.SetCursorFillMode(7);
    page.SetCursorPosition(128);
    CHECK(page.Add(Type::kText, "a", "", 0, 0, "") % 256 == 0);
    CHECK(page.Add(Type::kText, "b", "", 0, 0, "") % 256 == 1);
}

TEST_CASE("the page holds 128 options and refuses the 129th")
{
    Page page;
    page.Begin("P", 0, "M");
    for (int i = 0; i < kPlaces; ++i) {
        REQUIRE(page.Add(Type::kEmpty, "", "", 0, 0, "") == 256 + i);
    }
    CHECK(page.Add(Type::kText, "over", "", 0, 0, "") == -1);
}

TEST_CASE("options can only be added while the page is built, and changed only after")
{
    Page        page;
    std::string error;
    page.Begin("P", 0, "M");
    const int toggle = page.Add(Type::kToggle, "On", "", 0, 0, "");
    CHECK_FALSE(page.SetValue(toggle, Type::kToggle, std::nullopt, 1.0f, &error));
    CHECK(error == "Cannot modify option data while in OnPageReset()");
    CHECK_FALSE(page.SetFlags(toggle, Flag::kDisabled, &error));
    page.End();
    CHECK(page.Add(Type::kText, "late", "", 0, 0, "", &error) == -1);
    CHECK(error == "Cannot add option late outside of OnPageReset()");
    CHECK(page.SetValue(toggle, Type::kToggle, std::nullopt, 1.0f) == 0);
    CHECK(page.At(0)->numValue == 1.0f);
    CHECK(page.SetFlags(toggle, Flag::kDisabled) == 0);
    CHECK(page.At(0)->flags == Flag::kDisabled);
}

TEST_CASE("a value is set only on an option of the setter's type")
{
    Page        page;
    std::string error;
    page.Begin("P", 0, "M");
    const int text = page.Add(Type::kText, "Name", "old", 0, 0, "");
    page.End();
    CHECK_FALSE(page.SetValue(text, Type::kToggle, std::nullopt, 1.0f, &error));
    CHECK(error.starts_with("Option type mismatch. Expected toggle option"));
    CHECK(page.SetValue(text, Type::kText, "new", std::nullopt) == 0);
    CHECK(page.At(0)->strValue == "new");
}

TEST_CASE("only an option id's place is used, as in SkyUI")
{
    Page page;
    page.Begin("P", 0, "M");
    page.Add(Type::kToggle, "On", "", 0, 0, "");
    page.End();
    // The id of the same place on the third page.
    CHECK(page.SetValue(3 * 256 + 0, Type::kToggle, std::nullopt, 1.0f) == 0);
}

TEST_CASE("an option added with a state name is found by it, without regard to case, and a name is used once")
{
    Page        page;
    std::string error;
    page.Begin("P", 2, "M");
    page.Add(Type::kText, "a", "", 0, 0, "");
    CHECK(page.Add(Type::kToggle, "b", "", 0, 0, "ToggleState") == 3 * 256 + 1);
    CHECK(page.Add(Type::kToggle, "c", "", 0, 0, "togglestate", &error) == -1);
    CHECK(error == "State option name togglestate is already in use");
    page.End();
    CHECK(page.StateOf(1) == "ToggleState");
    CHECK(page.StateOf(0).empty());
    CHECK(page.OptionOf("TOGGLESTATE") == 3 * 256 + 1);
    CHECK(page.OptionOf("missing") == -1);
    CHECK(page.OptionOf("") == -1);
}

TEST_CASE("building a page again starts from nothing: options, states, cursor, fill and picture")
{
    Page page;
    page.Begin("P", 0, "M");
    page.SetCursorFillMode(kTopToBottom);
    page.Add(Type::kToggle, "a", "", 0, 0, "s");
    page.LoadContent("logo.dds", 1, 2);
    page.End();
    page.Begin("P", 0, "M");
    CHECK(page.At(0)->type == Type::kEmpty);
    CHECK(page.OptionOf("s") == -1);
    CHECK(page.Add(Type::kText, "a", "", 0, 0, "") % 256 == 0);
    CHECK(page.Add(Type::kText, "b", "", 0, 0, "") % 256 == 1);
    page.End();
    CHECK_FALSE(page.ToJson(kAsIs).contains("content"));
}

TEST_CASE("a dialog starts with SkyUI's settings, and its setters are heard only in its own Open event")
{
    Page page;
    page.BeginDialog(Stage::kSlider, 4);
    CHECK(page.In(Stage::kSlider));
    CHECK_FALSE(page.In(Stage::kMenu));
    const auto& slider = page.Dialog();
    CHECK(slider.sliderStart == 0.0f);
    CHECK(slider.sliderDefault == 0.0f);
    CHECK(slider.sliderMin == 0.0f);
    CHECK(slider.sliderMax == 1.0f);
    CHECK(slider.sliderInterval == 1.0f);
    page.EndDialog();
    CHECK_FALSE(page.In(Stage::kSlider));

    page.BeginDialog(Stage::kMenu, 2);
    CHECK(page.Dialog().menuStart == -1);
    CHECK(page.Dialog().menuDefault == -1);
    page.BeginDialog(Stage::kColor, 2);
    CHECK(page.Dialog().colorStart == -1);
    CHECK(page.Dialog().colorDefault == -1);
}

TEST_CASE("what goes to the page: options up to the last one, empty places as their index alone")
{
    Page page;
    page.Begin("General", 0, "M");
    page.SetCursorPosition(3);
    page.Add(Type::kSlider, "Speed", "{1} %", 2.5f, Flag::kDisabled, "");
    page.End();
    const auto json = page.ToJson(kAsIs);
    REQUIRE(json["options"].size() == 4);
    CHECK(json["options"][0] == Json{ { "index", 0 }, { "type", 0 } });
    const auto& slider = json["options"][3];
    CHECK(slider["text"] == "Speed");
    CHECK(slider["value"] == "{1} %");
    CHECK(slider["number"] == 2.5f);
    CHECK(slider["flags"] == Flag::kDisabled);
    CHECK(json["name"] == "General");
}

TEST_CASE("texts are translated on the way to the page, a slider's format string is not")
{
    Page page;
    page.Begin("$Page", 0, "M");
    page.Add(Type::kText, "$Name", "$Value", 0, 0, "");
    page.Add(Type::kSlider, "$Size", "$Format{0}", 1, 0, "");
    page.End();
    const auto upper = [](const std::string& a_text) { return a_text.starts_with('$') ? a_text.substr(1) + "!" : a_text; };
    const auto json = page.ToJson(upper);
    CHECK(json["name"] == "Page!");
    CHECK(json["options"][0]["text"] == "Name!");
    CHECK(json["options"][0]["value"] == "Value!");
    CHECK(json["options"][1]["text"] == "Size!");
    CHECK(json["options"][1]["value"] == "$Format{0}");
}

TEST_CASE("a key map option's key goes to the page by name, and comes back by name")
{
    CHECK(KeyNameOf(0x22) == "KeyG");
    CHECK(KeyNameOf(0x3B) == "F1");
    CHECK(KeyNameOf(256) == "Mouse1");
    CHECK(KeyNameOf(263) == "Mouse8");
    CHECK(KeyNameOf(264) == "WheelUp");
    CHECK(KeyNameOf(266) == "DpadUp");
    CHECK(KeyNameOf(276) == "A");
    CHECK(KeyNameOf(281) == "RT");
    CHECK(KeyNameOf(-1).empty());
    CHECK(KeyNameOf(300).empty());
    for (const int code : { 0x22, 0x3B, 256, 263, 264, 265, 266, 276, 281 }) {
        CHECK(KeyCodeOf(KeyNameOf(code)) == code);
    }
    CHECK(KeyCodeOf("") == -1);
    CHECK(KeyCodeOf("Nope") == -1);

    Page page;
    page.Begin("P", 0, "M");
    page.Add(Type::kKeyMap, "Hotkey", "", 0x22, 0, "");
    page.End();
    CHECK(page.ToJson(kAsIs)["options"][0]["key"] == "KeyG");
}

TEST_CASE("MCM translation resolves keys inside Flash HTML markup, nested placeholders, and embedded tokens")
{
    const std::unordered_map<std::string, std::string> table{
        { "$FF_Sandbox", "Sandboxing" },
        { "$FF_Stealth", "Stealth" },
        { "$FF_CatchUp", "Catch Up (Teleport)" },
        { "$FF_SaySubmenu", "I need a moment of your time. (NFF)" },
        { "$FF_OutfitCreateMenu", "I'd like to create an outfit for you." },
        { "$FF_Outfits_0", "Standard" },
        { "$FF_Cancel", "Cancel" },
        { "$FF_SandboxDS", "It is AI Package-based.\\n(Default: On)" },
        { "$FF_FavoritesTitle{}", "Favorites ({})" },
        { "$FF_Wrap{}", "[{}]" },
        { "$FF_All", "All" },
        { "$Key With Spaces", "Spaced Value" },
        { "$EverywhereBoldFont", "WRONG_SHOULD_NOT_TRANSLATE_TAG_ATTR" },
        { "$NestedOuter", "<font color='#FFFFFF'>$FF_Stealth</font>" },
        { "$SelfLoop", "$SelfLoop" },
        { "$ATLAS_GlobalMarkerSettings", "GLOBAL MARKER SETTINGS" },
        { "$ATLAS_HELP", "HELP" },
        { "$ATLAS_Towns&Settlements", "TOWNS & SETTLEMENTS" },
        { "$ATLAS_WARNING!", "WARNING!" },
    };
    const auto lookup = [&](std::string_view a_key) -> std::optional<std::string> {
        if (const auto it = table.find(std::string{ a_key }); it != table.end()) {
            return it->second;
        }
        return std::nullopt;
    };

    // Exact NFF header pattern: translation key wrapped in <font color=...>.
    CHECK(TranslateText("<font color='#A2A4F4'>$FF_Sandbox</font>", lookup) == "<font color='#A2A4F4'>Sandboxing</font>");
    CHECK(TranslateText("<font color='#A2A4F4'><b>$FF_CatchUp</b></font>", lookup) == "<font color='#A2A4F4'><b>Catch Up (Teleport)</b></font>");

    // Exact Atlas Map Markers patterns: colored headers/values, punctuated keys (&, !), and stray quote typo in tag.
    CHECK(TranslateText("<font color='#FF9900'>$ATLAS_GlobalMarkerSettings</font>", lookup) ==
          "<font color='#FF9900'>GLOBAL MARKER SETTINGS</font>");
    CHECK(TranslateText("<font color='#FFFF66'>$ATLAS_HELP</font>", lookup) == "<font color='#FFFF66'>HELP</font>");
    CHECK(TranslateText("<font color='#FFCC66'>$ATLAS_Towns&Settlements</font>", lookup) ==
          "<font color='#FFCC66'>TOWNS & SETTLEMENTS</font>");
    CHECK(TranslateText("<font color='#FF0000''>$ATLAS_WARNING!</font>", lookup) == "<font color='#FF0000''>WARNING!</font>");
    CHECK(TranslateText(" $ATLAS_Towns&Settlements ", lookup) == " TOWNS & SETTLEMENTS ");
    CHECK(TranslateText("Note: $ATLAS_WARNING! and $FF_Stealth.", lookup) == "Note: WARNING! and Stealth.");

    // Tag attributes containing '$' (like Flash font names) must stay untouched.
    CHECK(TranslateText("<font face='$EverywhereBoldFont' color='#A2A4F4'>$FF_Stealth</font>", lookup) ==
          "<font face='$EverywhereBoldFont' color='#A2A4F4'>Stealth</font>");

    // SkyUI Translator.translateNested syntax ("$Key{sub}", nested braces, and embedded tokens).
    CHECK(TranslateText("$FF_FavoritesTitle{3}", lookup) == "Favorites (3)");
    CHECK(TranslateText("<font color='#A2A4F4'>$FF_FavoritesTitle{$FF_All}</font>", lookup) ==
          "<font color='#A2A4F4'>Favorites (All)</font>");
    CHECK(TranslateText("$FF_Wrap{$FF_FavoritesTitle{$FF_All}}", lookup) == "[Favorites (All)]");
    CHECK(TranslateText("  $FF_FavoritesTitle{5}  ", lookup) == "  Favorites (5)  ");
    CHECK(TranslateText("Prefix $FF_Wrap{$FF_FavoritesTitle{2}} suffix", lookup) == "Prefix [Favorites (2)] suffix");

    // Whole-run keys with spaces, embedded tokens, and literal '<' comparisons.
    CHECK(TranslateText("$Key With Spaces", lookup) == "Spaced Value");
    CHECK(TranslateText("Section: $FF_Sandbox / $FF_Stealth", lookup) == "Section: Sandboxing / Stealth");
    CHECK(TranslateText("5 < $FF_Stealth", lookup) == "5 < Stealth");
    CHECK(TranslateText("Costs $100", lookup) == "Costs $100");

    // Literal "\n" escapes from Skyrim translation files become real newlines.
    CHECK(TranslateText("$FF_SandboxDS", lookup) == "It is AI Package-based.\n(Default: On)");

    // NFF dialogue topic and message box keys (plain and with surrounding text/markup).
    CHECK(TranslateText("$FF_SaySubmenu", lookup) == "I need a moment of your time. (NFF)");
    CHECK(TranslateText("$FF_OutfitCreateMenu", lookup) == "I'd like to create an outfit for you.");
    CHECK(TranslateText("$FF_Outfits_0", lookup) == "Standard");
    CHECK(TranslateText("$FF_Cancel", lookup) == "Cancel");
    CHECK(TranslateText("<font color='#FFFFFF'>Lydia</font>: $FF_SaySubmenu", lookup) ==
          "<font color='#FFFFFF'>Lydia</font>: I need a moment of your time. (NFF)");

    // Recursive translation resolves nested keys and terminates cleanly on self-loops.
    CHECK(TranslateText("$NestedOuter", lookup) == "<font color='#FFFFFF'>Stealth</font>");
    CHECK(TranslateText("$SelfLoop", lookup) == "$SelfLoop");
}

TEST_CASE("MCM TranslateText falls through to secondary translator when primary leaves key unchanged (ISS-0091)")
{
    const std::unordered_map<std::string, std::string> primary{
        { "$GLOBAL_KEY", "From Global" },
        { "$DBREV_PAGE_DEFAULTS", "$DBREV_PAGE_DEFAULTS" },
    };
    const std::unordered_map<std::string, std::string> journalTranslator{
        { "$DBREV_PAGE_DEFAULTS", "Defaults" },
        { "$DBREV_OPT_DEF_MALE", "New Male Characters" },
    };
    const auto chained = [&](std::string_view a_key) -> std::optional<std::string> {
        if (const auto it = primary.find(std::string{ a_key }); it != primary.end() && !it->second.empty() && it->second != a_key) {
            return it->second;
        }
        if (const auto it = journalTranslator.find(std::string{ a_key }); it != journalTranslator.end() && !it->second.empty() && it->second != a_key) {
            return it->second;
        }
        return std::nullopt;
    };

    CHECK(TranslateText("$GLOBAL_KEY", chained) == "From Global");
    CHECK(TranslateText("$DBREV_PAGE_DEFAULTS", chained) == "Defaults");
    CHECK(TranslateText("<font color='#FFFFFF'>$DBREV_OPT_DEF_MALE</font>", chained) == "<font color='#FFFFFF'>New Male Characters</font>");
    CHECK(TranslateText("Tab: $DBREV_PAGE_DEFAULTS", chained) == "Tab: Defaults");
    CHECK(TranslateText("$UNRESOLVED_KEY", chained) == "$UNRESOLVED_KEY");
}
