#include <catch2/catch_test_macros.hpp>

#include "surfaces/uiext/Model.h"

using namespace Lodestar::UiExt;

namespace
{
    // As the game's translator would, for the keys the tests use.
    const Translate kTranslate = [](const std::string& a_text) { return a_text == "$TNG_Small" ? std::string{ "Small" } : a_text; };

    Menu List(const std::vector<std::string>& a_lines)
    {
        Menu menu;
        menu.Reset(Kind::kList);
        menu.AddEntries(a_lines);
        return menu;
    }
}

TEST_CASE("the three movies are known by their file names, in any case and folder")
{
    CHECK(KindOfFile("Interface/listmenu.swf") == Kind::kList);
    CHECK(KindOfFile("interface\\TextEntryMenu.swf") == Kind::kText);
    CHECK(KindOfFile("wheelmenu") == Kind::kWheel);
    CHECK(KindOfFile("Interface/selectionmenu.swf") == Kind::kNone);
    CHECK(KindOfFile("Interface/mylistmenu.swf") == Kind::kNone);
    CHECK(KindOfFile("") == Kind::kNone);
}

TEST_CASE("an entry is text;;parent;;id;;callback;;hasChildren")
{
    const auto entry = ParseEntry("Rain;;-1;;3;;7;;0");
    REQUIRE(entry);
    CHECK(entry->text == "Rain");
    CHECK(entry->parent == -1);
    CHECK(entry->id == 3);
    CHECK(entry->idText == "3");
    CHECK(entry->callback == 7);
}

TEST_CASE("an entry with empty text is left out, as the movie left it out")
{
    CHECK_FALSE(ParseEntry(""));
    CHECK_FALSE(ParseEntry(";;-1;;0;;-1;;0"));
    // UIListMenu sends all 128 places of its array: the ones it did not fill are empty.
    const auto menu = List({ "A;;-1;;0;;-1;;0", "", "", "B;;-1;;1;;-1;;0" });
    REQUIRE(menu.Entries().size() == 2);
    CHECK(menu.Entries()[1].text == "B");
}

TEST_CASE("a number that cannot be read, or is missing, is 0")
{
    const auto entry = ParseEntry("Only text");
    REQUIRE(entry);
    CHECK(entry->parent == 0);
    CHECK(entry->id == 0);
    CHECK(entry->callback == 0);
    CHECK(ParseEntry("X;;abc;;1x;;;;1")->parent == 0);
}

TEST_CASE("entries keep the order they were sent in, over several calls")
{
    auto menu = List({ "C;;-1;;0;;-1;;0" });
    menu.AddEntries({ "A;;-1;;1;;-1;;0", "B;;-1;;2;;-1;;0" });
    REQUIRE(menu.Entries().size() == 3);
    CHECK(menu.Entries()[0].text == "C");
    CHECK(menu.Entries()[2].text == "B");
}

TEST_CASE("an entry has children when another entry's parent is its id, whatever its hasChildren says")
{
    const auto menu = List({ "Weather;;-1;;0;;-1;;0", "Rain;;0;;1;;5;;0", "Clear;;-1;;2;;-1;;1" });
    CHECK(menu.HasChildren(0));
    CHECK_FALSE(menu.HasChildren(1));
    CHECK_FALSE(menu.HasChildren(2));  // says it has children, and has none
    CHECK_FALSE(menu.HasChildren(9));
}

TEST_CASE("the list's state has every entry in order, $ keys translated, and the sort flag")
{
    auto menu = List({ "$TNG_Small;;-1;;4;;12;;0", "Plain $ text;;4;;5;;-1;;0" });
    menu.SetSort(true);
    const auto state = menu.State(3, kTranslate);
    CHECK(state["kind"] == "list");
    CHECK(state["serial"] == 3);
    CHECK(state["sort"] == true);
    REQUIRE(state["entries"].size() == 2);
    CHECK(state["entries"][0] == Json{ { "id", 4 }, { "parent", -1 }, { "callback", 12 }, { "text", "Small" } });
    CHECK(state["entries"][1]["text"] == "Plain $ text");
    CHECK(state["entries"][1]["parent"] == 4);
}

TEST_CASE("with no menu the state is the serial alone")
{
    Menu menu;
    CHECK(menu.State(7, kTranslate) == Json{ { "serial", 7 } });
}

TEST_CASE("the text entry's state is the text it starts with, which may be empty")
{
    Menu menu;
    menu.Reset(Kind::kText);
    CHECK(menu.State(1, kTranslate) == Json{ { "kind", "text" }, { "serial", 1 }, { "text", "" } });
    menu.SetText("My preset");
    CHECK(menu.State(2, kTranslate)["text"] == "My preset");
}

