#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "surfaces/widgets/Places.h"
#include "surfaces/widgets/Skins.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace Lodestar::Widgets;
using Catch::Approx;

namespace
{
    std::string ShippedSkin(const char* a_name)
    {
        const auto    path = std::filesystem::path(LODESTAR_SOURCE_DIR) / "data" / "SKSE" / "Plugins" / "Lodestar" / "Widgets" / a_name;
        std::ifstream file(path, std::ios::binary);
        return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
    }

    Skin Fertility()
    {
        std::string problem;
        auto        skin = ParseSkin(ShippedSkin("FertilityMode.json"), problem);
        REQUIRE(skin);
        return *skin;
    }

    Value Number(double a_number)
    {
        return { true, a_number, std::to_string(a_number) };
    }

    Value Text(std::string a_text)
    {
        return { false, std::atof(a_text.c_str()), a_text };
    }
}

TEST_CASE("Fertility Mode's skin, as shipped, names its movie, its calls and its icons")
{
    const Skin skin = Fertility();
    CHECK(skin.movie == "Fertility Mode/BeeingFemaleWid1.swf");
    CHECK(skin.name == "Fertility");
    CHECK(skin.kind == "meter");
    CHECK(skin.calls.size() == 7);
    CHECK(skin.percentScale == 1.0);
    const auto part = [&](const std::string& a_function) {
        for (const auto& [function, named] : skin.calls) {
            if (function == a_function) {
                return std::optional{ named };
            }
        }
        return std::optional<Part>{};
    };
    CHECK(part("setPercent") == Part::kFill);
    CHECK(part("setColor") == Part::kColor);
    CHECK(part("setDarkColor") == Part::kColor2);
    CHECK(part("setFillDirection") == Part::kDirection);
    CHECK(part("startFlash") == Part::kFlash);
    CHECK(part("setPhase") == Part::kText);
    CHECK(part("setIcon") == Part::kIcon);
    CHECK_FALSE(part("setFlashColor"));  // passed to the movie only
}

TEST_CASE("Fertility Mode's icon numbers are its states (GetActorStateID)")
{
    const Skin skin = Fertility();
    CHECK(skin.IconFor(0) == "cycle");     // pre-fertile
    CHECK(skin.IconFor(3) == "cycle");     // not fertile
    CHECK(skin.IconFor(4) == "pregnant");  // first trimester
    CHECK(skin.IconFor(6) == "pregnant");
    CHECK(skin.IconFor(7) == "cycle");     // ovulation blocked
    CHECK(skin.IconFor(8) == "other");     // recovering from a birth
    CHECK(skin.IconFor(20) == "pregnant");
    CHECK(skin.IconFor(19).empty());
    CHECK(skin.IconFor(-1).empty());
}

TEST_CASE("a skin's movie is matched without regard to case or slash direction")
{
    CHECK(MovieKey("Fertility Mode/BeeingFemaleWid1.swf") == MovieKey("fertility mode\\beeingfemalewid1.SWF"));
    CHECK(MovieKey("A/b.swf") != MovieKey("A/c.swf"));
}

TEST_CASE("a skin that cannot be used says why")
{
    std::string problem;
    CHECK_FALSE(ParseSkin("not json", problem));
    CHECK_FALSE(ParseSkin(R"({"kind":"meter","calls":{"setPercent":"fill"}})", problem));
    CHECK(problem == "it names no movie");
    CHECK_FALSE(ParseSkin(R"({"movie":"a.swf","kind":"dial","calls":{"setPercent":"fill"}})", problem));
    CHECK_FALSE(ParseSkin(R"({"movie":"a.swf","calls":{"setPercent":"wobble"}})", problem));
    CHECK(problem == "it names no function of the movie's as a part of the meter");
}

