#include <catch2/catch_test_macros.hpp>

#include "surfaces/charactersheet/Model.h"

using namespace Lodestar::CharacterSheet;

namespace
{
    Reading StatsReading()
    {
        Reading reading;
        reading.screen = Screen::kStats;
        reading.columns = {
            { "player", "Player", { { "Speed", "100", "av_speedmult" } } },
            { "defence", "Defence", { { "Health", "380 (300)", "av_health" }, { "", "", "av_armor" }, { "Armor", "", "av_armor" } } },
            { "attack", "", {} },
            { "magic", "Magic", {} },
        };
        reading.facts = { { "name", "Name", "Dovahkiin" }, { "beast", "", "" }, { "xp", "XP", "" } };
        return reading;
    }
}

TEST_CASE("the screens' columns are the movie's, in its order, each with its heading field and its list")
{
    const auto stats = Columns(Screen::kStats);
    REQUIRE(stats.size() == 6);
    CHECK(stats[0].id == "player");
    CHECK(stats[0].header == "playerValuesHeader");
    CHECK(stats[0].list == "playerItemList");
    CHECK(stats[3].list == "perksMagicItemList");
    CHECK(stats[5].id == "thief");

    const auto factions = Columns(Screen::kFactions);
    REQUIRE(factions.size() == 3);
    CHECK(factions[1].list == "thaneItemList");
    CHECK(factions[2].header == "factionChampionHeader");

    const auto panel = PanelColumns();
    REQUIRE(panel.size() == 4);
    CHECK(panel[0].id == "equip");
    CHECK(panel[3].list == "effectItemList");

    const auto facts = Facts();
    REQUIRE(facts.size() == 6);
    CHECK(facts[3].id == "perks");
    CHECK(facts[3].label == "perks");
    CHECK(facts[3].value == "perksValue");
}

TEST_CASE("the page's state leaves out empty rows, empty facts and empty columns, and keeps the mod's text as it is")
{
    const auto state = SheetState(StatsReading(), 7, { { "KeyU" } });
    CHECK(state["serial"] == 7);
    CHECK(state["screen"] == "stats");
    CHECK(state["closeKeys"] == Json::parse(R"([["KeyU"]])"));

    // The beast field the mod wrote nothing in, and the XP with a label only: the label stays, the nothing goes.
    REQUIRE(state["facts"].size() == 2);
    CHECK(state["facts"][0] == Json::parse(R"({"id":"name","name":"Name","value":"Dovahkiin"})"));
    CHECK(state["facts"][1]["id"] == "xp");

    // attack has no heading and no rows: left out. magic has a heading only: kept.
    REQUIRE(state["columns"].size() == 3);
    CHECK(state["columns"][0]["id"] == "player");
    CHECK(state["columns"][2]["id"] == "magic");
    CHECK(state["columns"][2]["rows"].empty());

    // A row with no name and no value is left out; one with only a name stays. Values are text, not numbers.
    const auto& rows = state["columns"][1]["rows"];
    REQUIRE(rows.size() == 2);
    CHECK(rows[0] == Json::parse(R"j({"name":"Health","value":"380 (300)","icon":"av_health"})j"));
    CHECK(rows[1]["value"] == "");
}

TEST_CASE("the factions screen has no facts, whatever was read")
{
    Reading reading = StatsReading();
    reading.screen = Screen::kFactions;
    const auto state = SheetState(reading, 1, {});
    CHECK(state["screen"] == "factions");
    CHECK(state["facts"].empty());
    CHECK(state["closeKeys"].is_array());
}

TEST_CASE("the panel message is the four columns, and nothing at all when the movie had nothing")
{
    CHECK(PanelMessage({}).is_null());
    CHECK(PanelMessage({ { "equip", "", {} } }).is_null());

    const auto message = PanelMessage({ { "equip", "Equipment", { { "Head", "Steel Helmet", "" } } }, { "armor", "", {} } });
    REQUIRE(message["columns"].size() == 1);
    CHECK(message["columns"][0]["title"] == "Equipment");
    CHECK(message["columns"][0]["rows"][0]["value"] == "Steel Helmet");
}

TEST_CASE("the mod's open and close keys become key names, each combination once")
{
    const char* file = R"({"debug":false,"open_key_combination":[22],"close_key_combination":[22],"page_next_keys":[32]})";
    const auto  keys = CloseKeys(file);
    REQUIRE(keys.size() == 1);
    CHECK(keys[0] == std::vector<std::string>{ "KeyU" });

    const char* chord = R"({"open_key_combination":[29,22],"close_key_combination":[22]})";
    const auto  both = CloseKeys(chord);
    REQUIRE(both.size() == 2);
    CHECK(both[0] == std::vector<std::string>{ "ControlLeft", "KeyU" });
    CHECK(both[1] == std::vector<std::string>{ "KeyU" });
}

TEST_CASE("a combination with a mouse or pad button, or no keys, is left out; a byte order mark and a broken file are survived")
{
    // The mod numbers the mouse from 256 and the pad from 266.
    CHECK(CloseKeys(R"({"open_key_combination":[22,274],"close_key_combination":[266]})").empty());
    CHECK(CloseKeys(R"({"open_key_combination":[],"close_key_combination":[22]})").size() == 1);
    CHECK(CloseKeys("\xEF\xBB\xBF{\"open_key_combination\":[22]}").size() == 1);
    CHECK(CloseKeys("").empty());
    CHECK(CloseKeys("not json").empty());
    CHECK(CloseKeys(R"({"open_key_combination":"U"})").empty());
}

TEST_CASE("the page asks for a screen as screen|serial|target")
{
    const auto next = ParseRequest("screen|12|factions");
    REQUIRE(next);
    CHECK(next->serial == 12);
    CHECK(next->target == Screen::kFactions);

    const auto back = ParseRequest("screen|3|stats");
    REQUIRE(back);
    CHECK(back->target == Screen::kStats);

    CHECK_FALSE(ParseRequest("screen|x|stats"));
    CHECK_FALSE(ParseRequest("screen||stats"));
    CHECK_FALSE(ParseRequest("screen|3|journal"));
    CHECK_FALSE(ParseRequest("screen|3"));
    CHECK_FALSE(ParseRequest("close"));
    CHECK_FALSE(ParseRequest("screen|-1|stats"));
}

TEST_CASE("the other screen is reached through the open movie's own button")
{
    CHECK(CallbackToOther(Screen::kStats) == "NextMenu");
    CHECK(CallbackToOther(Screen::kFactions) == "PrevMenu");
    CHECK(NameOf(Screen::kStats) == "stats");
    CHECK(NameOf(Screen::kFactions) == "factions");
}
