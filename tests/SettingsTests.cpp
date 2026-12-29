#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <vector>

#include "core/Settings.h"
#include "core/Theme.h"

using Lodestar::Core::Json;
using Lodestar::Core::SettingsStore;

namespace
{
    SettingsStore MakeStore()
    {
        SettingsStore store;
        store.Declare("window", { { "holdMs", 5000 }, { "scale", 1.5 }, { "enabled", true }, { "title", "Messages" } });
        store.Declare("other", { { "rows", 6 } });
        return store;
    }
}

TEST_CASE("a section gives its defaults until a file says otherwise")
{
    SettingsStore store = MakeStore();
    CHECK(store.Get("window") == Json{ { "holdMs", 5000 }, { "scale", 1.5 }, { "enabled", true }, { "title", "Messages" } });
    CHECK(store.Get("nothing").is_null());
}

TEST_CASE("values from the file replace defaults and the rest stay")
{
    SettingsStore store = MakeStore();
    const auto    problems = store.Load(R"({ "window": { "holdMs": 8000, "enabled": false } })");

    CHECK(problems.empty());
    const Json window = store.Get("window");
    CHECK(window["holdMs"] == 8000);
    CHECK(window["enabled"] == false);
    CHECK(window["scale"] == 1.5);
    CHECK(window["title"] == "Messages");
    CHECK(store.Get("other")["rows"] == 6);
}

TEST_CASE("a value of the wrong kind is reported and its default kept")
{
    SettingsStore store = MakeStore();
    const auto    problems = store.Load(R"({ "window": { "holdMs": "long", "enabled": 1, "title": null, "scale": 2 } })");

    CHECK(problems.size() == 3);
    const Json window = store.Get("window");
    CHECK(window["holdMs"] == 5000);
    CHECK(window["enabled"] == true);
    CHECK(window["title"] == "Messages");
    // A whole number is a fine value for a setting whose default has a fraction, and the other way round.
    CHECK(window["scale"] == 2);
}

TEST_CASE("unknown sections and settings are reported and ignored")
{
    SettingsStore store = MakeStore();
    const auto    problems = store.Load(R"({ "window": { "holdMS": 1 }, "wndow": {}, "other": 5 })");

    CHECK(problems.size() == 3);
    CHECK(store.Get("window") == MakeStore().Get("window"));
    CHECK(store.Get("other")["rows"] == 6);
    CHECK(store.Get("wndow").is_null());
}

TEST_CASE("text that is not a JSON object changes nothing and marks the file invalid until fixed")
{
    SettingsStore store = MakeStore();
    CHECK(store.FileValid());
    store.Load(R"({ "window": { "holdMs": 8000 } })");
    CHECK(store.FileValid());

    for (const char* text : { "", "{ \"window\": { \"holdMs\": ", "[1, 2]", "7" }) {
        const auto problems = store.Load(text);
        CHECK(problems.size() == 1);
        CHECK_FALSE(store.FileValid());
        CHECK(store.Get("window")["holdMs"] == 8000);
    }

    CHECK(store.Load(R"({ "window": { "holdMs": 9000 } })").empty());
    CHECK(store.FileValid());
    CHECK(store.Get("window")["holdMs"] == 9000);
}

TEST_CASE("comments are allowed in the file")
{
    SettingsStore store = MakeStore();
    const auto    problems = store.Load("// top\n{ \"window\": { \"holdMs\": 7000 /* longer */ } }");

    CHECK(problems.empty());
    CHECK(store.Get("window")["holdMs"] == 7000);
}

TEST_CASE("a setting taken out of the file goes back to its default")
{
    SettingsStore store = MakeStore();
    store.Load(R"({ "window": { "holdMs": 8000 } })");
    store.Load("{}");

    CHECK(store.Get("window")["holdMs"] == 5000);
}

