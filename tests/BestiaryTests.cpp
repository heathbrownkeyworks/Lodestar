#include <catch2/catch_test_macros.hpp>

#include <map>

#include "surfaces/bestiary/Model.h"

using namespace Lodestar::Bestiary;

namespace
{
    // Files as the Bestiary and its add-ons write them, by their path under Interface\creatures.
    const std::map<std::string, std::string> kFiles{
        { "categories.json", R"({ "categories": { "animals": "animals", "beasts": "beasts", "draconids": "dragons", "undead": "undead", } })" },
        { "beasts/bear/bear.json", R"({ "id": "bear", "name": "BEAR", "description": "Bears are imposing predators.\n\nThey roam." })" },
        { "beasts/bear/cave bear.json", R"({ "id": "cave bear", "name": "CAVE BEAR", "description": "Darker." })" },
        { "beasts/bear/snow bear.json", R"({ "name": "SNOW BEAR" })" },
        { "beasts/bear/bear_loot.json", R"({ "loot": [ ["bear pelt","hide"],["bear claws","skull"], ["no icon"], [] ] })" },
        { "beasts/bear/bear_resist.json",
            R"({ "resistance": {"r&w":["bludgeon"],"kye2":[],"vanilla":[]}, "weakness": {"r&w":["pierce","immune_poison",""],"vanilla":[]}, })" },
        { "undead/draugr/holgeir_resist.json", R"({ "resistance": {"vanilla" ["frost"]} })" },
        { "undead/draugr/holgeir.json", "\xEF\xBB\xBF{ \"name\": \"HOLGEIR\" }" },
    };

    const ReadFile kRead = [](const std::string& a_path) -> std::optional<std::string> {
        const auto found = kFiles.find(a_path);
        return found != kFiles.end() ? std::optional<std::string>{ found->second } : std::nullopt;
    };
}

TEST_CASE("files read as Flash reads them: a comma before a closing bracket, and a byte order mark, pass")
{
    // Not written in the checks themselves: Catch2 writes each check out as text, which MSVC gets wrong for these.
    const std::string trailing = R"({ "a": [1, 2, ], })";
    const std::string plain = R"({ "a": [1, 2] })";
    const std::string marked = "\xEF\xBB\xBF{ \"a\": 1 }";
    const std::string bracketInString = R"({ "a": "x, ]", })";
    const std::string quoteInString = "{ \"a\": \"say \\\", }\" }";
    const std::string broken = R"({ "resistance": {"vanilla" ["frost"]} })";

    CHECK(ParseLoose(trailing) == OrderedJson::parse(plain));
    CHECK(ParseLoose(marked));
    // Commas inside strings are words, not commas.
    const auto bracket = ParseLoose(bracketInString);
    REQUIRE(bracket);
    CHECK((*bracket)["a"] == "x, ]");
    const auto quote = ParseLoose(quoteInString);
    REQUIRE(quote);
    CHECK((*quote)["a"] == std::string{ "say \", }" });
    CHECK_FALSE(ParseLoose(broken));
    CHECK_FALSE(ParseLoose(""));
}

TEST_CASE("version 1.5's list: categories, creatures, variants and their counters")
{
    const auto list = ParseList("beasts:bear_BEAR#4#0#0@CAVE BEAR#2#0#0,sabre cat_SABRE CAT#5#0#0&undead:zombie_ZOMBIE#0#7#0");
    CHECK_FALSE(list.marks);
    REQUIRE(list.creatures.size() == 3);
    CHECK(list.creatures[0].category == "beasts");
    CHECK(list.creatures[0].creature == "bear");
    REQUIRE(list.creatures[0].variants.size() == 2);
    CHECK(list.creatures[0].variants[1].id == "CAVE BEAR");
    CHECK(list.creatures[0].variants[1].kills == 2);
    CHECK(list.creatures[1].creature == "sabre cat");
    CHECK(list.creatures[2].variants[0].summons == 7);
    CHECK_FALSE(list.creatures[2].variants[0].unread);
}

TEST_CASE("version 1.6's list carries unread; an empty list is nothing unlocked")
{
    const auto list = ParseList("Undead:Dragon Priest_AHZIDAL#18#0#0#1@DRAGON PRIEST#3#0#0#0");
    CHECK(list.marks);
    REQUIRE(list.creatures.size() == 1);
    CHECK(list.creatures[0].category == "undead");
    CHECK(list.creatures[0].creature == "dragon priest");
    CHECK(list.creatures[0].variants[0].unread);
    CHECK_FALSE(list.creatures[0].variants[1].unread);
    CHECK(ParseList("").creatures.empty());
    CHECK(ParseList("nonsense").creatures.empty());
}

