#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <sstream>

#include "core/Surfaces.h"
#include "core/Theme.h"
#include "surfaces/notifications/NotificationSettings.h"

using Lodestar::Core::Json;

TEST_CASE("the page is sent the defaults unchanged")
{
    CHECK(Lodestar::Notifications::PageSettings(Lodestar::Notifications::Defaults()) == Lodestar::Notifications::Defaults());
}

TEST_CASE("the page is never sent a value it cannot draw")
{
    Json settings = Lodestar::Notifications::Defaults();
    settings["holdMs"] = 1;
    settings["openMs"] = -50;
    settings["closeMs"] = 999999;
    settings["maxRows"] = 0;
    settings["moveMs"] = 120.6;

    const Json page = Lodestar::Notifications::PageSettings(settings);
    CHECK(page["holdMs"] == 500);
    CHECK(page["openMs"] == 0);
    CHECK(page["closeMs"] == 3000);
    CHECK(page["maxRows"] == 1);
    CHECK(page["moveMs"] == 121);
    CHECK(page["moveMs"].is_number_integer());
}

TEST_CASE("maxRows: default 3, held to 1..3")
{
    CHECK(Lodestar::Notifications::Defaults()["maxRows"] == 3);

    Json settings = Lodestar::Notifications::Defaults();
    settings["maxRows"] = 6;
    CHECK(Lodestar::Notifications::PageSettings(settings)["maxRows"] == 3);
    settings["maxRows"] = 0;
    CHECK(Lodestar::Notifications::PageSettings(settings)["maxRows"] == 1);
}

TEST_CASE("every setting is offered in the panel, inside the range the page can draw")
{
    const Json defaults = Lodestar::Notifications::Defaults();
    const Json fields = Lodestar::Notifications::Panel()["fields"];
    REQUIRE(fields.size() == defaults.size());

    for (const Json& field : fields) {
        const std::string key = field["key"];
        INFO(key);
        REQUIRE(defaults.contains(key));
        CHECK(field["min"] <= defaults[key]);
        CHECK(defaults[key] <= field["max"]);
        CHECK(field["step"] > 0);
        CHECK_FALSE(field["label"].get<std::string>().empty());

        // The page never needs the value pulled back in: the ends of the range go through unchanged.
        Json settings = defaults;
        settings[key] = field["min"];
        CHECK(Lodestar::Notifications::PageSettings(settings)[key] == field["min"]);
        settings[key] = field["max"];
        CHECK(Lodestar::Notifications::PageSettings(settings)[key] == field["max"]);
    }
}

namespace
{
    class NotificationsStub : public Lodestar::Core::Surface
    {
    public:
        std::string_view Id() const override { return "notifications"; }
        Json             Defaults() const override { return Lodestar::Notifications::Defaults(); }
        bool             Enable(const Json&) override { return true; }
        void             Disable() override {}
        void             Configure(const Json&) override {}
    };
}

// The starter file in data/ spells out every default, so it must be read without a complaint and change nothing.
TEST_CASE("the shipped settings file matches the defaults")
{
    std::ifstream file(LODESTAR_SOURCE_DIR "/data/SKSE/Plugins/Lodestar.json");
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();

    Lodestar::Core::SettingsStore store;
    Lodestar::Core::Registry      registry{ store, [](std::string_view) {} };
    store.Declare("core", Lodestar::Core::CoreDefaults());
    registry.Add(std::make_unique<NotificationsStub>());
    const Json core = store.Get("core");
    const Json notifications = store.Get("notifications");

    const auto problems = store.Load(text.str());
    INFO((problems.empty() ? std::string{} : problems.front()));
    CHECK(problems.empty());
    CHECK(store.Get("core") == core);
    CHECK(store.Get("notifications") == notifications);

    // And it leaves no setting out.
    const Json written = Json::parse(text.str(), nullptr, true, true);
    CHECK(written["core"].size() == core.size());
    CHECK(written["notifications"].size() == notifications.size());
}