TEST_CASE("the wheel drops one trailing space from each value, as the movie did, and keeps eight places")
{
    Menu menu;
    menu.Reset(Kind::kWheel);
    menu.SetWheelStrings(Menu::Strings::kText, { "Ride ", "Lead  ", "$TNG_Small", "", "", "", "", "", "ninth" });
    menu.SetWheelStrings(Menu::Strings::kLabel, { "Ride the horse " });
    menu.SetWheelStrings(Menu::Strings::kIcon, { "horse " });
    menu.SetWheelColors(true, { 0xFF0000 });
    menu.SetWheelColors(false, { 0x00FF00, 0x0000FF });
    menu.SetWheelEnabled({ 1, 1, 0, 0, 0, 0, 0, 0 });
    menu.SetWheelSelection(1);
    const auto state = menu.State(4, kTranslate);
    CHECK(state["kind"] == "wheel");
    REQUIRE(state["options"].size() == kPlaces);
    CHECK(state["options"][0] ==
          Json{ { "text", "Ride" }, { "label", "Ride the horse" }, { "icon", "horse" }, { "iconColor", 0xFF0000 }, { "textColor", 0x00FF00 }, { "enabled", true } });
    CHECK(state["options"][1]["text"] == "Lead ");
    CHECK(state["options"][1]["textColor"] == 0x0000FF);
    CHECK(state["options"][1]["iconColor"] == 0xFFFFFF);
    CHECK(state["options"][2]["text"] == "Small");
    CHECK(state["options"][2]["enabled"] == false);
    CHECK(state["selected"] == 1);
    CHECK(state["form"].is_null());
}

TEST_CASE("a wheel with nothing said has no selection and every place enabled, as the movie had")
{
    Menu menu;
    menu.Reset(Kind::kWheel);
    const auto state = menu.State(1, kTranslate);
    CHECK(state["selected"] == -1);
    CHECK(state["options"][7]["enabled"] == true);
    CHECK(state["options"][7]["text"] == "");
}

TEST_CASE("the wheel's form is passed on as given")
{
    Menu menu;
    menu.Reset(Kind::kWheel);
    menu.SetWheelForm({ { "name", "Shadowmere" }, { "actors", Json::array() } });
    CHECK(menu.State(1, kTranslate)["form"]["name"] == "Shadowmere");
}

TEST_CASE("Reset forgets the menu before")
{
    auto menu = List({ "A;;-1;;0;;-1;;0" });
    menu.SetSort(true);
    menu.Reset(Kind::kList);
    CHECK(menu.Entries().empty());
    CHECK(menu.State(1, kTranslate)["sort"] == false);
}

TEST_CASE("the page's answers are read")
{
    auto answer = ParseAnswer("list|3|12");
    REQUIRE(answer);
    CHECK(answer->type == Answer::Type::kList);
    CHECK(answer->serial == 3);
    CHECK(answer->place == 12);
    CHECK(answer->Final());

    CHECK(ParseAnswer("list|3|-1")->place == -1);

    answer = ParseAnswer("text|2|1|a|b|");
    REQUIRE(answer);
    CHECK(answer->type == Answer::Type::kText);
    CHECK(answer->accepted);
    CHECK(answer->text == "a|b|");

    answer = ParseAnswer("text|2|0|");
    REQUIRE(answer);
    CHECK_FALSE(answer->accepted);
    CHECK(answer->text.empty());

    answer = ParseAnswer("wheelfocus|5|3");
    REQUIRE(answer);
    CHECK(answer->type == Answer::Type::kWheelFocus);
    CHECK_FALSE(answer->Final());

    answer = ParseAnswer("wheel|5|-1");
    REQUIRE(answer);
    CHECK(answer->type == Answer::Type::kWheel);
    CHECK(answer->place == -1);
}

TEST_CASE("what is not an answer is not read")
{
    CHECK_FALSE(ParseAnswer(""));
    CHECK_FALSE(ParseAnswer("painted|1"));
    CHECK_FALSE(ParseAnswer("list|"));
    CHECK_FALSE(ParseAnswer("list|3"));
    CHECK_FALSE(ParseAnswer("list|x|1"));
    CHECK_FALSE(ParseAnswer("list|-3|1"));
    CHECK_FALSE(ParseAnswer("list|3|"));
    CHECK_FALSE(ParseAnswer("list|3|1x"));
    CHECK_FALSE(ParseAnswer("text|3|2|x"));
    CHECK_FALSE(ParseAnswer("text|3|1"));
    CHECK_FALSE(ParseAnswer("wheels|3|1"));
}

TEST_CASE("choosing an entry sends its text and callback, its id as written and callback, then CloseMenu")
{
    const auto menu = List({ "Weather;;-1;;0;;-1;;0", "Rain;;0;;07;;5;;0" });
    const auto reply = ReplyTo(menu, *ParseAnswer("list|1|1"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "UIListMenu_SelectItemText", "Rain", 5.0f }, { "UIListMenu_SelectItem", "07", 5.0f },
                               { "UIListMenu_CloseMenu", "", 0.0f } });
    CHECK(reply->close);
    CHECK(std::string{ reply->sound } == "UIMenuOK");
    CHECK_FALSE(reply->textInputOff);
}