TEST_CASE("the last entry is the Bestiary's own form, CATEGORY,CREATURE NAME,CREATURE ID,variant")
{
    CHECK(LastOf("BEASTS,BEAR,BEAR,1") == Json{ { "category", "beasts" }, { "creature", "bear" }, { "variant", 1 } });
    CHECK(LastOf("UNDEAD,DRAGON PRIEST,DRAGON PRIEST") == Json{ { "category", "undead" }, { "creature", "dragon priest" }, { "variant", 0 } });
    CHECK(LastOf("").is_null());
    CHECK(LastOf(",,,").is_null());
}

TEST_CASE("the book: categories in their file's order, a creature's own variant first, its files read")
{
    const auto book = Book(ParseList("beasts:bear_SNOW BEAR#1#0#0@CAVE BEAR#2#0#0@BEAR#4#0#0&undead:draugr_HOLGEIR#1#0#0&mods:thing_THING#0#0#0"),
        "r&w", "BEASTS,BEAR,BEAR,1", "KeyK", kRead);
    CHECK(book["marks"] == false);
    CHECK(book["hotkey"] == "KeyK");
    CHECK(book["last"]["creature"] == "bear");

    // Not sorted: as categories.json has them, then any the list names that it does not.
    const auto& categories = book["categories"];
    REQUIRE(categories.size() == 5);
    CHECK(categories[0]["id"] == "animals");
    CHECK(categories[2] == Json{ { "id", "draconids" }, { "name", "dragons" } });
    CHECK(categories[4] == Json{ { "id", "mods" }, { "name", "mods" } });

    const auto& bear = book["creatures"][0];
    CHECK(bear["name"] == "BEAR");
    const auto& variants = bear["variants"];
    REQUIRE(variants.size() == 3);
    CHECK(variants[0]["id"] == "BEAR");
    CHECK(variants[1]["id"] == "CAVE BEAR");
    CHECK(variants[2]["id"] == "SNOW BEAR");
    CHECK(variants[0]["description"] == "Bears are imposing predators.\n\nThey roam.");
    CHECK(variants[0]["kills"] == 4);
    CHECK(variants[0]["picture"] == "beasts/bear/bear");
    // The resistance mod's lists, immunity apart, empty names left out.
    CHECK(variants[0]["resist"] == Json::array({ { { "type", "bludgeon" }, { "immune", false } } }));
    CHECK(variants[0]["weak"] == Json::array({ { { "type", "pierce" }, { "immune", false } }, { { "type", "poison" }, { "immune", true } } }));
    CHECK(variants[0]["loot"] == Json::array({ { { "name", "bear pelt" }, { "icon", "hide" } }, { { "name", "bear claws" }, { "icon", "skull" } },
                                     { { "name", "no icon" }, { "icon", "" } } }));
    // A variant with no loot or resistance file has neither.
    CHECK(variants[1]["loot"].is_null());
    CHECK(variants[1]["resist"].is_null());

    // A file broken past what Flash lets pass counts as missing; a byte order mark does not stop the name.
    const auto& holgeir = book["creatures"][1]["variants"][0];
    CHECK(holgeir["name"] == "HOLGEIR");
    CHECK(holgeir["resist"].is_null());
    // A creature with no file of its own has no name: the page names it by its variant.
    CHECK(book["creatures"][1]["name"] == "");
}

TEST_CASE("a resistance mod the file has no list for has none to show")
{
    const auto book = Book(ParseList("beasts:bear_BEAR#4#0#0"), "req", "", "", kRead);
    CHECK(book["creatures"][0]["variants"][0]["resist"].is_null());
    CHECK(book["last"].is_null());
    const auto vanilla = Book(ParseList("beasts:bear_BEAR#4#0#0"), "", "", "", kRead);
    CHECK(vanilla["creatures"][0]["variants"][0]["resist"] == Json::array());
}

