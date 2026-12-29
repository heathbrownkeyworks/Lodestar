#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <unordered_map>

#include "surfaces/mcm/Memory.h"

using namespace Lodestar::Mcm;
using namespace Lodestar::Mcm::Memory;

namespace
{
    // A page as a mod builds it: two toggles with the same label, one with a state, a slider and a menu.
    Page Built(float a_slider = 50.0f, float a_first = 0.0f)
    {
        Page page;
        page.Begin("Combat", 0, "Mod");
        page.Add(Type::kHeader, "Combat", "", 0.0f, 0, "");
        page.Add(Type::kToggle, "Enabled", "", a_first, 0, "");
        page.Add(Type::kToggle, "Enabled", "", 1.0f, 0, "");
        page.Add(Type::kToggle, "Bleedout", "", 0.0f, 0, "bleedout");
        page.Add(Type::kSlider, "Damage", "{0} %", a_slider, 0, "");
        page.Add(Type::kMenu, "Style", "Archer", 0.0f, 0, "");
        page.End();
        return page;
    }
}

TEST_CASE("memory: an option is found again by its state name, or its label and type and which of them it is")
{
    const auto page = Built();
    const auto second = SettingAt(page, 2);
    REQUIRE(second);
    CHECK(second->label == "Enabled");
    CHECK(second->nth == 1);
    CHECK(second->state.empty());
    CHECK(Find(page, *second) == 2);

    const auto stated = SettingAt(page, 3);
    REQUIRE(stated);
    CHECK(stated->state == "bleedout");
    CHECK(Find(page, *stated) == 3);

    // Page names match without regard to case, as Papyrus compares strings.
    auto diffCase = *stated;
    diffCase.page = "combat";
    CHECK(Find(page, diffCase) == 3);
    CHECK(stated->SameOption(diffCase));

    // Not on another page, and nothing for a header.
    auto elsewhere = *stated;
    elsewhere.page = "Magic";
    CHECK(Find(page, elsewhere) == -1);
    CHECK_FALSE(SettingAt(page, 0));
}

TEST_CASE("memory: a slider keeps its value, not its format; the value as remembered is seen as such")
{
    const auto page = Built(75.0f);
    const auto slider = SettingAt(page, 4);
    REQUIRE(slider);
    CHECK(slider->text.empty());
    CHECK(slider->number == 75.0f);
    CHECK(AsRemembered(*page.At(4), *slider));
    const auto other = Built(50.0f);
    CHECK_FALSE(AsRemembered(*other.At(4), *slider));
    const auto menu = SettingAt(page, 5);
    REQUIRE(menu);
    CHECK(menu->text == "Archer");
    CHECK(AsRemembered(*page.At(5), *menu));
}

TEST_CASE("memory: a changed option keeps its place in the mod's order; mods are their name and plugin")
{
    Profile profile;
    const auto page = Built();
    profile.Remember("Mod", "Mod.esp", *SettingAt(page, 1));
    profile.Remember("Mod", "Mod.esp", *SettingAt(page, 4));
    auto again = *SettingAt(page, 1);
    again.number = 1.0f;
    profile.Remember("Mod", "Mod.esp", again);
    const auto* mod = profile.Of("Mod", "Mod.esp");
    REQUIRE(mod);
    REQUIRE(mod->settings.size() == 2);
    CHECK(mod->settings[0].label == "Enabled");
    CHECK(mod->settings[0].number == 1.0f);
    CHECK(profile.Count() == 2);
    CHECK_FALSE(profile.Of("Mod", "Other.esp"));
    CHECK(profile.Forget("Mod", "Mod.esp"));
    CHECK(profile.Count() == 0);
}

TEST_CASE("memory: one setting is forgotten by its place; a mod left with none goes; Clear forgets every mod")
{
    Profile profile;
    const auto page = Built();
    profile.Remember("Mod", "Mod.esp", *SettingAt(page, 1));
    profile.Remember("Mod", "Mod.esp", *SettingAt(page, 4));
    profile.Remember("Other", "Other.esp", *SettingAt(page, 5));
    CHECK_FALSE(profile.ForgetSetting("Mod", "Mod.esp", 2));
    CHECK_FALSE(profile.ForgetSetting("None", "None.esp", 0));
    CHECK(profile.ForgetSetting("Mod", "Mod.esp", 0));
    const auto* mod = profile.Of("Mod", "Mod.esp");
    REQUIRE(mod);
    REQUIRE(mod->settings.size() == 1);
    CHECK(mod->settings[0].label == "Damage");
    CHECK(profile.ForgetSetting("Mod", "Mod.esp", 0));
    CHECK_FALSE(profile.Of("Mod", "Mod.esp"));
    CHECK(profile.Mods().size() == 1);
    profile.Clear();
    CHECK(profile.Count() == 0);
    CHECK(profile.Mods().empty());
}