TEST_CASE("the untranslated text goes back to the mod")
{
    const auto menu = List({ "$TNG_Small;;-1;;0;;3;;0" });
    CHECK(ReplyTo(menu, *ParseAnswer("list|1|0"))->events[0].text == "$TNG_Small");
}

TEST_CASE("backing out of the list sends the empty answer")
{
    const auto menu = List({ "A;;-1;;0;;-1;;0" });
    const auto reply = ReplyTo(menu, *ParseAnswer("list|1|-1"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "UIListMenu_SelectItemText", "", -1.0f }, { "UIListMenu_SelectItem", "-1", -1.0f },
                               { "UIListMenu_CloseMenu", "", 0.0f } });
    CHECK(reply->close);
    CHECK(reply->sound == nullptr);
}

TEST_CASE("a list answer for an entry with children, or no entry, is not taken")
{
    const auto menu = List({ "Weather;;-1;;0;;-1;;0", "Rain;;0;;1;;5;;0" });
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("list|1|0")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("list|1|2")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("list|1|-2")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("wheel|1|0")));
}

TEST_CASE("the text entry answers with the text, or empty on Cancel, and turns text input off")
{
    Menu menu;
    menu.Reset(Kind::kText);
    auto reply = ReplyTo(menu, *ParseAnswer("text|1|1|Mine|yours"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "UITextEntryMenu_TextChanged", "Mine|yours", 0.0f }, { "UITextEntryMenu_CloseMenu", "", 0.0f } });
    CHECK(reply->textInputOff);
    CHECK(reply->close);

    reply = ReplyTo(menu, *ParseAnswer("text|1|0|typed"));
    REQUIRE(reply);
    CHECK(reply->events[0] == ModEvent{ "UITextEntryMenu_TextChanged", "", 0.0f });
    CHECK(reply->textInputOff);

    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("text|1|1|")));
}

TEST_CASE("the wheel sends SetOption for a move, and CloseMenu then ChooseOption for a choice")
{
    Menu menu;
    menu.Reset(Kind::kWheel);
    menu.SetWheelEnabled({ 1, 0, 1, 1, 1, 1, 1, 1 });

    auto reply = ReplyTo(menu, *ParseAnswer("wheelfocus|1|2"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "UIWheelMenu_SetOption", "", 2.0f } });
    CHECK_FALSE(reply->close);
    CHECK(std::string{ reply->sound } == "UIMenuFocus");

    reply = ReplyTo(menu, *ParseAnswer("wheel|1|2"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "UIWheelMenu_CloseMenu", "", 0.0f }, { "UIWheelMenu_ChooseOption", "", 2.0f } });
    CHECK(reply->close);

    reply = ReplyTo(menu, *ParseAnswer("wheel|1|-1"));
    REQUIRE(reply);
    CHECK(reply->events[1] == ModEvent{ "UIWheelMenu_ChooseOption", "", -1.0f });

    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("wheel|1|1")));       // cannot be chosen
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("wheelfocus|1|1")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("wheel|1|8")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("wheelfocus|1|-1")));
}

TEST_CASE("only the first final answer for the latest serial is taken")
{
    Serial serial;
    const auto first = serial.Next();
    CHECK(serial.Take(first, false));  // a move of the highlight
    CHECK(serial.Take(first, false));
    CHECK(serial.Take(first, true));
    CHECK_FALSE(serial.Take(first, true));
    CHECK_FALSE(serial.Take(first, false));

    const auto second = serial.Next();
    CHECK(second == first + 1);
    CHECK_FALSE(serial.Take(first, true));  // not the latest
    serial.Close();
    CHECK_FALSE(serial.Take(second, true));
}

// ---- The Papyrus mods' CustomMenu screens (docs/design/13-custom-menus.md) ----

namespace
{
    const Translate kHomes = [](const std::string& a_text) {
        if (a_text == "$BIGTRAIT_HOME1") return std::string{ "Breezehome" };
        if (a_text == "$BIGTRAIT_HOME1_DESC") return std::string{ "A small house in Whiterun." };
        if (a_text == "$UL_Mode") return std::string{ "Choose a mode" };
        return a_text;
    };

    Menu Squad(std::string_view a_all, std::string_view a_off = "")
    {
        Menu menu;
        menu.Reset(Kind::kSquad);
        menu.SetFollowers(a_all, a_off);
        return menu;
    }

    Menu Traits(int a_min, int a_max)
    {
        Menu menu;
        menu.Reset(Kind::kTraits);
        menu.AddTrait("Addict", "You take <b>potions</b> faster.", "TraitPics/Traits_AddictAb.dds");
        menu.AddTrait("$UL_Mode", "", "");
        menu.AddTrait("Giantkin", "Strong.", "TraitPics/Traits_GiantkinAb.dds");
        menu.SetTraitLimits(a_min, a_max, true, true);
        return menu;
    }