TEST_CASE("a skin's unknown parts and bad icon keys are left out, and noted")
{
    std::string              problem;
    std::vector<std::string> notes;
    const auto               skin = ParseSkin(R"({"movie":"a.swf","percentScale":100,"calls":{"setPercent":"fill","setGlow":"glow"},
        "icons":{"2":"one","5-3":"backwards","x":"nothing","6-8":"some"}})",
                      problem, &notes);
    REQUIRE(skin);
    CHECK(skin->kind == "meter");  // the default
    CHECK(skin->percentScale == 100.0);
    CHECK(skin->calls.size() == 1);
    CHECK(skin->IconFor(2) == "one");
    CHECK(skin->IconFor(4).empty());
    CHECK(skin->IconFor(7) == "some");
    CHECK(notes.size() == 3);
}

TEST_CASE("the mod's calls set the meter's parts")
{
    const Skin skin = Fertility();
    Meter      meter;
    CHECK(meter.color == -1);
    CHECK(meter.direction == "right");

    CHECK(Apply(skin, meter, Part::kFill, { Number(0.42) }));
    CHECK(meter.fill == Approx(0.42));
    CHECK_FALSE(Apply(skin, meter, Part::kFill, { Number(0.42) }));  // no change
    Apply(skin, meter, Part::kFill, { Number(1.5) });
    CHECK(meter.fill == 1.0);
    Apply(skin, meter, Part::kFill, { Number(-2.0) });
    CHECK(meter.fill == 0.0);

    Apply(skin, meter, Part::kColor, { Number(8912964) });
    CHECK(meter.color == 8912964);
    Apply(skin, meter, Part::kColor2, { Number(0x1FF0000) });
    CHECK(meter.color2 == 0xFF0000);
    Apply(skin, meter, Part::kColor, { Number(-1) });
    CHECK(meter.color == -1);

    CHECK_FALSE(Apply(skin, meter, Part::kDirection, { Text("up") }));
    Apply(skin, meter, Part::kDirection, { Text("BOTH") });
    CHECK(meter.direction == "both");

    Apply(skin, meter, Part::kFlash, {});
    Apply(skin, meter, Part::kFlash, {});
    CHECK(meter.flash == 2);

    Apply(skin, meter, Part::kText, { Text("Ovulation") });
    CHECK(meter.text == "Ovulation");

    Apply(skin, meter, Part::kIcon, { Number(5) });
    CHECK(meter.icon == "pregnant");
    Apply(skin, meter, Part::kIcon, { Number(60) });
    CHECK(meter.icon.empty());
}

TEST_CASE("a fill of 0 to 100 is read on a skin with percentScale 100")
{
    std::string problem;
    const auto  skin = ParseSkin(R"({"movie":"a.swf","percentScale":100,"calls":{"setPercent":"fill"}})", problem);
    REQUIRE(skin);
    Meter meter;
    Apply(*skin, meter, Part::kFill, { Number(25) });
    CHECK(meter.fill == Approx(0.25));
}

TEST_CASE("setColors sets both colours, the second the first's when it is missing or below 0")
{
    const Skin skin = Fertility();
    Meter      meter;
    Apply(skin, meter, Part::kColors, { Number(0x112233), Number(0x445566), Number(0xFFFFFF) });
    CHECK(meter.color == 0x112233);
    CHECK(meter.color2 == 0x445566);
    Apply(skin, meter, Part::kColors, { Number(0x778899), Number(-1) });
    CHECK(meter.color2 == 0x778899);
    Apply(skin, meter, Part::kColors, { Number(0xABCDEF) });
    CHECK(meter.color2 == 0xABCDEF);
}

TEST_CASE("the base script's setter names come back in the movie's casing, whatever casing Papyrus gave them")
{
    CHECK(SetterName("SetAlpha") == "setAlpha");
    CHECK(SetterName("setalpha") == "setAlpha");
    CHECK(SetterName("setAlpha") == "setAlpha");
    CHECK(SetterName("SETPOSITIONX") == "setPositionX");
    CHECK(SetterName("FadeTo") == "fadeTo");
    CHECK(SetterName("SetModes") == "setModes");
    CHECK(SetterName("SomethingElse") == "SomethingElse");
}