TEST_CASE("listeners hear only about their own section, and only when it changed")
{
    SettingsStore store = MakeStore();
    int           windowCalls = 0;
    int           otherCalls = 0;
    Json          heard;
    store.Subscribe("window", [&](const Json& a_settings) {
        ++windowCalls;
        heard = a_settings;
    });
    store.Subscribe("other", [&](const Json&) { ++otherCalls; });

    store.Load(R"({ "window": { "holdMs": 8000 } })");
    CHECK(windowCalls == 1);
    CHECK(otherCalls == 0);
    CHECK(heard["holdMs"] == 8000);

    // The same file again, and a file that only spells a default out, change nothing.
    store.Load(R"({ "window": { "holdMs": 8000 } })");
    store.Load(R"({ "window": { "holdMs": 8000 }, "other": { "rows": 6 } })");
    CHECK(windowCalls == 1);
    CHECK(otherCalls == 0);
}

TEST_CASE("a listener sees every section already updated")
{
    SettingsStore store = MakeStore();
    Json          holdSeen;
    Json          rowsSeen;
    store.Subscribe("other", [&](const Json&) { holdSeen = store.Get("window")["holdMs"]; });
    store.Subscribe("window", [&](const Json&) { rowsSeen = store.Get("other")["rows"]; });

    // Whichever listener runs first, the other section is already the new one.
    store.Load(R"({ "window": { "holdMs": 8000 }, "other": { "rows": 3 } })");
    CHECK(holdSeen == 8000);
    CHECK(rowsSeen == 3);
}

TEST_CASE("a section declared after the file was read still gets the file's values")
{
    SettingsStore store;
    const auto    problems = store.Load(R"({ "late": { "rows": 9 } })");
    CHECK(problems.size() == 1);  // unknown at the time

    store.Declare("late", { { "rows", 6 } });
    CHECK(store.Get("late")["rows"] == 9);
}

TEST_CASE("a setting can be changed, and its listeners hear of it")
{
    SettingsStore store = MakeStore();
    int           calls = 0;
    store.Subscribe("window", [&](const Json&) { ++calls; });

    CHECK(store.Set("window", "holdMs", 8000));
    CHECK(store.Get("window")["holdMs"] == 8000);
    CHECK(calls == 1);

    // Nothing changes for the value it already has, a value of the wrong kind, or a setting that is not there.
    CHECK_FALSE(store.Set("window", "holdMs", 8000));
    CHECK_FALSE(store.Set("window", "holdMs", "long"));
    CHECK_FALSE(store.Set("window", "holdMS", 1));
    CHECK_FALSE(store.Set("wndow", "holdMs", 1));
    CHECK(store.Get("window")["holdMs"] == 8000);
    CHECK(calls == 1);
}

TEST_CASE("the text to write holds the file's values with the changes over them")
{
    SettingsStore store = MakeStore();
    // A section the file has but this build does not know is written back as it was.
    store.Load(R"({ "window": { "holdMs": 8000, "scale": 2 }, "later": { "rows": 3 } })");
    store.Set("window", "scale", 2.5);
    store.Set("other", "rows", 9);

    const Json written = Json::parse(store.Text());
    CHECK(written == Json::parse(R"({ "window": { "holdMs": 8000, "scale": 2.5 }, "other": { "rows": 9 }, "later": { "rows": 3 } })"));

    // Read back by a fresh store, it gives the same settings.
    SettingsStore fresh = MakeStore();
    fresh.Load(store.Text());
    CHECK(fresh.Get("window") == store.Get("window"));
    CHECK(fresh.Get("other") == store.Get("other"));
}

TEST_CASE("the panel lists the described sections in order, each field with its value")
{
    SettingsStore store = MakeStore();
    store.Describe("window", { { "title", "Window" }, { "fields", Json::array({ Json{ { "key", "holdMs" }, { "label", "Hold" } } }) } });
    store.Describe("other", { { "title", "Other" }, { "fields", Json::array({ Json{ { "key", "rows" }, { "label", "Rows" } } }) } });
    store.Describe("nothing", { { "title", "Nothing" } });
    store.Set("other", "rows", 9);

    const Json panel = store.Panel();
    REQUIRE(panel.size() == 2);
    CHECK(panel[0]["section"] == "window");
    CHECK(panel[0]["title"] == "Window");
    CHECK(panel[0]["fields"][0] == Json{ { "key", "holdMs" }, { "label", "Hold" }, { "value", 5000 } });
    CHECK(panel[1]["section"] == "other");
    CHECK(panel[1]["fields"][0]["value"] == 9);
}