    Menu UiLibList()
    {
        Menu menu;
        menu.Reset(Kind::kUiLibList);
        menu.SetUiLibOptions({ "Standard", "$UL_Mode", "Gentle", "", "Never reached" });
        menu.SetUiLibParams("$UL_Mode", 1, 0);
        return menu;
    }
}

TEST_CASE("the new movies are known by their file names, in any folder")
{
    CHECK(KindOfFile("Interface/uilib/uilib_1_listmenu.swf") == Kind::kUiLibList);
    CHECK(KindOfFile("uilib\\UILIB_1_TextInputMenu") == Kind::kUiLibText);
    CHECK(KindOfFile("Interface/mfc_menu.swf") == Kind::kSquad);
    CHECK(KindOfFile("quickitemmenu.swf") == Kind::kItems);
    CHECK(KindOfFile("Interface/b612_traitsmenut.swf") == Kind::kTraits);
    CHECK(KindOfFile("Interface/homeowner.swf") == Kind::kHomeowner);
    CHECK(KindOfFile("Interface/HomeownerPapers.swf") == Kind::kMortgage);
    CHECK(KindOfFile("Interface/mfc_assets.swf") == Kind::kNone);
    CHECK(KindOfFile("Interface/b612_traitsmenut2.swf") == Kind::kNone);
    CHECK(NameOf(Kind::kUiLibList) == "list");
    CHECK(NameOf(Kind::kUiLibText) == "text");
    CHECK(NameOf(Kind::kSquad) == "squad");
}

TEST_CASE("a form id passed as a number wraps as a negative Papyrus id does")
{
    CHECK(FormIdOf(1000.0) == 1000u);
    CHECK(FormIdOf(-16771532.0) == 0xFF001634u);
    CHECK(FormIdOf(std::string_view{ "-16771532" }) == 0xFF001634u);
    CHECK(FormIdOf(std::string_view{ "x" }) == 0u);
    CHECK(FormIdOf(std::string_view{ "" }) == 0u);
}

TEST_CASE("UILib's list ends at the first empty entry and carries its title, start and default")
{
    const auto menu = UiLibList();
    const auto state = menu.State(2, kHomes);
    CHECK(state["kind"] == "list");
    REQUIRE(state["entries"].size() == 3);
    CHECK(state["entries"][1] == Json{ { "id", 1 }, { "parent", -1 }, { "callback", -1 }, { "text", "Choose a mode" } });
    CHECK(state["sort"] == false);
    CHECK(state["title"] == "Choose a mode");
    CHECK(state["start"] == 1);
    CHECK(state["default"] == 0);

    Menu none;
    none.Reset(Kind::kUiLibList);
    none.SetUiLibOptions({ "A", "None", "B" });
    CHECK(none.Entries().size() == 1);
    none.SetUiLibOptions({ "A", "nOnE" });
    CHECK(none.Entries().size() == 1);
}

TEST_CASE("UILib's list answers with one event: the entry chosen, or the one active when it opened")
{
    const auto menu = UiLibList();
    auto       reply = ReplyTo(menu, *ParseAnswer("list|2|2"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "UILIB_1_listMenuClose", "", 2.0f, 0 } });
    CHECK(reply->close);

    reply = ReplyTo(menu, *ParseAnswer("list|2|-1"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "UILIB_1_listMenuClose", "", 1.0f, 0 } });
    CHECK(reply->sound == nullptr);

    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("list|2|3")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("text|2|1|x")));

    Menu started;
    started.Reset(Kind::kUiLibList);
    started.SetUiLibOptions({ "A" });
    started.SetUiLibParams("", -1, -1);
    CHECK(ReplyTo(started, *ParseAnswer("list|1|-1"))->events[0].number == -1.0f);
}

TEST_CASE("UILib's text entry takes an empty text, and sends the text with 0 for accepted and 1 for cancelled")
{
    Menu menu;
    menu.Reset(Kind::kUiLibText);
    menu.SetUiLibText("$UL_Mode", "Old");
    const auto state = menu.State(1, kHomes);
    CHECK(state["kind"] == "text");
    CHECK(state["title"] == "Choose a mode");
    CHECK(state["text"] == "Old");
    CHECK(state["empty"] == true);

    auto reply = ReplyTo(menu, *ParseAnswer("text|1|1|"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "UILIB_1_textInputClose", "", 0.0f, 0 } });
    CHECK(reply->textInputOff);
    CHECK(reply->close);

    reply = ReplyTo(menu, *ParseAnswer("text|1|0|typed"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "UILIB_1_textInputClose", "typed", 1.0f, 0 } });
}