TEST_CASE("a widget shows in the HUD modes it names, without regard to case")
{
    const std::vector<std::string> modes{ "All", "StealthMode", "horsemode" };
    CHECK(ShowsIn(modes, "All"));
    CHECK(ShowsIn(modes, "HorseMode"));
    CHECK(ShowsIn(modes, ""));  // not known yet: taken for All
    CHECK_FALSE(ShowsIn(modes, "DialogueMode"));
    CHECK_FALSE(ShowsIn({}, "All"));
}

TEST_CASE("a fade runs straight from one alpha to the other over its time")
{
    const Fade fade{ 1.0, 0.0, 10.0, 2.0 };
    CHECK(fade.At(9.0) == 1.0);
    CHECK(fade.At(11.0) == Approx(0.5));
    CHECK(fade.At(12.0) == 0.0);
    CHECK(fade.Done(12.0));
    CHECK_FALSE(fade.Done(11.5));
    CHECK(Fade{ 0.2, 0.8, 5.0, 0.0 }.At(5.0) == 0.8);
}

TEST_CASE("a place is kept by the nearest corner and comes back on another screen")
{
    // 1920 x 1080: 1920 units wide.
    const Box topRight{ 1560, 420, 320, 64 };
    const auto place = PlaceOf(topRight, 1920);
    CHECK(place.corner == "tr");
    CHECK(place.dx == 40);
    CHECK(place.dy == 420);
    CHECK(BoxAt(place, 320, 64, 1920) == topRight);

    // An ultrawide screen: the same distance from the right edge.
    const Box wide = BoxAt(place, 320, 64, 2520);
    CHECK(wide.x == 2160);
    CHECK(wide.y == 420);

    const auto bottomLeft = PlaceOf({ 30, 900, 200, 100 }, 1920);
    CHECK(bottomLeft.corner == "bl");
    CHECK(bottomLeft.dx == 30);
    CHECK(bottomLeft.dy == 80);
    CHECK(PlaceOf({ 1700, 1000, 100, 50 }, 1920).corner == "br");
    CHECK(PlaceOf({ 10, 10, 100, 50 }, 1920).corner == "tl");
}

TEST_CASE("a place is kept on the screen")
{
    // Kept on a 2520-wide screen far from its left, then shown on a 1440-wide one.
    const Box box = BoxAt({ "tl", 2300, 1050, }, 320, 64, 1440);
    CHECK(box.x == 1120);
    CHECK(box.y == 1016);
    CHECK(OnScreen({ -20, -5, 100, 100 }, 1920) == Box{ 0, 0, 100, 100 });
}

TEST_CASE("the places in Lodestar.json are read and written back")
{
    const auto json = nlohmann::json::parse(R"({
        "_JSW_SUB_WidgetCycle|Fertility Mode/BeeingFemaleWid1.swf": {"corner":"tr","dx":40,"dy":520},
        "B612_Announcement|B612_Announcement.swf": {"corner":"bl","dx":12.5,"dy":80},
        "bad corner": {"corner":"middle","dx":1,"dy":1},
        "no numbers": {"corner":"tl","dx":"1","dy":1},
        "not an object": 3
    })");
    const auto places = PlacesOf(json);
    REQUIRE(places.size() == 2);
    CHECK(places.at("B612_Announcement|B612_Announcement.swf") == Place{ "bl", 12.5, 80 });
    CHECK(PlacesOf(ToJson(places)) == places);
    CHECK(PlacesOf(nlohmann::json::array()).empty());
}

TEST_CASE("the pages' layout messages are read into zones")
{
    const std::map<std::string, std::string, std::less<>> layouts{
        { "effects", R"([{"name":"Active effects","x":1500,"y":40,"w":380,"h":460}])" },
        { "tracker", R"([{"name":"Quests","x":1500,"y":540,"w":380,"h":200},{"name":"empty","x":0,"y":0,"w":0,"h":10},{"x":"a"}])" },
        { "hud", "[]" },
        { "compass", "not json" },
    };
    const auto zones = ZonesOf(layouts);
    REQUIRE(zones.size() == 2);
    CHECK(zones[0].name == "Active effects");
    CHECK(zones[0].view == "effects");
    CHECK(zones[1].box == Box{ 1500, 540, 380, 200 });
}