TEST_CASE("memory: a profile goes to JSON and back whole; settings of unknown types are dropped")
{
    Profile profile;
    const auto page = Built();
    for (int place : { 1, 2, 3, 4, 5 }) {
        profile.Remember("Mod", "Mod.esp", *SettingAt(page, place));
    }
    auto json = profile.ToJson();
    json["mods"][0]["settings"].push_back({ { "type", "header" }, { "label", "x" } });
    const auto back = Profile::FromJson(json);
    REQUIRE(back.Count() == 5);
    const auto* mod = back.Of("Mod", "Mod.esp");
    REQUIRE(mod);
    CHECK(mod->settings[1].nth == 1);
    CHECK(mod->settings[2].state == "bleedout");
    CHECK(mod->settings[3].type == Type::kSlider);
    CHECK(Profile::FromJson(Json::parse("[1,2]")).Count() == 0);
}

TEST_CASE("memory: profile names a file can have")
{
    CHECK(ValidProfileName("Default"));
    CHECK(ValidProfileName("Survival run 2"));
    CHECK_FALSE(ValidProfileName(""));
    CHECK_FALSE(ValidProfileName("a/b"));
    CHECK_FALSE(ValidProfileName("what?"));
    CHECK_FALSE(ValidProfileName(".."));
    CHECK_FALSE(ValidProfileName("trailing."));
    CHECK_FALSE(ValidProfileName(std::string(41, 'a')));
    CHECK_FALSE(ValidProfileName("memory"));
    CHECK_FALSE(ValidProfileName("Memory"));
    CHECK_FALSE(ValidProfileName("con"));
    CHECK_FALSE(ValidProfileName("LPT1"));
    CHECK(ValidProfileName("Memories"));
}

TEST_CASE("memory: auto-restore modes parse case-insensitively with 'both' as default")
{
    CHECK(AutoRestoreOf("both") == AutoRestore::kBoth);
    CHECK(AutoRestoreOf("newgame") == AutoRestore::kNewGame);
    CHECK(AutoRestoreOf("NewGame") == AutoRestore::kNewGame);
    CHECK(AutoRestoreOf("manual") == AutoRestore::kManual);
    CHECK(AutoRestoreOf("MANUAL") == AutoRestore::kManual);
    CHECK(AutoRestoreOf("unknown") == AutoRestore::kBoth);
    CHECK(AutoRestoreOf("") == AutoRestore::kBoth);
    CHECK(AutoRestoreKey(AutoRestore::kBoth) == "both");
    CHECK(AutoRestoreKey(AutoRestore::kNewGame) == "newgame");
    CHECK(AutoRestoreKey(AutoRestore::kManual) == "manual");
}

TEST_CASE("memory: exclusions load shipped defaults and user INI overrides, matching plugin or display name")
{
    Exclusions exclusions;
    exclusions.LoadDefaults(
        "; Shipped defaults\n"
        "[Exclude]\n"
        "DynDOLOD.esm\n"
        "Some Scripted Mod\n");
    exclusions.LoadUser(
        "\xEF\xBB\xBF"
        "# Bare lines before section header count as Exclude\n"
        "nwsFollowerFramework.esp\n"
        "[Exclude]\n"
        "  Custom Mod  \n"
        "[Include]\n"
        "dyndolod.esm\n");

    CHECK(exclusions.DefaultCount() == 2);
    CHECK(exclusions.UserExcludeCount() == 2);
    CHECK(exclusions.UserIncludeCount() == 1);

    // User [Include] overrides shipped default (case-insensitive).
    CHECK(exclusions.KindOf("DynDOLOD", "DynDOLOD.esm") == ExclusionKind::kNone);
    CHECK_FALSE(exclusions.IsExcluded("DynDOLOD", "DynDOLOD.esm"));

    // Shipped default matched by display name.
    CHECK(exclusions.KindOf("some scripted mod", "Scripted.esp") == ExclusionKind::kDefault);
    CHECK(exclusions.IsExcluded("some scripted mod", "Scripted.esp"));

    // User exclusions matched by plugin or display name.
    CHECK(exclusions.KindOf("Nether's Follower Framework", "nwsFollowerFramework.esp") == ExclusionKind::kUser);
    CHECK(exclusions.KindOf("Custom Mod", "Custom.esp") == ExclusionKind::kUser);
    CHECK(exclusions.KindOf("Unrelated", "Other.esp") == ExclusionKind::kNone);
}