TEST_CASE("the squad is read as the movie split it: every comma, one trailing comma dropped, the switched off cleared")
{
    const auto menu = Squad("Lydia,100,Serana,200,Inigo,300,", "Serana,200");
    REQUIRE(menu.Followers().size() == 3);
    CHECK(menu.Followers()[0].name == "Lydia");
    CHECK(menu.Followers()[0].enabled);
    CHECK(menu.Followers()[1].id == "200");
    CHECK_FALSE(menu.Followers()[1].enabled);
    CHECK(menu.Followers()[2].enabled);

    // A name with a comma is two pieces to the movie: "Lydia" with the id " the Housecarl", and so on.
    const auto comma = Squad("Lydia, the Housecarl,100,Serana,200");
    REQUIRE(comma.Followers().size() == 2);
    CHECK(comma.Followers()[0].id == " the Housecarl");
    CHECK(comma.Followers()[1].name == "100");

    CHECK(Squad("").Followers().empty());
    CHECK(Squad("", "Serana,200").Followers().empty());
    CHECK(Squad("Lydia").Followers().empty());     // no id
    CHECK(Squad(",1").Followers().empty());        // no name
}

TEST_CASE("the squad's state has each follower's name and whether it is on")
{
    const auto menu = Squad("Lydia,100,Serana,200", "Lydia,100");
    CHECK(menu.State(4, kTranslate) == Json{ { "serial", 4 }, { "kind", "squad" },
                                           { "followers", Json::array({ Json{ { "name", "Lydia" }, { "enabled", false } },
                                                                          Json{ { "name", "Serana" }, { "enabled", true } } }) } });
}

TEST_CASE("a squad command sends the command, then CloseMenuNoChoice, and closes")
{
    const auto menu = Squad("Lydia,100");
    const auto reply = ReplyTo(menu, *ParseAnswer("squad|1|command|Teleport"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "QuickFollowerMenu", "Teleport", 0.0f, 0 }, { "QuickFollowerMenu", "CloseMenuNoChoice", 0.0f, 0 } });
    CHECK(reply->close);
    CHECK(std::string{ reply->sound } == "UISkillsFocus");
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("squad|1|command|Dance")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("squad|1|command|")));
}

TEST_CASE("a follower toggled or hidden is a mod event with the follower as sender, and the menu stays")
{
    auto menu = Squad("Lydia,100,Serana,-16771532");
    auto answer = *ParseAnswer("squad|1|toggle|1|0");
    CHECK_FALSE(answer.Final());
    auto reply = ReplyTo(menu, answer);
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "QuickFollowerMenu_Toggle", "true to false", 0.0f, 0xFF001634u } });
    CHECK_FALSE(reply->close);
    menu.Apply(answer);
    CHECK_FALSE(menu.Followers()[1].enabled);

    reply = ReplyTo(menu, *ParseAnswer("squad|1|toggle|0|1"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "QuickFollowerMenu_Toggle", "false to true", 1.0f, 100u } });

    answer = *ParseAnswer("squad|1|hide|0");
    CHECK_FALSE(answer.Final());
    reply = ReplyTo(menu, answer);
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "QuickFollowerMenu_Delete", "follower to remove", 1.0f, 100u } });
    menu.Apply(answer);
    REQUIRE(menu.Followers().size() == 1);
    CHECK(menu.Followers()[0].name == "Serana");

    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("squad|1|toggle|1|1")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("squad|1|hide|-1")));
}

TEST_CASE("backing out of the squad sends CloseMenuNoChoice alone")
{
    const auto reply = ReplyTo(Squad("Lydia,100"), *ParseAnswer("squad|1|close"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "QuickFollowerMenu", "CloseMenuNoChoice", 0.0f, 0 } });
    CHECK(reply->close);
}

TEST_CASE("the squad's answers are read, and what is not one is not")
{
    CHECK(ParseAnswer("squad|3|toggle|2|1")->accepted);
    CHECK(ParseAnswer("squad|3|toggle|2|1")->place == 2);
    CHECK(ParseAnswer("squad|3|command|StartWaiting")->text == "StartWaiting");
    CHECK(ParseAnswer("squad|3|close")->Final());
    CHECK_FALSE(ParseAnswer("squad|3"));
    CHECK_FALSE(ParseAnswer("squad|3|dance"));
    CHECK_FALSE(ParseAnswer("squad|3|toggle|2"));
    CHECK_FALSE(ParseAnswer("squad|3|toggle|2|2"));
    CHECK_FALSE(ParseAnswer("squad|3|toggle|x|1"));
    CHECK_FALSE(ParseAnswer("squad|3|close|more"));
}

TEST_CASE("the quick item list sends the mod name, the local id and the sender, then CloseMenu")
{
    Menu menu;
    menu.Reset(Kind::kItems);
    menu.AddItem("Master Rod", 2321.0, "ccBGSSSE001-Fish.esm", 0.0);
    menu.AddItem("Rod", 2320.0, "ccBGSSSE001-Fish.esm", 1.0);
    menu.SetSender(0x0B000800);
    const auto state = menu.State(1, kTranslate);
    CHECK(state == Json{ { "serial", 1 }, { "kind", "items" },
                       { "items", Json::array({ Json{ { "text", "Master Rod" }, { "equip", 0 } }, Json{ { "text", "Rod" }, { "equip", 1 } } }) } });

    auto reply = ReplyTo(menu, *ParseAnswer("items|1|1"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "QuickItemMenu_SelectItem", "ccBGSSSE001-Fish.esm", 2320.0f, 0x0B000800u }, { "QuickItemMenu_CloseMenu", "", 0.0f, 0 } });
    CHECK(reply->close);
    CHECK(std::string{ reply->sound } == "UIMenuOK");

    reply = ReplyTo(menu, *ParseAnswer("items|1|-1"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "QuickItemMenu_CloseMenu", "", 0.0f, 0 } });
    CHECK(reply->sound == nullptr);

    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("items|1|2")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("items|1|-2")));
}

