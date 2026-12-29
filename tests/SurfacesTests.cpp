#include <catch2/catch_test_macros.hpp>

#include "core/Surfaces.h"

using Lodestar::Core::Json;
using Lodestar::Core::Registry;
using Lodestar::Core::SettingsStore;
using Lodestar::Core::Surface;

namespace
{
    // What happened to the surface, in order: "enable", "disable", "configure".
    struct Record
    {
        std::vector<std::string> calls;
        Json                     settings;
        bool                     canStart = true;
        bool                     switchable = true;
    };

    class FakeSurface : public Surface
    {
    public:
        explicit FakeSurface(Record& a_record) :
            _record(a_record)
        {}

        std::string_view Id() const override { return "fake"; }
        Json             Defaults() const override { return { { "holdMs", 5000 } }; }
        bool             Switchable() const override { return _record.switchable; }

        bool Enable(const Json& a_settings) override
        {
            _record.calls.emplace_back("enable");
            _record.settings = a_settings;
            return _record.canStart;
        }

        void Disable() override { _record.calls.emplace_back("disable"); }

        void Configure(const Json& a_settings) override
        {
            _record.calls.emplace_back("configure");
            _record.settings = a_settings;
        }

    private:
        Record& _record;
    };

    struct Fixture
    {
        SettingsStore store;
        Record        record;
        Registry      registry{ store, [](std::string_view) {} };

        Fixture() { registry.Add(std::make_unique<FakeSurface>(record)); }

        using Calls = std::vector<std::string>;
    };
}

TEST_CASE_METHOD(Fixture, "a surface gets an on/off switch that defaults to on")
{
    CHECK(store.Get("fake") == Json{ { "holdMs", 5000 }, { "enabled", true } });
}

TEST_CASE_METHOD(Fixture, "nothing is turned on before the registry is started")
{
    store.Load(R"({ "fake": { "holdMs": 100 } })");
    CHECK(record.calls.empty());
    CHECK_FALSE(registry.IsOn("fake"));

    registry.Start();
    CHECK(record.calls == Calls{ "enable" });
    CHECK(record.settings["holdMs"] == 100);
    CHECK(registry.IsOn("fake"));
}

TEST_CASE_METHOD(Fixture, "a surface switched off in the file is never enabled")
{
    store.Load(R"({ "fake": { "enabled": false } })");
    registry.Start();
    CHECK(record.calls.empty());
    CHECK_FALSE(registry.IsOn("fake"));
}

TEST_CASE_METHOD(Fixture, "the switch turns a running surface off and on again")
{
    registry.Start();
    store.Load(R"({ "fake": { "enabled": false } })");
    CHECK(record.calls == Calls{ "enable", "disable" });
    CHECK_FALSE(registry.IsOn("fake"));

    store.Load(R"({ "fake": { "enabled": true, "holdMs": 200 } })");
    CHECK(record.calls == Calls{ "enable", "disable", "enable" });
    CHECK(record.settings["holdMs"] == 200);
    CHECK(registry.IsOn("fake"));
}

TEST_CASE_METHOD(Fixture, "a running surface is told when its settings change")
{
    registry.Start();
    store.Load(R"({ "fake": { "holdMs": 300 } })");
    CHECK(record.calls == Calls{ "enable", "configure" });
    CHECK(record.settings["holdMs"] == 300);
}

TEST_CASE_METHOD(Fixture, "a surface that could not start stays off until it is switched off and on")
{
    record.canStart = false;
    registry.Start();
    CHECK(record.calls == Calls{ "enable" });
    CHECK_FALSE(registry.IsOn("fake"));

    // A settings change alone does not try again.
    store.Load(R"({ "fake": { "holdMs": 300 } })");
    CHECK(record.calls == Calls{ "enable" });

    record.canStart = true;
    store.Load(R"({ "fake": { "enabled": false } })");
    CHECK(record.calls == Calls{ "enable" });  // it was never on, so there is nothing to disable
    store.Load("{}");
    CHECK(record.calls == Calls{ "enable", "enable" });
    CHECK(registry.IsOn("fake"));
}

namespace
{
    class DescribedSurface : public FakeSurface
    {
    public:
        using FakeSurface::FakeSurface;

        std::string_view Id() const override { return "described"; }
        Json Panel() const override { return { { "title", "Described" }, { "fields", Json::array({ Json{ { "key", "holdMs" } } }) } }; }
    };
}

TEST_CASE_METHOD(Fixture, "a surface with a panel is offered there with its switch first, and one without stays out")
{
    Record other;
    registry.Add(std::make_unique<DescribedSurface>(other));

    const Json panel = store.Panel();
    REQUIRE(panel.size() == 1);
    CHECK(panel[0]["section"] == "described");
    REQUIRE(panel[0]["fields"].size() == 2);
    CHECK(panel[0]["fields"][0]["key"] == "enabled");
    CHECK(panel[0]["fields"][0]["value"] == true);
    CHECK(panel[0]["fields"][1]["key"] == "holdMs");
}

TEST_CASE_METHOD(Fixture, "a setting changed in the panel reaches the surface like one changed in the file")
{
    registry.Start();
    CHECK(store.Set("fake", "holdMs", 300));
    CHECK(record.calls == Calls{ "enable", "configure" });
    CHECK(record.settings["holdMs"] == 300);

    CHECK(store.Set("fake", "enabled", false));
    CHECK(record.calls == Calls{ "enable", "configure", "disable" });
}

TEST_CASE("a surface that cannot be switched off has no switch, in the file or the panel, and always starts")
{
    SettingsStore store;
    Record        record;
    record.switchable = false;
    Registry registry{ store, [](std::string_view) {} };
    registry.Add(std::make_unique<FakeSurface>(record));

    CHECK(store.Get("fake") == Json{ { "holdMs", 5000 } });
    // A switch someone wrote into the file is not one of its settings: reported, and the surface starts anyway.
    const auto problems = store.Load(R"({ "fake": { "enabled": false } })");
    CHECK(problems.size() == 1);
    registry.Start();
    CHECK(record.calls == std::vector<std::string>{ "enable" });
    CHECK(registry.IsOn("fake"));
    CHECK_FALSE(store.Set("fake", "enabled", false));
}