TEST_CASE("the widget column stands above the vitals, left-aligned, stacked upward 8 apart")
{
    const Box  vitals{ 56, 953, 465, 71 };
    const auto column = Column(vitals, std::nullopt, { { 320, 64 }, { 320, 64 } }, { vitals }, 1920);
    REQUIRE(column.size() == 2);
    CHECK(column[0] == Box{ 56, 881, 320, 64 });
    CHECK(column[1] == Box{ 56, 809, 320, 64 });
}

TEST_CASE("the widget column stands beside the follower frame, its left edge where it is given and still above the vitals")
{
    const Box  vitals{ 56, 954, 400, 70 };
    const Box  frame{ 48, 345.6, 128, 548.8 };
    const auto column = Column(vitals, 192.0, { { 304, 64 }, { 304, 64 } }, { vitals, frame }, 1920);
    REQUIRE(column.size() == 2);
    CHECK(column[0] == Box{ 192, 882, 304, 64 });
    CHECK(column[1] == Box{ 192, 810, 304, 64 });

    // From x 192 a meter reaches the subtitles' room (370..1550), so it goes up past it.
    const Box  subtitles{ 370, 748, 1180, 200 };
    const auto past = Column(vitals, 192.0, { { 304, 64 } }, { vitals, frame, subtitles }, 1920);
    REQUIRE(past.size() == 1);
    CHECK(past[0] == Box{ 192, 676, 304, 64 });  // bottom 740
}

TEST_CASE("the column's surroundings drop the follower frame's room while the frame is off")
{
    const std::vector<Zone> zones{
        { "Vitals", "hud", { 56, 954, 400, 70 } },
        { "Follower frame", "hud", { 48, 345.6, 128, 548.8 } },
        { "Notifications", "notifications", { 48, 56, 400, 231 } },
    };

    const auto off = ColumnSurroundings(zones, false);
    REQUIRE(off.vitals.has_value());
    CHECK_FALSE(off.left.has_value());
    CHECK(off.obstacles.size() == 2);
    const auto column = Column(off.vitals, off.left, { { 304, 64 }, { 304, 64 } }, off.obstacles, 1920);
    REQUIRE(column.size() == 2);
    CHECK(column[0] == Box{ 56, 882, 304, 64 });
    CHECK(column[1] == Box{ 56, 810, 304, 64 });
    CHECK(ZonesShown(zones, false).size() == 2);

    const auto on = ColumnSurroundings(zones, true);
    REQUIRE(on.left.has_value());
    CHECK(*on.left == 192.0);
    CHECK(on.obstacles.size() == 3);
    const auto beside = Column(on.vitals, on.left, { { 304, 64 }, { 304, 64 } }, on.obstacles, 1920);
    REQUIRE(beside.size() == 2);
    CHECK(beside[0] == Box{ 192, 882, 304, 64 });
    CHECK(beside[1] == Box{ 192, 810, 304, 64 });
    CHECK(ZonesShown(zones, true).size() == 3);
}

TEST_CASE("the widget column goes up past what is in its way")
{
    const Box  vitals{ 56, 953, 465, 71 };
    const Box  subtitles{ 370, 748, 1180, 200 };
    const auto column = Column(vitals, std::nullopt, { { 320, 64 }, { 320, 64 } }, { vitals, subtitles }, 1920);
    REQUIRE(column.size() == 2);
    CHECK(column[0].y == 676);  // above the subtitles, which the first would have overlapped
    CHECK(column[1].y == 604);
}

TEST_CASE("without the vitals' room the column starts at the bottom left, and stays on the screen")
{
    const auto column = Column(std::nullopt, std::nullopt, { { 320, 64 } }, {}, 1920);
    REQUIRE(column.size() == 1);
    CHECK(column[0] == Box{ 56, 960, 320, 64 });

    const auto high = Column(Box{ 56, 40, 465, 71 }, std::nullopt, { { 320, 64 } }, {}, 1920);
    CHECK(high[0].y == 0);
}