TEST_CASE("a described field's own members, such as kind, come through Panel()", "[settings]")
{
    SettingsStore store;
    store.Declare("keys", { { "k", "KeyR" } });
    store.Describe("keys", { { "title", "Keys" }, { "fields", Json::array({ Json{ { "key", "k" }, { "label", "K" }, { "kind", "key" } } }) } });
    const Json panel = store.Panel();
    CHECK(panel[0]["fields"][0]["kind"] == "key");
    CHECK(panel[0]["fields"][0]["value"] == "KeyR");
}

TEST_CASE("a number held outside its field's range shows at the range's end in the panel", "[settings]")
{
    SettingsStore store;
    store.Declare("notifications", { { "maxRows", 3 }, { "holdMs", 5000 } });
    store.Describe("notifications",
        { { "title", "Notifications" },
            { "fields", Json::array({ Json{ { "key", "maxRows" }, { "label", "Rows" }, { "min", 1 }, { "max", 3 } },
                           Json{ { "key", "holdMs" }, { "label", "Hold" } } }) } });
    store.Load(R"({ "notifications": { "maxRows": 6, "holdMs": 9000 } })");
    CHECK(store.Panel()[0]["fields"][0]["value"] == 3);
    CHECK(store.Panel()[0]["fields"][1]["value"] == 9000);
    store.Load(R"({ "notifications": { "maxRows": -2 } })");
    CHECK(store.Panel()[0]["fields"][0]["value"] == 1);
}

TEST_CASE("an action field comes through Panel() with its act and no value", "[settings]")
{
    SettingsStore store;
    store.Declare("followers", { { "enabled", true } });
    store.Describe("followers", { { "title", "Followers" }, { "fields", Json::array({ Json{ { "key", "retake" }, { "label", "Retake portraits" }, { "kind", "action" }, { "act", "Retake" } } }) } });
    const Json field = store.Panel()[0]["fields"][0];
    CHECK(field["kind"] == "action");
    CHECK(field["act"] == "Retake");
    CHECK_FALSE(field.contains("value"));
}

TEST_CASE("a theme Lodestar does not ship gives the default theme")
{
    bool known = false;
    CHECK(Lodestar::Core::ThemeOf(Lodestar::Core::CoreDefaults(), known) == "skyrim");
    CHECK(known);
    CHECK(Lodestar::Core::ThemeOf({ { "theme", "dwemer" } }, known) == "skyrim");
    CHECK_FALSE(known);
}

TEST_CASE("the theme setting offers Lodestar's four themes, the default first, and each is one Lodestar ships")
{
    const Json   panel = Lodestar::Core::CorePanel();
    const Json&  field = panel["fields"][0];
    REQUIRE(field["key"] == "theme");
    std::vector<std::pair<std::string, std::string>> offered;
    for (const Json& choice : field["choices"]) {
        offered.emplace_back(choice["value"].get<std::string>(), choice["label"].get<std::string>());
    }
    const std::vector<std::pair<std::string, std::string>> shipped{ { "skyrim", "Lodestar" }, { "regal", "Regal" }, { "obsidian", "Obsidian" }, { "frost", "Frost" }, { "ostim", "OStim" } };
    CHECK(offered == shipped);
    for (const auto& [id, label] : offered) {
        bool known = false;
        CHECK(Lodestar::Core::ThemeOf({ { "theme", id } }, known) == id);
        CHECK(known);
    }
    // The candidate's old id is not one: a settings file that still names it gets the default.
    bool known = true;
    CHECK(Lodestar::Core::ThemeOf({ { "theme", "minimal" } }, known) == "skyrim");
    CHECK_FALSE(known);
}

TEST_CASE("the UI scale stays inside its bounds, on its step")
{
    using Lodestar::Core::ScaleOf;
    CHECK(ScaleOf(Lodestar::Core::CoreDefaults()["scale"]) == 0.8);
    CHECK(ScaleOf(0.85) == 0.85);
    CHECK(ScaleOf(0.8 + 0.05) == 0.85);
    CHECK(ScaleOf(0.87) == 0.85);
    CHECK(ScaleOf(1) == 1.0);
    CHECK(ScaleOf(0.2) == 0.5);
    CHECK(ScaleOf(1.15) == 1.1);
    CHECK(ScaleOf(2.5) == 1.1);
    CHECK(ScaleOf("big") == 0.8);
    CHECK(ScaleOf(Json{}) == 0.8);
}