TEST_CASE("an equip state out of range is held to the movie's five, and a missing sender is none")
{
    Menu menu;
    menu.Reset(Kind::kItems);
    menu.AddItem("Odd", 1.0, "A.esp", 9.0);
    CHECK(menu.Items()[0].equip == 4);
    CHECK(ReplyTo(menu, *ParseAnswer("items|1|0"))->events[0].form == 0u);
}

TEST_CASE("the trait pick has the movie's limits until the mod says, and its traits as sent")
{
    Menu menu;
    menu.Reset(Kind::kTraits);
    menu.AddTrait("Addict", "Text", "TraitPics/A.dds");
    const auto state = menu.State(1, kHomes);
    CHECK(state["min"] == 0);
    CHECK(state["max"] == 1);
    CHECK(state["traits"][0] == Json{ { "title", "Addict" }, { "description", "Text" }, { "image", "TraitPics/A.dds" } });

    const auto set = Traits(1, 2).State(1, kHomes);
    CHECK(set["min"] == 1);
    CHECK(set["max"] == 2);
    CHECK(set["traits"][1]["title"] == "Choose a mode");
}

TEST_CASE("the trait pick answers with the indexes in the order chosen, within the limits")
{
    const auto menu = Traits(1, 2);
    auto       reply = ReplyTo(menu, *ParseAnswer("traits|1|2,0"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "b612_TraitsMenu_Close", "2,0", 0.0f, 0 } });
    CHECK(reply->close);

    CHECK(ReplyTo(menu, *ParseAnswer("traits|1|1")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("traits|1|")));         // below the minimum
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("traits|1|0,1,2")));    // above the maximum
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("traits|1|0,0")));      // twice
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("traits|1|3")));        // not there
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("traits|1|-1")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("traits|1|0,,1")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("traits|1|a")));

    reply = ReplyTo(Traits(0, 3), *ParseAnswer("traits|1|"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "b612_TraitsMenu_Close", "", 0.0f, 0 } });
}

TEST_CASE("only an image a trait has can be asked for")
{
    const auto menu = Traits(0, 1);
    CHECK(menu.HasImage("TraitPics/Traits_AddictAb.dds"));
    CHECK_FALSE(menu.HasImage("TraitPics/Other.dds"));
    CHECK_FALSE(menu.HasImage(""));
    CHECK_FALSE(menu.HasImage("..\\..\\Skyrim.esm"));
    CHECK(ParsePicture("picture|TraitPics/Traits_AddictAb.dds") == std::string{ "TraitPics/Traits_AddictAb.dds" });
    CHECK_FALSE(ParsePicture("picture|"));
    CHECK_FALSE(ParsePicture("list|1|2"));
}

TEST_CASE("the homeowner houses are the pieces after the first bar, named by keys the movie made")
{
    Menu menu;
    menu.Reset(Kind::kHomeowner);
    menu.SetHouses("|5000,250|x,abc|12000");
    REQUIRE(menu.Houses().size() == 3);
    CHECK(menu.Houses()[0].price == 5000);
    CHECK(menu.Houses()[0].weekly == 250);
    CHECK(menu.Houses()[1].price == 0);
    CHECK(menu.Houses()[2].price == 12000);
    CHECK(menu.Houses()[2].weekly == 0);

    const auto state = menu.State(1, kHomes);
    CHECK(state["kind"] == "homeowner");
    CHECK(state["houses"][0] == Json{ { "title", "Breezehome" }, { "text", "A small house in Whiterun." }, { "price", 5000 }, { "weekly", 250 } });
    CHECK(state["houses"][1]["title"] == "$BIGTRAIT_HOME2");

    menu.SetHouses("");
    CHECK(menu.Houses().empty());
}

TEST_CASE("visiting or buying a house sends the house number and closes; a house that is not there is not taken")
{
    Menu menu;
    menu.Reset(Kind::kHomeowner);
    menu.SetHouses("|1,1|2,2|3,3|4,4");
    auto reply = ReplyTo(menu, *ParseAnswer("homeowner|1|visit|3"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "Traits_VisitHouse", "3", 0.0f, 0 } });
    CHECK(reply->close);
    reply = ReplyTo(menu, *ParseAnswer("homeowner|1|purchase|4"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "Traits_PurchaseHouse", "4", 0.0f, 0 } });
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("homeowner|1|purchase|0")));
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("homeowner|1|purchase|5")));
    CHECK_FALSE(ParseAnswer("homeowner|1|rent|1"));
    CHECK_FALSE(ParseAnswer("homeowner|1|visit"));
}