TEST_CASE("the page's answers, and no picture path that climbs out of the creatures' folder")
{
    REQUIRE(ParseAnswer("picture|beasts/bear/cave bear"));
    CHECK(ParseAnswer("picture|beasts/bear/cave bear")->kind == Answer::Kind::kPicture);
    CHECK_FALSE(ParseAnswer("picture|../../skse/plugins/x"));
    CHECK_FALSE(ParseAnswer("picture|C:/x"));
    CHECK_FALSE(ParseAnswer("picture|/x"));
    CHECK_FALSE(ParseAnswer("picture|"));
    CHECK(ParseAnswer("read|CAVE BEAR")->value == "CAVE BEAR");
    CHECK_FALSE(ParseAnswer("read|"));
    CHECK(ParseAnswer("close|BEASTS,BEAR,BEAR,1")->value == "BEASTS,BEAR,BEAR,1");
    CHECK(ParseAnswer("close|")->value.empty());
    CHECK_FALSE(ParseAnswer("close"));
    CHECK_FALSE(ParseAnswer("open|x"));
}

TEST_CASE("the Bestiary's key from its INI, K when it does not say")
{
    CHECK(HotkeyOf("[General]\r\n;DXScanCodes\r\niKeycode=48\r\n") == 48u);
    CHECK(HotkeyOf("[General]\niKeycode = 25 ; P\n") == 25u);
    CHECK(HotkeyOf("[Other]\niKeycode=48\n") == 37u);
    CHECK(HotkeyOf("") == 37u);
    CHECK(HotkeyOf("[General]\niKeycode=0\n") == 37u);
}

TEST_CASE("Bestiary host decision: synthetic carrier when SkyUI import fails, guard-and-close when surface is off")
{
    // Flash movie loaded normally (SkyUI or Untarnished UI present).
    CHECK(DecideHost(/*hasMovie*/ true, /*surfaceEnabled*/ true, /*shellReady*/ true) == HostAction::kShadowMovie);
    CHECK(DecideHost(/*hasMovie*/ true, /*surfaceEnabled*/ true, /*shellReady*/ false) == HostAction::kPassThrough);
    CHECK(DecideHost(/*hasMovie*/ true, /*surfaceEnabled*/ false, /*shellReady*/ true) == HostAction::kPassThrough);
    CHECK(DecideHost(/*hasMovie*/ true, /*surfaceEnabled*/ false, /*shellReady*/ false) == HostAction::kPassThrough);

    // Flash movie failed to load (missing skyui/buttonart.swf): never return a null uiMovie to DragonbornsBestiary.dll.
    CHECK(DecideHost(/*hasMovie*/ false, /*surfaceEnabled*/ true, /*shellReady*/ true) == HostAction::kMountSynthetic);
    CHECK(DecideHost(/*hasMovie*/ false, /*surfaceEnabled*/ true, /*shellReady*/ false) == HostAction::kGuardAndClose);
    CHECK(DecideHost(/*hasMovie*/ false, /*surfaceEnabled*/ false, /*shellReady*/ true) == HostAction::kGuardAndClose);
    CHECK(DecideHost(/*hasMovie*/ false, /*surfaceEnabled*/ false, /*shellReady*/ false) == HostAction::kGuardAndClose);

    // GiveBack closes the menu when only a synthetic carrier sits underneath, and reveals the movie otherwise.
    CHECK(DecideGiveBack(/*synthetic*/ false) == GiveBackAction::kRevealMovie);
    CHECK(DecideGiveBack(/*synthetic*/ true) == GiveBackAction::kCloseMenu);
}

TEST_CASE("BestiaryWidget entry notice formats localized header and creature name")
{
    CHECK(FormatEntryNotice("Bestiary Entry Added", "HAGRAVEN") == "Bestiary Entry Added: Hagraven");
    CHECK(FormatEntryNotice("Bestiary Entry Added", "BEAR OF THE NORTH") == "Bestiary Entry Added: Bear of the North");
    CHECK(FormatEntryNotice("Bestiary Entry Added", "SABRE-TOOTH CAT") == "Bestiary Entry Added: Sabre-Tooth Cat");
    CHECK(FormatEntryNotice("Bestiary Entry Added", "DacOda") == "Bestiary Entry Added: DacOda");
    CHECK(FormatEntryNotice("Ajout\xC3\xA9 au Bestiaire", "DRAUGR") == "Ajout\xC3\xA9 au Bestiaire: Draugr");
    CHECK(FormatEntryNotice("", "  ice wolf  ") == "Bestiary Entry Added: Ice Wolf");
    CHECK(FormatEntryNotice("Bestiary Entry Added", "   ") == "Bestiary Entry Added");
}