TEST_CASE("memory: toggling Exclude and Include updates user INI cleanly and roundtrips")
{
    Exclusions exclusions;
    exclusions.LoadDefaults("[Exclude]\nDynDOLOD.esm\n");

    // Excluding a regular mod records its plugin filename.
    CHECK(exclusions.Exclude("NFF", "nwsFollowerFramework.esp"));
    CHECK_FALSE(exclusions.Exclude("NFF", "nwsFollowerFramework.esp"));
    CHECK(exclusions.KindOf("NFF", "nwsFollowerFramework.esp") == ExclusionKind::kUser);

    // Including a shipped default adds it to [Include]; re-excluding removes it from [Include] without polluting [Exclude].
    CHECK(exclusions.Include("DynDOLOD", "DynDOLOD.esm"));
    CHECK(exclusions.KindOf("DynDOLOD", "DynDOLOD.esm") == ExclusionKind::kNone);
    CHECK(exclusions.UserIncludeCount() == 1);

    const std::string ini = exclusions.FormatUserIni();
    Exclusions        reloaded;
    reloaded.LoadDefaults("[Exclude]\nDynDOLOD.esm\n");
    reloaded.LoadUser(ini);
    CHECK(reloaded.KindOf("NFF", "nwsFollowerFramework.esp") == ExclusionKind::kUser);
    CHECK(reloaded.KindOf("DynDOLOD", "DynDOLOD.esm") == ExclusionKind::kNone);

    // Re-excluding DynDOLOD removes it from [Include] and returns it to kDefault.
    CHECK(reloaded.Exclude("DynDOLOD", "DynDOLOD.esm"));
    CHECK(reloaded.KindOf("DynDOLOD", "DynDOLOD.esm") == ExclusionKind::kDefault);
    CHECK(reloaded.UserIncludeCount() == 0);

    // Including a user-excluded mod removes it from [Exclude].
    CHECK(reloaded.Include("NFF", "nwsFollowerFramework.esp"));
    CHECK(reloaded.KindOf("NFF", "nwsFollowerFramework.esp") == ExclusionKind::kNone);
    CHECK(reloaded.UserExcludeCount() == 0);
}

TEST_CASE("memory: Trim, SamePage, StripMarkup, NormalizeLabel, and StringsMatch normalize safely")
{
    CHECK(Trim("  \t hello \r\n ") == "hello");
    CHECK(Trim("   ").empty());

    CHECK(SamePage(" Crosshair", "crosshair"));
    CHECK(SamePage("General ", "general"));
    CHECK(SamePage("", ""));
    CHECK_FALSE(SamePage("   ", ""));
    CHECK_FALSE(SamePage("", "   "));
    CHECK_FALSE(SamePage("Combat", "Magic"));

    CHECK(StripMarkup("<font color='#FF0000'><b>Hello</b><br/>World</font>") == "Hello World");
    CHECK(StripMarkup("  A<br>B  ") == "A B");
    CHECK(NormalizeLabel("<font color='#A2A4F4'>Immersive   Armors</font> (4)") == "immersive armors");
    CHECK(NormalizeLabel("Mod Name (Beta)") == "mod name (beta)");
    CHECK(NormalizeLabel("Single (12)") == "single");

    const std::unordered_map<std::string, std::string> tr{
        { "$OPT_ON", "Enabled" },
        { "$OPT_ENABLED", "enabled" },
    };
    const TranslateFn translate = [&](std::string_view a_key) {
        if (const auto it = tr.find(std::string{ a_key }); it != tr.end()) {
            return it->second;
        }
        return std::string{ a_key };
    };
    CHECK(StringsMatch("Archer", " archer "));
    CHECK_FALSE(StringsMatch("", "   "));
    CHECK(StringsMatch("$OPT_ON", "Enabled", translate));
    CHECK(StringsMatch("$OPT_ON", "$OPT_ENABLED", translate));
    CHECK_FALSE(StringsMatch("$OPT_ON", "Disabled", translate));
}