TEST_CASE("Core's defaults switch cheats on", "[settings]")
{
    CHECK(Lodestar::Core::CoreDefaults()["cheats"] == true);
    CHECK(Lodestar::Core::CorePanel()["fields"][1]["key"] == "cheats");
}

TEST_CASE("Panel normalizes an unknown choice value back to its default", "[settings]")
{
    SettingsStore store;
    store.Declare("core", Lodestar::Core::CoreDefaults());
    store.Describe("core", Lodestar::Core::CorePanel());
    store.Load(R"({ "core": { "theme": "retired_theme" } })");
    const Json panel = store.Panel();
    REQUIRE(panel.size() == 1);
    const Json& field = panel[0]["fields"][0];
    REQUIRE(field["key"] == "theme");
    CHECK(field["value"] == "skyrim");
}

TEST_CASE("base and user files layer cleanly: user overrides win and Set writes only the user layer", "[settings]")
{
    SettingsStore store = MakeStore();
    CHECK(store.LoadBase(R"({ "window": { "holdMs": 7000, "scale": 1.2 }, "other": { "rows": 4 } })").empty());
    CHECK(store.Get("window")["holdMs"] == 7000);
    CHECK(store.Get("window")["scale"] == 1.2);
    CHECK(store.Get("other")["rows"] == 4);
    CHECK_FALSE(store.HasUserOverrides());

    // User file overrides only holdMs; scale and other.rows still come from base.
    CHECK(store.Load(R"({ "window": { "holdMs": 9000 } })").empty());
    CHECK(store.HasUserOverrides());
    CHECK(store.Get("window")["holdMs"] == 9000);
    CHECK(store.Get("window")["scale"] == 1.2);
    CHECK(store.Get("other")["rows"] == 4);

    // Changing a setting writes to the user layer without copying untouched base keys.
    CHECK(store.Set("other", "rows", 8));
    const Json written = Json::parse(store.Text());
    CHECK(written == Json::parse(R"({ "window": { "holdMs": 9000 }, "other": { "rows": 8 } })"));

    // Invalid base text does not mark the user file invalid.
    CHECK(store.LoadBase("{ broken").size() == 1);
    CHECK(store.FileValid());
    CHECK(store.Get("window")["scale"] == 1.2);
}

TEST_CASE("RepairUser prunes unknown sections/settings, drops retired choices, and clamps out-of-range numbers", "[settings]")
{
    SettingsStore store;
    store.Declare("core", Lodestar::Core::CoreDefaults());
    store.Describe("core", Lodestar::Core::CorePanel());
    store.Declare("notifications", { { "maxRows", 3 }, { "holdMs", 5000 } });
    store.Describe("notifications",
        { { "title", "Notifications" },
            { "fields", Json::array({ Json{ { "key", "maxRows" }, { "label", "Rows" }, { "min", 1 }, { "max", 3 } },
                           Json{ { "key", "holdMs" }, { "label", "Hold" } } }) } });

    store.Load(R"({
        "removed_section": { "a": 1 },
        "core": { "theme": "retired_theme", "cheats": false, "obsoleteKey": 123, "scale": "wrong" },
        "notifications": { "maxRows": 9, "holdMs": 6000 },
        "empty_after_prune": { "bad": true }
    })");

    int notificationsHeard = 0;
    store.Subscribe("notifications", [&](const Json&) { ++notificationsHeard; });

    const auto result = store.RepairUser();
    CHECK(result.Changed());
    CHECK(result.removedSections == 2);  // removed_section + empty_after_prune
    CHECK(result.removedKeys == 2);      // obsoleteKey + wrong-type scale
    CHECK(result.repairedValues == 2);   // retired_theme dropped + maxRows clamped to 3
    CHECK(notificationsHeard == 1);

    const Json repaired = Json::parse(store.Text());
    CHECK(repaired == Json::parse(R"({
        "core": { "cheats": false },
        "notifications": { "maxRows": 3, "holdMs": 6000 }
    })"));

    // Running RepairUser again on already-clean user settings is a no-op.
    CHECK_FALSE(store.RepairUser().Changed());
}