TEST_CASE("the mortgage papers show seven numbers, and Pay is only for a mod that gave a pay key")
{
    Menu menu;
    menu.Reset(Kind::kMortgage);
    menu.SetPapers({ 10, 500, 5000, 1500, 3500, 0x24, 0x01 });
    const auto state = menu.State(1, kTranslate);
    CHECK(state["kind"] == "mortgage");
    CHECK(state["installments"] == 10);
    CHECK(state["installmentAmount"] == 500);
    CHECK(state["totalDebt"] == 5000);
    CHECK(state["amountPaid"] == 1500);
    CHECK(state["remaining"] == 3500);
    CHECK(state["canPay"] == true);

    auto pay = *ParseAnswer("mortgage|1|pay");
    CHECK_FALSE(pay.Final());
    auto reply = ReplyTo(menu, pay);
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "Traits_MortgagePapersPay", "", 0.0f, 0 } });
    CHECK_FALSE(reply->close);

    reply = ReplyTo(menu, *ParseAnswer("mortgage|1|close"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{ { "Traits_MortgagePapersClose", "", 0.0f, 0 } });
    CHECK(reply->close);

    menu.SetPapers({ 10, 500, 5000, 5000, 0, 0, 0x01 });
    CHECK(menu.State(2, kTranslate)["canPay"] == false);
    CHECK_FALSE(ReplyTo(menu, pay));
    CHECK_FALSE(ParseAnswer("mortgage|1|rent"));
}

TEST_CASE("a mortgage with fewer than seven numbers has zeros for the rest")
{
    Menu menu;
    menu.Reset(Kind::kMortgage);
    menu.SetPapers({ 3 });
    CHECK(menu.State(1, kTranslate)["installments"] == 3);
    CHECK(menu.State(1, kTranslate)["remaining"] == 0);
    CHECK_FALSE(menu.CanPay());
}

TEST_CASE("the trait pick and the quick list are not whole until the mod says so; the others are as the mod sends them")
{
    auto traits = Traits(0, 1);
    CHECK_FALSE(traits.Complete());
    traits.Finish();
    CHECK(traits.Complete());

    Menu items;
    items.Reset(Kind::kItems);
    CHECK_FALSE(items.Complete());
    items.Finish();
    CHECK(items.Complete());
    items.Reset(Kind::kItems);  // a new menu is not whole
    CHECK_FALSE(items.Complete());

    CHECK(Squad("Lydia,1").Complete());
    CHECK(UiLibList().Complete());
}

TEST_CASE("an answer for another kind of menu is not taken")
{
    CHECK_FALSE(ReplyTo(Squad("Lydia,1"), *ParseAnswer("items|1|0")));
    CHECK_FALSE(ReplyTo(Traits(0, 1), *ParseAnswer("squad|1|close")));
    CHECK_FALSE(ReplyTo(Traits(0, 1), *ParseAnswer("mortgage|1|close")));
    CHECK_FALSE(ReplyTo(Traits(0, 1), *ParseAnswer("homeowner|1|visit|1")));
    CHECK_FALSE(ReplyTo(Traits(0, 1), *ParseAnswer("altstart|1|0")));
}