TEST_CASE("memory: SectionOf resolves column-aware headers and section round-trips cleanly in v1 JSON")
{
    Page page;
    page.Begin("General", 0, "Mod");
    page.SetCursorFillMode(kLeftToRight);
    // Row 0: left full-row header, empty right partner (0, 1).
    page.Add(Type::kHeader, "<font color='#FFFF00'>Global</font>", "", 0.0f, 0, "");
    page.SetCursorPosition(2);
    // Row 1: left toggle (2), right toggle (3) both inherit full-row "Global".
    page.Add(Type::kToggle, "Left Global", "", 1.0f, 0, "");
    page.Add(Type::kToggle, "Right Global", "", 0.0f, 0, "");
    // Row 2: left header (4) + right header (5) — separate columns.
    page.Add(Type::kHeader, "Left Sec", "", 0.0f, 0, "");
    page.Add(Type::kHeader, "Right Sec", "", 0.0f, 0, "");
    // Row 3: left toggle (6) -> Left Sec, right toggle (7) -> Right Sec.
    page.Add(Type::kToggle, "Opt", "", 1.0f, 0, "");
    page.Add(Type::kToggle, "Opt", "", 0.0f, 0, "");
    page.End();

    CHECK(SectionOf(page, -1).empty());
    CHECK(SectionOf(page, kPlaces).empty());
    CHECK(SectionOf(page, 2) == "<font color='#FFFF00'>Global</font>");
    CHECK(SectionOf(page, 3) == "<font color='#FFFF00'>Global</font>");
    CHECK(SectionOf(page, 6) == "Left Sec");
    CHECK(SectionOf(page, 7) == "Right Sec");

    // TOP_TO_BOTTOM column isolation: right column header does not bleed left.
    Page colPage;
    colPage.Begin("Cols", 0, "Mod");
    colPage.SetCursorFillMode(kTopToBottom);
    colPage.Add(Type::kHeader, "ColL", "", 0.0f, 0, "");      // 0
    colPage.Add(Type::kToggle, "Item", "", 1.0f, 0, "");      // 2
    colPage.SetCursorPosition(1);
    colPage.Add(Type::kHeader, "ColR", "", 0.0f, 0, "");      // 1
    colPage.Add(Type::kToggle, "Item", "", 0.0f, 0, "");      // 3
    colPage.End();
    CHECK(SectionOf(colPage, 2) == "ColL");
    CHECK(SectionOf(colPage, 3) == "ColR");

    // v1 JSON round-trip: section omitted when empty, preserved when set, defaults to "" when missing.
    Profile profile;
    auto    withSec = *SettingAt(page, 6);
    CHECK(withSec.section == "Left Sec");
    Setting legacy;
    legacy.page = "General";
    legacy.label = "Legacy";
    legacy.type = Type::kToggle;
    legacy.number = 1.0f;
    profile.Remember("Mod", "Mod.esp", withSec);
    profile.Remember("Mod", "Mod.esp", legacy);

    auto json = profile.ToJson();
    CHECK(json["version"] == 1);
    CHECK(json["mods"][0]["settings"][0]["section"] == "Left Sec");
    CHECK_FALSE(json["mods"][0]["settings"][1].contains("section"));

    const auto back = Profile::FromJson(json);
    const auto* mod = back.Of("Mod", "Mod.esp");
    REQUIRE(mod);
    REQUIRE(mod->settings.size() == 2);
    CHECK(mod->settings[0].section == "Left Sec");
    CHECK(mod->settings[1].section.empty());
}

TEST_CASE("memory: CanRemember skips disabled, hidden, empty, and anonymous options; SettingAt masks color and ignores stated nth")
{
    Option disabled;
    disabled.added = true;
    disabled.type = Type::kToggle;
    disabled.text = "ReadOnly";
    disabled.flags = Flag::kDisabled;
    CHECK_FALSE(CanRemember(disabled));

    Option hidden;
    hidden.added = true;
    hidden.type = Type::kToggle;
    hidden.text = "Hidden";
    hidden.flags = Flag::kHidden;
    CHECK_FALSE(CanRemember(hidden));

    Option unadded;
    unadded.added = false;
    unadded.type = Type::kToggle;
    unadded.text = "Unadded";
    CHECK_FALSE(CanRemember(unadded));

    Option anonymous;
    anonymous.added = true;
    anonymous.type = Type::kToggle;
    anonymous.text = "<font color='#FFFFFF'></font>";
    CHECK_FALSE(CanRemember(anonymous));

    Option statedBlankLabel;
    statedBlankLabel.added = true;
    statedBlankLabel.type = Type::kToggle;
    statedBlankLabel.state = "MY_STATE";
    statedBlankLabel.text = "";
    CHECK(CanRemember(statedBlankLabel));

    Page page;
    page.Begin("Mix", 0, "Mod");
    page.Add(Type::kToggle, "Flag", "", 1.0f, 0, "STATED_FLAG");  // 0 (stated)
    page.Add(Type::kToggle, "Flag", "", 0.0f, 0, "");             // 1 (stateless -> nth must be 0!)
    page.Add(Type::kColor, "Tint", "", -1.0f, 0, "tint");         // 2 (masked to 0xFFFFFF)
    page.Add(Type::kToggle, "Info", "", 1.0f, Flag::kDisabled, "");
    page.End();

    const auto stateless = SettingAt(page, 1);
    REQUIRE(stateless);
    CHECK(stateless->nth == 0);

    const auto color = SettingAt(page, 2);
    REQUIRE(color);
    CHECK(color->number == static_cast<float>(0xFFFFFFu));

    CHECK_FALSE(SettingAt(page, 3));
}