TEST_CASE("the arrange view's place message is read, its key's own bar and all")
{
    const auto placed = ParsePlaced("_JSW_SUB_WidgetCycle|Fertility Mode/BeeingFemaleWid1.swf|1560|520.5");
    REQUIRE(placed);
    CHECK(placed->key == "_JSW_SUB_WidgetCycle|Fertility Mode/BeeingFemaleWid1.swf");
    CHECK(placed->x == 1560);
    CHECK(placed->y == 520.5);
    CHECK_FALSE(ParsePlaced("key|1|"));
    CHECK_FALSE(ParsePlaced("|1|2"));
    CHECK_FALSE(ParsePlaced("1|2"));
    CHECK_FALSE(ParsePlaced("key|x|2"));
}

TEST_CASE("a part the player placed stands at its place, and the pages are told how far it moved")
{
    const std::vector<Zone> home{
        { "Vitals", "hud", { 56, 954, 400, 70 } },
        { "Crosshair", "hud", { 931, 511, 58, 58 } },
        { "Active effects", "effects", { 1400, 56, 464, 298 } },
    };
    const PlaceMap places{
        { "Vitals", { "bl", 120, 40 } },
        { "Crosshair", { "tl", 0, 0 } },  // the crosshair is not moved
    };

    const auto moved = Moved(home, places, 1920);
    REQUIRE(moved.size() == 3);
    CHECK(moved[0].placed);
    CHECK(moved[0].box == Box{ 120, 970, 400, 70 });
    CHECK_FALSE(moved[1].placed);
    CHECK(moved[1].box == home[1].box);
    CHECK_FALSE(moved[2].placed);
    CHECK(Movable(home[0]));
    CHECK_FALSE(Movable(home[1]));
    CHECK_FALSE(Movable(Zone{ "Prompt", "hud", { 776, 585, 368, 176 } }));

    const auto shifts = ShiftsOf(home, moved);
    REQUIRE(shifts.size() == 1);
    CHECK(shifts.at("Vitals") == Shift{ 64, 16 });

    // On an ultrawide screen a part kept by a right corner stays that far from the right edge.
    const auto wide = Moved(home, { { "Active effects", PlaceOf(home[2].box, 1920) } }, 2560);
    CHECK(wide[2].box == Box{ 2040, 56, 464, 298 });
    CHECK(ShiftsOf(home, wide).at("Active effects") == Shift{ 640, 0 });
}

TEST_CASE("a place is found whatever casing Papyrus gave the widget's script name")
{
    const auto places = PlacesOf(nlohmann::json::parse(R"({"_JSW_SUB_WidgetCycle|Fertility Mode/BeeingFemaleWid1.swf":{"corner":"bl","dx":8,"dy":144}})"));
    REQUIRE(places.size() == 1);
    CHECK(places.contains("_jsw_sub_widgetcycle|Fertility Mode/BeeingFemaleWid1.swf"));
    CHECK(places.find("_JSW_SUB_WIDGETCYCLE|fertility mode/beeingfemalewid1.swf") != places.end());
    CHECK_FALSE(places.contains("_JSW_SUB_WidgetCycle|Other.swf"));
}

TEST_CASE("malformed skin and place JSON types never throw")
{
    std::string problem;
    CHECK_FALSE(ParseSkin(R"({"movie":123,"kind":null,"calls":{"setPercent":"fill"}})", problem));
    const auto skin = ParseSkin(
        R"({"movie":"a.swf","name":42,"kind":null,"percentScale":"bad","width":null,"height":"tall","color":false,"calls":{"setPercent":"fill"}})",
        problem);
    REQUIRE(skin);
    CHECK(skin->kind == "meter");
    CHECK(skin->percentScale == 1.0);

    const auto places = PlacesOf(nlohmann::json::parse(R"({"a":{"corner":123,"dx":"bad","dy":null},"b":{"corner":"tr","dx":10,"dy":20}})"));
    REQUIRE(places.size() == 1);
    CHECK(places.contains("b"));
}