TEST_CASE("Alternate Perspective menu parses JSON origins, filters unloaded mods, and answers with AP_MessengerMenuSelect")
{
    CHECK(KindOfFile("Interface/AlternatePerspectiveMenu.swf") == Kind::kAltStart);
    CHECK(KindOfFile("alternateperspectivemenu") == Kind::kAltStart);
    CHECK(NameOf(Kind::kAltStart) == "altstart");

    Menu menu;
    menu.Reset(Kind::kAltStart);
    REQUIRE(menu.StartCategories().size() == 2);  // built-in None and Random

    constexpr std::string_view kSample = R"json([
        {
            "mod": "AlternatePerspective.esp",
            "text": "$AltPersp_Regular",
            "description": "$AltPersp_RegularDescr",
            "suboptions": [
                { "text": "$AltPersp_Random", "id": "0" },
                { "text": "$AltPersp_TheBanneredMare", "id": "0x3271C8" },
                { "text": "$AltPersp_TheBeeandBarb", "id": "0x3457D0" }
            ]
        },
        {
            "mod": "AlternatePerspective.esp",
            "text": "$AltPersp_Shipwrecked",
            "description": "$AltPersp_ShipwreckedDescr",
            "id": "0x3877AC"
        },
        {
            "mod": "UnloadedAddon.esp",
            "text": "Missing Addon Start",
            "description": "Should be filtered out",
            "id": "0x000800"
        }
    ])json";

    menu.AddAltStartJson(kSample, [](std::string_view a_mod) { return a_mod == "AlternatePerspective.esp"; });
    menu.AddAltStartJson("{not valid json", {});
    REQUIRE(menu.StartCategories().size() == 4);  // None, Random, Regular, Shipwrecked

    const auto state = menu.State(5, kTranslate);
    CHECK(state["kind"] == "altstart");
    CHECK(state["serial"] == 5);
    CHECK(state["title"] == "Choose your fate");
    REQUIRE(state["categories"].size() == 4);
    CHECK(state["categories"][0]["text"] == "None");
    CHECK(state["categories"][0]["isNone"] == true);
    CHECK(state["categories"][1]["text"] == "Random");
    CHECK(state["categories"][1]["isRandom"] == true);
    CHECK(state["categories"][2]["suboptions"].size() == 3);
    CHECK(state["categories"][2]["suboptions"][0]["isRandom"] == true);
    CHECK_FALSE(state["categories"][3].contains("mod"));
    CHECK_FALSE(state["categories"][3].contains("id"));

    // Cancel closes without sending AP_MessengerMenuSelect.
    auto cancel = ReplyTo(menu, *ParseAnswer("altstart|5|-1"));
    REQUIRE(cancel);
    CHECK(cancel->events.empty());
    CHECK(cancel->close);

    // Built-in None sends empty mod and -1.
    auto none = ReplyTo(menu, *ParseAnswer("altstart|5|0"));
    REQUIRE(none);
    CHECK(none->events == std::vector<ModEvent>{ { "AP_MessengerMenuSelect", "", -1.0f, 0 } });
    CHECK(none->close);

    // Leaf origin sends its mod and FormID.
    auto leaf = ReplyTo(menu, *ParseAnswer("altstart|5|3"));
    REQUIRE(leaf);
    CHECK(leaf->events == std::vector<ModEvent>{ { "AP_MessengerMenuSelect", "AlternatePerspective.esp", static_cast<float>(0x3877AC), 0 } });
    CHECK(leaf->close);
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("altstart|5|3|0")));  // leaf has no suboptions

    // Sub-option sends its mod and FormID; missing sub-index rejected.
    CHECK_FALSE(ReplyTo(menu, *ParseAnswer("altstart|5|2")));
    auto sub = ReplyTo(menu, *ParseAnswer("altstart|5|2|1"));
    REQUIRE(sub);
    CHECK(sub->events == std::vector<ModEvent>{ { "AP_MessengerMenuSelect", "AlternatePerspective.esp", static_cast<float>(0x3271C8), 0 } });
    CHECK(sub->close);

    // Category Random picks one of the concrete siblings (never id 0).
    auto catRand = ReplyTo(menu, *ParseAnswer("altstart|5|2|0"));
    REQUIRE(catRand);
    REQUIRE(catRand->events.size() == 1);
    CHECK(catRand->events[0].name == "AP_MessengerMenuSelect");
    CHECK(catRand->events[0].text == "AlternatePerspective.esp");
    const auto pickedCatId = static_cast<std::uint32_t>(catRand->events[0].number);
    CHECK((pickedCatId == 0x3271C8u || pickedCatId == 0x3457D0u));

    // Global Random picks one of the three loaded concrete quests.
    auto allRand = ReplyTo(menu, *ParseAnswer("altstart|5|1"));
    REQUIRE(allRand);
    REQUIRE(allRand->events.size() == 1);
    CHECK(allRand->events[0].name == "AP_MessengerMenuSelect");
    const auto pickedAnyId = static_cast<std::uint32_t>(allRand->events[0].number);
    CHECK((pickedAnyId == 0x3271C8u || pickedAnyId == 0x3457D0u || pickedAnyId == 0x3877ACu));
}

TEST_CASE("harvested list entries via AddParsedEntry match LM_AddTreeEntries state and reply")
{
    Menu menu;
    menu.Reset(Kind::kList);
    menu.AddParsedEntry({ .text = "Merchant", .parent = -1, .id = 10, .idText = "10", .callback = 1 });
    menu.AddParsedEntry({ .text = "", .parent = -1, .id = 11, .idText = "11", .callback = 2 });  // ignored
    menu.AddParsedEntry({ .text = "Blacksmith", .parent = 10, .id = 12, .idText = "12", .callback = 3 });
    menu.SetSort(true);

    REQUIRE(menu.Entries().size() == 2);
    CHECK(menu.HasChildren(0));
    CHECK_FALSE(menu.HasChildren(1));

    const auto state = menu.State(7, kTranslate);
    CHECK(state["kind"] == "list");
    CHECK(state["sort"] == true);
    REQUIRE(state["entries"].size() == 2);
    CHECK(state["entries"][1]["text"] == "Blacksmith");

    const auto reply = ReplyTo(menu, *ParseAnswer("list|7|1"));
    REQUIRE(reply);
    CHECK(reply->events == std::vector<ModEvent>{
                             { "UIListMenu_SelectItemText", "Blacksmith", 3.0f, 0 },
                             { "UIListMenu_SelectItem", "12", 3.0f, 0 },
                             { "UIListMenu_CloseMenu", "", 0.0f, 0 },
                         });
    CHECK(reply->close);
}