TEST_CASE("memory: SameOption upgrades legacy empty-section entries in place and distinguishes non-empty sections")
{
    Setting statedA{ "Combat", "", "MyState", "A", 0, Type::kToggle, 1.0f, "" };
    Setting statedB{ "combat", "", "mystate", "Renamed", 0, Type::kToggle, 0.0f, "" };
    CHECK(statedA.SameOption(statedB));

    Setting secA{ "Main", "Audio", "", "Volume", 0, Type::kSlider, 50.0f, "" };
    Setting secB{ "Main", "<b>video</b>", "", "Volume", 0, Type::kSlider, 80.0f, "" };
    Setting secAMarkup{ "Main", "<font color='#fff'>AUDIO</font>", "", "Volume", 0, Type::kSlider, 70.0f, "" };
    Setting legacyNoSec{ "Main", "", "", "Volume", 0, Type::kSlider, 20.0f, "" };
    CHECK_FALSE(secA.SameOption(secB));
    CHECK(secA.SameOption(secAMarkup));
    CHECK(legacyNoSec.SameOption(secA));

    // Legacy entry upgrades in place when re-recorded with a section.
    Profile profile;
    profile.Remember("Mod", "Mod.esp", legacyNoSec);
    profile.Remember("Mod", "Mod.esp", secA);
    REQUIRE(profile.Count() == 1);
    CHECK(profile.Of("Mod", "Mod.esp")->settings[0].section == "Audio");
    CHECK(profile.Of("Mod", "Mod.esp")->settings[0].number == 50.0f);

    // Distinct non-empty section adds a second entry.
    profile.Remember("Mod", "Mod.esp", secB);
    CHECK(profile.Count() == 2);

    // UpdateIfPresent modifies existing entries only and never inserts unknown ones.
    CHECK(profile.UpdateIfPresent("Mod", "Mod.esp", secAMarkup));
    CHECK(profile.Of("Mod", "Mod.esp")->settings[0].number == 70.0f);
    Setting unknown{ "Other", "", "unknown", "X", 0, Type::kToggle, 1.0f, "" };
    CHECK_FALSE(profile.UpdateIfPresent("Mod", "Mod.esp", unknown));
    CHECK(profile.Count() == 2);

    // SameOptionIgnoringPage matches opening page "" vs pages[0].
    Setting opening{ "", "", "WEIGHT_TOGGLE", "$SB_WeightMode", 0, Type::kMenu, 0.0f, "" };
    Setting firstPage{ "$SB_Settings", "", "weight_toggle", "$SB_WeightMode", 0, Type::kMenu, 0.0f, "" };
    CHECK_FALSE(opening.SameOption(firstPage));
    CHECK(opening.SameOptionIgnoringPage(firstPage));
}

TEST_CASE("memory: Find fallback chain handles CI state, state loss, section scoping, mixed nth, migration, and normalized labels")
{
    // Tier 1: CI state match. Tier 2: state-loss unique vs ambiguous.
    Page statePage;
    statePage.Begin("P", 0, "Mod");
    statePage.Add(Type::kToggle, "Renamed", "", 0.0f, 0, "MyState");  // 0
    statePage.Add(Type::kToggle, "Unique", "", 0.0f, 0, "");          // 1
    statePage.Add(Type::kToggle, "Dup", "", 0.0f, 0, "");             // 2
    statePage.Add(Type::kToggle, "Dup", "", 0.0f, 0, "");             // 3
    statePage.End();

    CHECK(Find(statePage, Setting{ "P", "", "mystate", "OldName", 0, Type::kToggle, 1.0f, "" }) == 0);
    CHECK(Find(statePage, Setting{ "P", "", "removed_state", "Unique", 0, Type::kToggle, 1.0f, "" }) == 1);
    CHECK(Find(statePage, Setting{ "P", "", "removed_state", "Dup", 0, Type::kToggle, 1.0f, "" }) == -1);
    CHECK(Find(statePage, Setting{ "OtherPage", "", "mystate", "OldName", 0, Type::kToggle, 1.0f, "" }, false) == 0);

    // Tier 3: section-scoped match survives nth drift in an earlier section; ambiguous in-section does NOT leak across sections.
    Page secPage;
    secPage.Begin("Sec", 0, "Mod");
    secPage.SetCursorFillMode(kTopToBottom);
    secPage.Add(Type::kHeader, "First", "", 0.0f, 0, "");          // 0
    secPage.Add(Type::kToggle, "Enable", "", 0.0f, 0, "");         // 2 (new item inserted)
    secPage.Add(Type::kToggle, "Enable", "", 0.0f, 0, "");         // 4
    secPage.Add(Type::kHeader, "Second", "", 0.0f, 0, "");         // 6
    secPage.Add(Type::kToggle, "Enable", "", 1.0f, 0, "");         // 8 (unique in Second)
    secPage.End();

    CHECK(Find(secPage, Setting{ "Sec", "Second", "", "Enable", 0, Type::kToggle, 1.0f, "" }) == 8);
    CHECK(Find(secPage, Setting{ "Sec", "First", "", "Enable", 9, Type::kToggle, 1.0f, "" }) == -1);

    // Tier 3: stateless nth ignores stated options; legacy mixed-nth fallback when nth >= stateless.size(); stateless->stated migration.
    Page mixedPage;
    mixedPage.Begin("Mix", 0, "Mod");
    mixedPage.Add(Type::kToggle, "Item", "", 0.0f, 0, "S1");  // 0 (stated)
    mixedPage.Add(Type::kToggle, "Item", "", 1.0f, 0, "");    // 1 (stateless #0)
    mixedPage.End();
    CHECK(Find(mixedPage, Setting{ "Mix", "", "", "Item", 0, Type::kToggle, 1.0f, "" }) == 1);
    CHECK(Find(mixedPage, Setting{ "Mix", "", "", "Item", 1, Type::kToggle, 1.0f, "" }) == 1);

    Page migratedPage;
    migratedPage.Begin("Mig", 0, "Mod");
    migratedPage.Add(Type::kToggle, "Only", "", 1.0f, 0, "NOW_STATED");  // 0
    migratedPage.End();
    CHECK(Find(migratedPage, Setting{ "Mig", "", "", "Only", 0, Type::kToggle, 1.0f, "" }) == 0);

    // Tier 4: normalized label strips markup and trailing count suffix ONLY when unique.
    Page normPage;
    normPage.Begin("Norm", 0, "Mod");
    normPage.Add(Type::kToggle, "<font color='#fff'>Immersive Armors</font> (7)", "", 1.0f, 0, "");  // 0
    normPage.Add(Type::kToggle, "Ambiguous (1)", "", 0.0f, 0, "");                                   // 1
    normPage.Add(Type::kToggle, "Ambiguous (2)", "", 0.0f, 0, "");                                   // 2
    normPage.End();
    CHECK(Find(normPage, Setting{ "Norm", "", "", "Immersive Armors (4)", 0, Type::kToggle, 1.0f, "" }) == 0);
    CHECK(Find(normPage, Setting{ "Norm", "", "", "Ambiguous (9)", 0, Type::kToggle, 1.0f, "" }) == -1);
}

TEST_CASE("memory: kMenu helpers enforce empty-text verification, translation, safe index resolution, and backfill")
{
    const TranslateFn translate = [](std::string_view a_text) {
        if (a_text == "$HIGH") return std::string{ "High" };
        if (a_text == "$LOW") return std::string{ "Low" };
        return std::string{ a_text };
    };

    Option liveMenu{ Type::kMenu, 0, "Quality", "High", 1.0f, "", true };
    Setting emptyText{ "G", "", "", "Quality", 0, Type::kMenu, 1.0f, "" };
    CHECK_FALSE(AsRemembered(liveMenu, emptyText, translate));

    Setting keyedText{ "G", "", "", "Quality", 0, Type::kMenu, 1.0f, "$HIGH" };
    CHECK(AsRemembered(liveMenu, keyedText, translate));

    // Duplicate labels: prefers savedIndex when text matches there.
    const std::vector<std::string> dups{ "Custom", "Custom", "Default" };
    CHECK(ResolveMenuIndex(dups, Setting{ "G", "", "", "M", 0, Type::kMenu, 1.0f, "Custom" }, translate) == 1);

    // Non-empty text moved to a different index.
    const std::vector<std::string> shifted{ "Off", "Low", "High" };
    CHECK(ResolveMenuIndex(shifted, Setting{ "G", "", "", "M", 0, Type::kMenu, 0.0f, "$HIGH" }, translate) == 2);

    // Non-empty text absent: MUST return -1, never fall back to saved index 0!
    CHECK(ResolveMenuIndex(shifted, Setting{ "G", "", "", "M", 0, Type::kMenu, 0.0f, "Fem2BNier" }, translate) == -1);

    // Empty text: never search options for "", use valid saved index or -1.
    const std::vector<std::string> withBlank{ "Zero", "", "Two" };
    CHECK(ResolveMenuIndex(withBlank, Setting{ "G", "", "", "M", 0, Type::kMenu, 0.0f, "" }, translate) == 0);
    CHECK(ResolveMenuIndex(withBlank, Setting{ "G", "", "", "M", 0, Type::kMenu, 9.0f, "" }, translate) == -1);

    // BackfillMenuText fills empty text and updates shifted index; ignores non-menu.
    Setting toFill{ "G", "", "", "M", 0, Type::kMenu, 0.0f, "" };
    CHECK(BackfillMenuText(toFill, 2, "High", "ShownHigh"));
    CHECK(toFill.text == "High");
    CHECK(toFill.number == 2.0f);
    CHECK_FALSE(BackfillMenuText(toFill, 2, "High", "ShownHigh"));

    Setting fallbackFill{ "G", "", "", "M", 0, Type::kMenu, 0.0f, "" };
    CHECK(BackfillMenuText(fallbackFill, 0, "", "ShownOnly"));
    CHECK(fallbackFill.text == "ShownOnly");

    Setting slider{ "G", "", "", "S", 0, Type::kSlider, 0.0f, "" };
    CHECK_FALSE(BackfillMenuText(slider, 1, "Nope", "Nope"));
}

TEST_CASE("memory: kSlider NormalizeSliderValue and SliderValuesMatch handle clamping, snapping, scale, and NaN/Inf")
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();

    CHECK(NormalizeSliderValue(150.0f, 0.0f, 100.0f, 1.0f) == 100.0f);
    CHECK(NormalizeSliderValue(-5.0f, 0.0f, 100.0f, 1.0f) == 0.0f);
    CHECK(NormalizeSliderValue(2.3f, 0.0f, 10.0f, 0.5f) == 2.5f);
    CHECK_FALSE(std::signbit(NormalizeSliderValue(-0.001f, 0.0f, 1.0f, 0.5f)));
    CHECK(NormalizeSliderValue(nan, 5.0f, 10.0f, 1.0f) == 5.0f);
    CHECK(NormalizeSliderValue(inf, nan, 10.0f, 1.0f) == 0.0f);

    const float big = 10000.0f;
    const float bigPlus1Ulp = std::nextafter(big, 20000.0f);
    CHECK(SliderValuesMatch(big, bigPlus1Ulp));
    CHECK_FALSE(SliderValuesMatch(0.5f, 0.50001f, 0.00001f));
    CHECK_FALSE(SliderValuesMatch(10.0f, 12.5f, 10.0f));
    CHECK_FALSE(SliderValuesMatch(nan, 1.0f));
    CHECK_FALSE(SliderValuesMatch(inf, inf));

    Option sliderOpt{ Type::kSlider, 0, "S", "{0}", 0.50001f, "", true };
    Setting sliderSet{ "P", "", "", "S", 0, Type::kSlider, 0.5f, "" };
    CHECK_FALSE(AsRemembered(sliderOpt, sliderSet, {}, 0.00001f));
}

TEST_CASE("memory: kColor masking, kKeyMap unmap, kText translation, and kInput exact match")
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(MaskColor(-1.0f) == 0xFFFFFFu);
    CHECK(MaskColor(static_cast<float>(0x7FFFFFFF)) == 0u);
    CHECK(MaskColor(nan) == 0u);
    CHECK(MaskColorInt(-1) == 0xFFFFFFu);
    CHECK(MaskColorInt(0x7FFFFFFF) == 0xFFFFFFu);

    Option colorOpt{ Type::kColor, 0, "Tint", "", static_cast<float>(0xFFFFFFu), "", true };
    Setting negColor{ "P", "", "", "Tint", 0, Type::kColor, -1.0f, "" };
    CHECK(AsRemembered(colorOpt, negColor));
    CHECK_FALSE(AsRemembered(colorOpt, Setting{ "P", "", "", "Tint", 0, Type::kColor, nan, "" }));

    Option unmappedKey{ Type::kKeyMap, 0, "Key", "", -1.0f, "", true };
    CHECK(AsRemembered(unmappedKey, Setting{ "P", "", "", "Key", 0, Type::kKeyMap, -1.0f, "" }));
    CHECK_FALSE(AsRemembered(unmappedKey, Setting{ "P", "", "", "Key", 0, Type::kKeyMap, 0.0f, "" }));

    Option inputOpt{ Type::kInput, 0, "Name", "Lydia", 0.0f, "", true };
    CHECK(AsRemembered(inputOpt, Setting{ "P", "", "", "Name", 0, Type::kInput, 0.0f, "Lydia" }));
    CHECK_FALSE(AsRemembered(inputOpt, Setting{ "P", "", "", "Name", 0, Type::kInput, 0.0f, "lydia" }));
}

TEST_CASE("memory: OutcomeKey, ClassifyFailure, and Profile pruning helpers")
{
    CHECK(OutcomeKey(Outcome::kUnknown).empty());
    CHECK(OutcomeKey(Outcome::kRestored) == "restored");
    CHECK(OutcomeKey(Outcome::kUnavailable) == "unavailable");
    CHECK(OutcomeKey(Outcome::kFailed) == "failed");

    CHECK(ClassifyFailure("the mod has no page \"Missing\" now") == Outcome::kUnavailable);
    CHECK(ClassifyFailure("the option is not on its page") == Outcome::kUnavailable);
    CHECK(ClassifyFailure("the option is disabled") == Outcome::kUnavailable);
    CHECK(ClassifyFailure("The Option Is Hidden") == Outcome::kUnavailable);
    CHECK(ClassifyFailure("the menu does not have that choice") == Outcome::kUnavailable);

    CHECK(ClassifyFailure("the mod did not take the value") == Outcome::kFailed);
    CHECK(ClassifyFailure("the mod did not answer") == Outcome::kFailed);
    CHECK(ClassifyFailure("the mod's script could not be called") == Outcome::kFailed);
    CHECK(ClassifyFailure("it has no value to put back") == Outcome::kFailed);
    CHECK(ClassifyFailure("some brand new error") == Outcome::kFailed);

    Profile profile;
    profile.Remember("A", "A.esp", Setting{ "P", "", "drop1", "D1", 0, Type::kToggle, 1.0f, "" });
    profile.Remember("A", "A.esp", Setting{ "P", "", "keep1", "K1", 0, Type::kToggle, 1.0f, "" });
    profile.Remember("B", "B.esp", Setting{ "P", "", "drop2", "D2", 0, Type::kToggle, 1.0f, "" });

    CHECK(profile.ForgetMatching("A", "A.esp", [](const Setting& s) { return s.state.starts_with("drop"); }) == 1);
    REQUIRE(profile.Of("A", "A.esp"));
    CHECK(profile.Of("A", "A.esp")->settings.size() == 1);

    CHECK(profile.ForgetAllMatching([](const ModMemory&, const Setting& s) { return s.state.starts_with("drop"); }) == 1);
    CHECK_FALSE(profile.Of("B", "B.esp"));
    CHECK(profile.Count() == 1);
}

TEST_CASE("memory: SafeRoundInt32 rejects non-finite and out-of-range floats")
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();

    CHECK(SafeRoundInt32(0.0f) == 0);
    CHECK(SafeRoundInt32(43.4f) == 43);
    CHECK(SafeRoundInt32(43.6f) == 44);
    CHECK(SafeRoundInt32(-1.0f) == -1);
    CHECK(SafeRoundInt32(-2147483648.0f) == (-2147483647 - 1));
    CHECK_FALSE(SafeRoundInt32(2147483648.0f).has_value());
    CHECK_FALSE(SafeRoundInt32(1e20f).has_value());
    CHECK_FALSE(SafeRoundInt32(-1e20f).has_value());
    CHECK_FALSE(SafeRoundInt32(nan).has_value());
    CHECK_FALSE(SafeRoundInt32(inf).has_value());
    CHECK_FALSE(SafeRoundInt32(-inf).has_value());

    CHECK(ResolveMenuIndex({ "A", "B" }, Setting{ "P", "", "", "M", 0, Type::kMenu, 1e20f, "" }) == -1);
    CHECK(ResolveMenuIndex({ "A", "B" }, Setting{ "P", "", "", "M", 0, Type::kMenu, nan, "" }) == -1);
    Option keyOpt{ Type::kKeyMap, 0, "Key", "", 1e20f, "", true };
    CHECK_FALSE(AsRemembered(keyOpt, Setting{ "P", "", "", "Key", 0, Type::kKeyMap, 1e20f, "" }));
}
