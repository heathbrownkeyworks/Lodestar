#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>

#include "surfaces/compass/FloatingMarkersRules.h"
#include "surfaces/compass/Marks.h"

using namespace Lodestar::Compass;
using Lodestar::Core::Json;

namespace
{
    // Invented frame numbers, in the order of the marker clip's labels as the movie reads them.
    constexpr Frames kFrames{ .quest = 1, .questDoor = 2, .playerSet = 3, .enemy = 4, .locations = 5, .undiscovered = 70 };
}

TEST_CASE("each single frame is its own kind")
{
    CHECK(Classify(kFrames, 1) == What{ Kind::kQuest });
    CHECK(Classify(kFrames, 2) == What{ Kind::kQuestDoor });
    CHECK(Classify(kFrames, 3) == What{ Kind::kPlayerSet });
    CHECK(Classify(kFrames, 4) == What{ Kind::kEnemy });
}

TEST_CASE("a place's frame is its run's first frame plus its map marker type")
{
    CHECK(Classify(kFrames, 6) == What{ Kind::kLocation, 1 });   // a city
    CHECK(Classify(kFrames, 9) == What{ Kind::kLocation, 4 });   // a cave
    CHECK(Classify(kFrames, 69) == What{ Kind::kLocation, 64 });
    CHECK(Classify(kFrames, 71) == What{ Kind::kUndiscovered, 1 });
    CHECK(Classify(kFrames, 74) == What{ Kind::kUndiscovered, 4 });
}

TEST_CASE("the runs of places are told apart whichever comes first in the clip")
{
    const Frames turned{ .quest = 1, .questDoor = 2, .playerSet = 3, .enemy = 4, .locations = 70, .undiscovered = 5 };
    CHECK(Classify(turned, 9) == What{ Kind::kUndiscovered, 4 });
    CHECK(Classify(turned, 74) == What{ Kind::kLocation, 4 });
}

TEST_CASE("a single frame that lies after the places is still its own kind")
{
    const Frames late{ .quest = 200, .questDoor = 201, .playerSet = 202, .enemy = 203, .locations = 5, .undiscovered = 70 };
    CHECK(Classify(late, 200) == What{ Kind::kQuest });
    CHECK(Classify(late, 203) == What{ Kind::kEnemy });
}

TEST_CASE("a frame that fits nothing, and every frame of a movie that named none, is of no kind")
{
    CHECK(Classify(kFrames, 0) == What{ Kind::kOther });
    CHECK(Classify(kFrames, -3) == What{ Kind::kOther });
    CHECK(Classify(Frames{}, 1) == What{ Kind::kOther });
    CHECK(Classify(Frames{}, 40) == What{ Kind::kOther });
    // Only the quest's frame is known: the rest are of no kind, and 0 is never a match.
    CHECK(Classify(Frames{ .quest = 7 }, 7) == What{ Kind::kQuest });
    CHECK(Classify(Frames{ .quest = 7 }, 8) == What{ Kind::kOther });
}

TEST_CASE("an angle is sent to a tenth of a degree, within 0 to 360")
{
    CHECK(Tenths(0.0) == 0.0);
    CHECK(Tenths(123.44) == 123.4);
    CHECK(Tenths(123.46) == 123.5);
    CHECK(Tenths(359.96) == 0.0);
    CHECK(Tenths(360.0) == 0.0);
    CHECK(Tenths(-0.1) == 359.9);
    CHECK(Tenths(-0.01) == 0.0);
    CHECK(!std::signbit(Tenths(-0.01)));
    CHECK(Tenths(725.0) == 5.0);
    CHECK(Tenths(std::nan("")) == 0.0);
}

TEST_CASE("a marker stands as far from the strip's middle as its heading is from the player's angle")
{
    // The two angles agree: the heading as it is.
    CHECK(OnStrip(40.0, 24.0, 24.0) == 40.0);
    // They differ: 16 degrees right of the player is 16 degrees right of the strip's middle.
    CHECK(OnStrip(40.0, 24.0, 100.0) == 116.0);
    CHECK(OnStrip(350.0, 10.0, 5.0) == 345.0);
    CHECK(OnStrip(10.0, 350.0, 355.0) == 15.0);
}

TEST_CASE("the game's hundred is the page's one")
{
    CHECK(Part(100.0, 1) == 1.0);
    CHECK(Part(62.4, 1) == 0.62);
    CHECK(Part(-5.0, 1) == 0.0);
    CHECK(Part(250.0, 1) == 1.0);
    CHECK(Part(88.0, 5) == 0.9);
    CHECK(Part(2.0, 5) == 0.0);
    CHECK(Part(std::nan(""), 5) == 0.0);
}

TEST_CASE("what the game told its movie becomes what the page draws")
{
    Told told;
    told.player = 24.0;
    told.compass = 24.0;
    told.show = true;
    told.shout = 62.0;
    told.flashes = 2;
    told.frames = kFrames;
    told.marks = { { 40.0, 100.0, 1 }, { 72.02, 80.0, 7 }, { 350.0, 0.0, 9 }, { 104.0, 45.0, 82 }, { 200.0, 100.0, 4 } };

    const Reading reading = Read(told);
    CHECK(reading.heading == 24.0);
    CHECK(reading.strip);
    CHECK(reading.shout == 0.62);
    CHECK(reading.flash == 2);
    // The marker the game faded right out is left out.
    REQUIRE(reading.marks.size() == 4);
    CHECK(reading.marks[0] == Mark{ 40.0, 1.0, { Kind::kQuest } });
    CHECK(reading.marks[1] == Mark{ 72.0, 0.8, { Kind::kLocation, 2 } });
    CHECK(reading.marks[2] == Mark{ 104.0, 0.45, { Kind::kUndiscovered, 12 } });
    CHECK(reading.marks[3] == Mark{ 200.0, 1.0, { Kind::kEnemy } });

    CHECK(Json::parse(Text(reading)) ==
          Json::parse(R"({"heading":24.0,"strip":true,"shout":0.62,"flash":2,"marks":[
              {"bearing":40.0,"alpha":1.0,"kind":"quest"},
              {"bearing":72.0,"alpha":0.8,"kind":"place","type":2},
              {"bearing":104.0,"alpha":0.45,"kind":"undiscovered","type":12},
              {"bearing":200.0,"alpha":1.0,"kind":"foe"}]})"));
}

TEST_CASE("an angle that only trembles gives the same reading")
{
    Told told;
    told.show = true;
    told.compass = 123.41;
    const Reading before = Read(told);
    told.compass = 123.44;
    CHECK(Read(told) == before);
    told.compass = 123.46;
    CHECK(Read(told) != before);
}

TEST_CASE("without the game's compass only the voice is drawn, and nothing once it is back")
{
    Told told;
    told.show = false;
    told.frames = kFrames;
    told.marks = { { 40.0, 100.0, 1 } };
    told.shout = 30.0;

    Reading reading = Read(told);
    CHECK(!reading.strip);
    CHECK(reading.marks.empty());
    CHECK(Draws(reading));

    told.shout = 100.0;
    CHECK(!Draws(Read(told)));
    told.show = true;
    CHECK(Draws(Read(told)));
}

TEST_CASE("with the shout's cooldown gauge on, the compass draws no line and no blink of its own")
{
    Told told;
    told.show = false;
    told.frames = kFrames;
    told.shout = 30.0;
    told.flashes = 2;

    Reading reading = Read(told);
    LeaveVoice(reading);
    CHECK(reading.shout == 1.0);
    CHECK(reading.flash == 0);
    CHECK(!Draws(reading));  // the voice alone no longer brings the compass up

    told.show = true;
    reading = Read(told);
    LeaveVoice(reading);
    CHECK(Draws(reading));  // the strip still shows
    CHECK(reading.shout == 1.0);
}

TEST_CASE("no more than the most markers are sent, the first the game lists")
{
    Told told;
    told.show = true;
    told.frames = kFrames;
    for (int i = 0; i < 200; ++i) {
        told.marks.push_back({ static_cast<double>(i), 100.0, 4 });
    }
    const Reading reading = Read(told);
    REQUIRE(reading.marks.size() == kMost);
    CHECK(reading.marks.back().bearing == static_cast<double>(kMost - 1));
}

// ---- The marker the player faces: details paired by order, the faced one, hiding, and focus -------------------

namespace
{
    // A reading facing a_heading with one marker for each of a_bearings, its id from a_ids.
    Reading Ahead(double a_heading, std::vector<std::pair<double, std::uint32_t>> a_marks)
    {
        Reading reading;
        reading.heading = a_heading;
        reading.strip = true;
        int at = 0;
        for (const auto& [bearing, id] : a_marks) {
            reading.marks.push_back({ bearing, 1.0, { Kind::kLocation, 4 }, false, id, at++ });
        }
        return reading;
    }

    // The id of the marker faced, or 0.
    std::uint32_t FacedId(Lodestar::Compass::Facing& a_facing, const Reading& a_reading, double a_seconds)
    {
        const auto at = a_facing.Update(a_reading, a_seconds);
        return at ? a_reading.marks[*at].id : 0;
    }

    Told Paired()
    {
        Told told;
        told.player = 0.0;
        told.compass = 0.0;
        told.show = true;
        told.frames = kFrames;
        //               heading alpha frame
        told.marks = { { 2.0, 100.0, 9 },      // a cave
            { 40.0, 100.0, 1 },                // a quest
            { 60.0, 100.0, 2 },                // the door on the way to a quest
            { 90.0, 100.0, 4 },                // a foe
            { 120.0, 100.0, 74 } };            // a cave not yet found
        told.details = { { 11, Kind::kLocation, "Embershard Mine", "", 9000.0, 0.0 },
            { 12, Kind::kQuest, "Bleak Falls Barrow", "Retrieve the Dragonstone", 30000.0, 2000.0 },
            { 13, Kind::kQuestDoor, "Riverwood", "Speak to Lucan", 4000.0, 0.0 },
            { 14, Kind::kEnemy, "Bandit Chief", "", 900.0, 0.0 },
            { 15, Kind::kUndiscovered, "Hidden Cave", "", 8000.0, -700.0 } };
        return told;
    }

    // The focus of the marker at a_heading in Paired(), its reading taken with a_options.
    std::optional<Focus> FocusAt(double a_heading, Options a_options = {})
    {
        Told       told = Paired();
        const auto reading = Read(told, a_options);
        for (std::size_t i = 0; i < reading.marks.size(); ++i) {
            if (reading.marks[i].bearing == a_heading) {
                return Describe(reading, i, told, a_options);
            }
        }
        return std::nullopt;
    }
}

TEST_CASE("feet are rounded to five, and to ten from a thousand")
{
    CHECK(Feet(0.0) == 0);
    CHECK(Feet(1813.0) == 85);    // 84.98 ft
    CHECK(Feet(21291.0) == 1000);  // 998.0 ft, to five
    CHECK(Feet(26453.0) == 1240);  // 1239.98 ft
    CHECK(Feet(-5.0) == 0);
}

TEST_CASE("feet of nothing and of nonsense")
{
    Told told = Paired();
    told.details[0].distance = std::nan("");
    Reading reading = Read(told);
    CHECK_FALSE(Describe(reading, 0, told, {}).has_value());

    told.details[0].distance = 0.0;
    reading = Read(told);
    REQUIRE(Describe(reading, 0, told, {}).has_value());
    CHECK(Describe(reading, 0, told, {})->feet == 0);

    told.details[0].rise = std::numeric_limits<double>::infinity();
    CHECK_FALSE(Describe(Read(told), 0, told, {}).has_value());
}

TEST_CASE("a height is sent from thirty feet either way")
{
    CHECK(Rise(640.0) == 30);
    CHECK_FALSE(Rise(600.0).has_value());  // 28.1 ft before rounding
    CHECK(Rise(-700.0) == -35);
    CHECK(Rise(1280.0) == 60);
    CHECK_FALSE(Rise(0.0).has_value());
}

TEST_CASE("facing starts within ten degrees after a moment")
{
    Lodestar::Compass::Facing facing;
    const Reading             reading = Ahead(0.0, { { 8.0, 7 } });
    CHECK(FacedId(facing, reading, 0.0) == 0);
    CHECK(FacedId(facing, reading, 0.05) == 0);
    CHECK(FacedId(facing, reading, 0.03) == 7);

    Lodestar::Compass::Facing far;
    const Reading             wide = Ahead(0.0, { { 11.0, 7 } });
    CHECK(FacedId(far, wide, 1.0) == 0);
}

TEST_CASE("facing holds to thirty-five degrees")
{
    Lodestar::Compass::Facing facing;
    REQUIRE(FacedId(facing, Ahead(0.0, { { 8.0, 7 } }), 0.1) == 7);
    CHECK(FacedId(facing, Ahead(-26.0, { { 8.0, 7 } }), 0.0) == 7);  // 34 degrees off
    CHECK(FacedId(facing, Ahead(-28.0, { { 8.0, 7 } }), 0.0) == 0);  // 36 degrees off: at once
}

TEST_CASE("facing holds against a neighbour that trembles")
{
    Lodestar::Compass::Facing facing;
    std::uint32_t             first = 0;
    for (int frame = 0; frame < 10; ++frame) {
        // The two swap places in the game's list each frame, and their bearings tremble.
        // Each is the nearer one every other frame, by a fifth of a degree.
        const double  tremble = frame % 2 ? 0.1 : -0.1;
        const Reading reading = frame % 2 ? Ahead(0.0, { { 0.4 + tremble, 1 }, { -0.4 + tremble, 2 } })
                                          : Ahead(0.0, { { -0.4 + tremble, 2 }, { 0.4 + tremble, 1 } });
        const auto faced = FacedId(facing, reading, 0.1);
        if (!first) {
            first = faced;
        }
        CHECK(faced == first);
    }
    CHECK(first == 1);
}

TEST_CASE("a nearer marker takes over after its moment")
{
    Lodestar::Compass::Facing facing;
    REQUIRE(FacedId(facing, Ahead(0.0, { { 5.0, 1 } }), 0.1) == 1);
    const Reading both = Ahead(0.0, { { 5.0, 1 }, { 3.5, 2 } });  // 1.5 degrees nearer
    CHECK(FacedId(facing, both, 0.0) == 1);
    CHECK(FacedId(facing, both, 0.05) == 1);
    CHECK(FacedId(facing, both, 0.05) == 2);

    // Nearer by no more than a degree, it never does.
    Lodestar::Compass::Facing held;
    REQUIRE(FacedId(held, Ahead(0.0, { { 5.0, 1 } }), 0.1) == 1);
    const Reading close = Ahead(0.0, { { 5.0, 1 }, { 4.2, 2 } });
    CHECK(FacedId(held, close, 1.0) == 1);
    CHECK(FacedId(held, close, 1.0) == 1);
}

TEST_CASE("a faced marker that goes takes its label with it")
{
    Lodestar::Compass::Facing facing;
    REQUIRE(FacedId(facing, Ahead(0.0, { { 2.0, 1 } }), 0.1) == 1);
    CHECK(FacedId(facing, Ahead(0.0, {}), 0.0) == 0);
    // And a marker without an id (no hooks) is never faced.
    CHECK(FacedId(facing, Ahead(0.0, { { 1.0, 0 } }), 1.0) == 0);
}

TEST_CASE("counts that differ give no details")
{
    Told told = Paired();
    told.details.pop_back();
    const Reading reading = Read(told);
    REQUIRE(reading.marks.size() == 5);
    for (const Mark& mark : reading.marks) {
        CHECK(mark.id == 0);
        CHECK(mark.detail == -1);
    }
    Lodestar::Compass::Facing facing;
    CHECK_FALSE(facing.Update(reading, 1.0).has_value());
}

TEST_CASE("each marker takes its detail by its place in the game's list")
{
    const Reading reading = Read(Paired());
    REQUIRE(reading.marks.size() == 5);
    CHECK(reading.marks[0].id == 11);
    CHECK(reading.marks[1].id == 12);
    CHECK(reading.marks[4].id == 15);
    CHECK(reading.marks[4].detail == 4);

    // A marker the game faded right out drops away, and the rest keep their own details.
    Told faded = Paired();
    faded.marks[1].alpha = 0.0;
    const Reading kept = Read(faded);
    REQUIRE(kept.marks.size() == 4);
    CHECK(kept.marks[1].id == 13);
    CHECK(kept.marks[1].detail == 2);
}

TEST_CASE("foes and undiscovered places are hidden or unknown by the settings")
{
    Options noFoes;
    noFoes.foes = false;
    Reading reading = Read(Paired(), noFoes);
    REQUIRE(reading.marks.size() == 4);
    for (const Mark& mark : reading.marks) {
        CHECK(mark.what.kind != Kind::kEnemy);
    }
    CHECK(reading.marks[3].id == 15);  // the cave not found keeps its own detail

    Options unknown;
    unknown.undiscovered = Undiscovered::kUnknown;
    reading = Read(Paired(), unknown);
    REQUIRE(reading.marks.size() == 5);
    CHECK(reading.marks[4].unknown);
    CHECK_FALSE(reading.marks[0].unknown);

    Options hidden;
    hidden.undiscovered = Undiscovered::kHidden;
    reading = Read(Paired(), hidden);
    REQUIRE(reading.marks.size() == 4);
    CHECK(reading.marks.back().what.kind == Kind::kEnemy);

    // Hiding needs no details: a game without the hooks hides them all the same.
    Told bare = Paired();
    bare.details.clear();
    CHECK(Read(bare, noFoes).marks.size() == 4);
}

TEST_CASE("a quest shows its objective or its target")
{
    REQUIRE(FocusAt(40.0).has_value());
    CHECK(FocusAt(40.0)->name == "Retrieve the Dragonstone");
    CHECK(FocusAt(40.0)->feet == 1410);  // 1406.25 ft
    CHECK(FocusAt(40.0)->rise == 95);    // 93.75 ft

    Options target;
    target.questLabel = QuestLabel::kTarget;
    CHECK(FocusAt(40.0, target)->name == "Bleak Falls Barrow");

    Options flat;
    flat.height = false;
    CHECK_FALSE(FocusAt(40.0, flat)->rise.has_value());

    // An objective the game left empty: the target's name rather than nothing.
    Told told = Paired();
    told.details[1].objective.clear();
    const Reading reading = Read(told);
    CHECK(Describe(reading, 1, told, {})->name == "Bleak Falls Barrow");
}

TEST_CASE("a door shows its quest's label")
{
    REQUIRE(FocusAt(60.0).has_value());
    CHECK(FocusAt(60.0)->name == "Speak to Lucan");
}

TEST_CASE("an undiscovered place has no name")
{
    const auto focus = FocusAt(120.0);
    REQUIRE(focus.has_value());
    CHECK(focus->name.empty());
    CHECK(focus->feet == 375);
    CHECK(focus->rise == -35);
}

TEST_CASE("a place and a foe show their own names")
{
    CHECK(FocusAt(2.0)->name == "Embershard Mine");
    CHECK(FocusAt(90.0)->name == "Bandit Chief");
}

TEST_CASE("with the details off nothing is described")
{
    Options off;
    off.details = false;
    CHECK_FALSE(FocusAt(2.0, off).has_value());
}

TEST_CASE("the message carries focus and unknown only when they hold")
{
    Reading reading;
    reading.heading = 0.0;
    reading.strip = true;
    reading.marks = { { 2.0, 1.0, { Kind::kLocation, 4 }, false, 11, 0 }, { 120.0, 1.0, { Kind::kUndiscovered, 4 }, true, 15, 1 } };
    CHECK(Json::parse(Text(reading)) == Json::parse(R"({"heading":0.0,"strip":true,"shout":1.0,"flash":0,"marks":[
        {"bearing":2.0,"alpha":1.0,"kind":"place","type":4,"id":11},
        {"bearing":120.0,"alpha":1.0,"kind":"undiscovered","type":4,"unknown":true,"id":15}]})"));

    reading.focus = Focus{ 0, "Embershard Mine", 420, std::nullopt };
    CHECK(Json::parse(Text(reading))["focus"] == Json::parse(R"({"mark":0,"name":"Embershard Mine","feet":420})"));
    reading.focus = Focus{ 1, "", 375, -35 };
    CHECK(Json::parse(Text(reading))["focus"] == Json::parse(R"({"mark":1,"feet":375,"rise":-35})"));
}

TEST_CASE("settings come from the file, and nonsense gives the default")
{
    const Options read = OptionsFrom(Json::parse(R"({"questLabel":"target","undiscovered":"what","foes":false,"height":7,"clock":false})"));
    CHECK(read.questLabel == QuestLabel::kTarget);
    CHECK(read.undiscovered == Undiscovered::kShown);
    CHECK_FALSE(read.foes);
    CHECK(read.height);
    CHECK(read.details);
    CHECK_FALSE(read.clock);
    CHECK(OptionsFrom(Json::parse(R"({"undiscovered":"hidden"})")).undiscovered == Undiscovered::kHidden);
    CHECK(OptionsFrom(Json::parse(R"({"undiscovered":"unknown"})")).undiscovered == Undiscovered::kUnknown);
    CHECK(OptionsFrom(Json()).inside);
    CHECK(OptionsFrom(Json()).clock);

    // The defaults and the panel name the same ten settings.
    const Json defaults = SettingDefaults();
    CHECK(defaults == Json::parse(
        R"({"details":true,"height":true,"questLabel":"objective","undiscovered":"shown","foes":true,"inside":true,"clock":true,"markerDistances":"quest","units":"feet","opacity":100})"));
    const Json fields = SettingFields();
    REQUIRE(fields.size() == 10);
    for (const Json& field : fields) {
        CHECK(defaults.contains(field["key"].get<std::string>()));
    }
    CHECK(fields[2]["label"] == "Quest marker shows");
    const Json unknown{ { "value", "unknown" }, { "label", "As \"?\"" } };
    CHECK(fields[3]["choices"][1] == unknown);
    CHECK(fields[6]["key"] == "clock");
    CHECK(fields[6]["label"] == "Clock and date");
    CHECK(fields[7]["key"] == "markerDistances");
    CHECK(fields[8]["key"] == "units");
    CHECK(fields[9]["key"] == "opacity");
    CHECK(fields[9]["label"] == "Opacity");
    CHECK(OptionsFrom(Json::parse(R"({"markerDistances":"all","units":"meters"})")).markerDistances == MarkerDistances::kAll);
    CHECK(OptionsFrom(Json::parse(R"({"markerDistances":"off"})")).markerDistances == MarkerDistances::kOff);
    CHECK(OptionsFrom(Json::parse(R"({"units":"meters"})")).units == DistanceUnits::kMeters);
}

TEST_CASE("clock formats Tamrielic date, season, sky state and real-world time")
{
    CHECK(SeasonForMonth(0) == "winter");
    CHECK(SeasonForMonth(1) == "winter");
    CHECK(SeasonForMonth(2) == "spring");
    CHECK(SeasonForMonth(4) == "spring");
    CHECK(SeasonForMonth(5) == "summer");
    CHECK(SeasonForMonth(7) == "summer");
    CHECK(SeasonForMonth(8) == "autumn");
    CHECK(SeasonForMonth(10) == "autumn");
    CHECK(SeasonForMonth(11) == "winter");

    CHECK(FormatClock12(0, 5) == "12:05 AM");
    CHECK(FormatClock12(12, 0) == "12:00 PM");
    CHECK(FormatClock12(21, 42) == "9:42 PM");

    const ClockInfo day = BuildClock(9.7, 1, 17, 11, 201, 9, 33);
    CHECK(day.gameTime == "9:42 AM");
    CHECK(day.date == "Morndas, 17 Evening Star, 4E 201");
    CHECK(day.season == "winter");
    CHECK(day.realTime == "9:33 AM");
    CHECK_FALSE(day.night);

    const ClockInfo night = BuildClock(22.25, 6, 9, 9, 201, 23, 4);
    CHECK(night.gameTime == "10:15 PM");
    CHECK(night.date == "Loredas, 9 Frostfall, 4E 201");
    CHECK(night.season == "autumn");
    CHECK(night.realTime == "11:04 PM");
    CHECK(night.night);

    // Text() includes clock only when present.
    Reading reading;
    reading.heading = 0.0;
    reading.strip = true;
    CHECK_FALSE(Json::parse(Text(reading)).contains("clock"));
    reading.clock = day;
    CHECK(Json::parse(Text(reading))["clock"] == Json::parse(
        R"({"gameTime":"9:42 AM","date":"Morndas, 17 Evening Star, 4E 201","season":"winter","realTime":"9:33 AM","night":false})"));
}

// ---- From the final review ---------------------------------------------------------------------------------

TEST_CASE("two markers sharing an id: the one nearer the middle is faced, and held")
{
    Lodestar::Compass::Facing facing;
    // One objective's two targets, or anything else the hooks gave one id.
    const Reading twins = Ahead(0.0, { { 0.0, 9 }, { 40.0, 9 } });
    const auto    first = facing.Update(twins, 0.1);
    REQUIRE(first.has_value());
    CHECK(twins.marks[*first].bearing == 0.0);
    for (int frame = 0; frame < 10; ++frame) {
        const auto faced = facing.Update(twins, 1.0 / 60.0);
        REQUIRE(faced.has_value());
        CHECK(twins.marks[*faced].bearing == 0.0);
    }
    // And listed the other way round.
    const Reading turned = Ahead(0.0, { { 40.0, 9 }, { 0.0, 9 } });
    const auto    held = facing.Update(turned, 1.0 / 60.0);
    REQUIRE(held.has_value());
    CHECK(turned.marks[*held].bearing == 0.0);
}

TEST_CASE("a frame the hooks could not pair keeps the marker faced for the next")
{
    Lodestar::Compass::Facing facing;
    REQUIRE(FacedId(facing, Ahead(0.0, { { 2.0, 1 } }), 0.1) == 1);
    // The counts differed: the same marker comes without its id.
    CHECK_FALSE(facing.Update(Ahead(0.0, { { 2.0, 0 } }), 1.0 / 60.0).has_value());
    // Paired again, it is faced at once, with no new moment to wait.
    CHECK(FacedId(facing, Ahead(0.0, { { 2.0, 1 } }), 0.0) == 1);
}

TEST_CASE("two markers that swap as the nearest every frame are faced all the same")
{
    Lodestar::Compass::Facing facing;
    std::uint32_t             faced = 0;
    for (int frame = 0; frame < 12 && !faced; ++frame) {
        // A fifth of a degree apart either side of the middle, trading places at 60 frames a second.
        const double tremble = frame % 2 ? 0.1 : -0.1;
        faced = FacedId(facing, Ahead(0.0, { { 0.2 + tremble, 1 }, { -0.2 + tremble, 2 } }), 1.0 / 60.0);
    }
    CHECK(faced != 0);
}

TEST_CASE("a place the hooks saw as not yet found never says its name, whatever the movie called it")
{
    Told told = Paired();
    told.frames = Frames{};  // a movie that names none of its frames: every marker is of no kind
    const Reading reading = Read(told);
    REQUIRE(reading.marks[4].what.kind == Kind::kOther);
    const auto focus = Describe(reading, 4, told, {});
    REQUIRE(focus.has_value());
    CHECK(focus->name.empty());
    CHECK(focus->feet == 375);
}

TEST_CASE("named place overrides like High Hrothgar and temples emit their art key on the compass")
{
    Told told;
    told.show = true;
    told.frames = kFrames;
    told.marks = {
        { 10.0, 100.0, kFrames.locations + 62 },     // High Hrothgar with a CoMAP custom type (>= 60)
        { 20.0, 100.0, kFrames.locations + 34 },     // Temple of Kynareth (shrine type 34)
        { 30.0, 100.0, kFrames.undiscovered + 34 },  // Shrine of Talos (ordinary shrine)
        { 40.0, 100.0, kFrames.locations + 4 },      // Bleak Falls Barrow (cave)
    };
    told.details = {
        { 1, Kind::kLocation, "High Hrothgar", "", 500.0, 100.0 },
        { 2, Kind::kLocation, "Temple of Kynareth", "", 400.0, 0.0 },
        { 3, Kind::kUndiscovered, "Shrine of Talos", "", 600.0, 0.0 },
        { 4, Kind::kLocation, "Bleak Falls Barrow", "", 700.0, 0.0 },
    };
    const Reading reading = Read(told);
    REQUIRE(reading.marks.size() == 4);
    CHECK(reading.marks[0].art == "map-high-hrothgar");
    CHECK(reading.marks[1].art == "map-temple");
    CHECK(reading.marks[2].art.empty());
    CHECK(reading.marks[3].art.empty());
    const Json sent = Json::parse(Text(reading));
    CHECK(sent["marks"][0]["art"] == "map-high-hrothgar");
    CHECK(sent["marks"][1]["art"] == "map-temple");
    CHECK_FALSE(sent["marks"][2].contains("art"));
    CHECK_FALSE(sent["marks"][3].contains("art"));

    // Heading-only updates can omit the unchanged marker array.
    const Json headingOnly = Json::parse(Text(reading, false));
    CHECK_FALSE(headingOnly.contains("marks"));
    CHECK(headingOnly["heading"] == reading.heading);
}

TEST_CASE("AddMarker call sites accept direct AddMarker or external SKSE trampoline hooks, and refuse non-calls or wrong game targets")
{
    constexpr std::uintptr_t kBase = 0x7FF700000000ull;
    constexpr std::uintptr_t kEnd = 0x7FF704000000ull;
    constexpr std::uintptr_t kAdd = kBase + 0x93C540ull;

    // Direct call to HUDMarkerManager::AddMarker.
    CHECK(IsChainableCallTarget(kAdd, kAdd, kBase, kEnd));

    // External SKSE write_call<5> trampolines (below or above SkyrimSE.exe, e.g. ScrabsPapyrusExtender).
    CHECK(IsChainableCallTarget(kBase - 0x00010000ull, kAdd, kBase, kEnd));
    CHECK(IsChainableCallTarget(kEnd + 0x00010000ull, kAdd, kBase, kEnd));

    // Not a 0xE8 call (e.g. 0xE9 branch hook or shifted offset).
    CHECK_FALSE(IsChainableCallTarget(0, kAdd, kBase, kEnd));

    // Points to a different function inside SkyrimSE.exe (wrong offset).
    CHECK_FALSE(IsChainableCallTarget(kBase + 0x123450ull, kAdd, kBase, kEnd));
    CHECK_FALSE(IsChainableCallTarget(kBase, kAdd, kBase, kEnd));

    // Degenerate image bounds fall back to exact match only.
    CHECK(IsChainableCallTarget(kAdd, kAdd, kBase, kBase));
    CHECK_FALSE(IsChainableCallTarget(kBase - 0x1000ull, kAdd, kBase, kBase));
}

TEST_CASE("markerDistances attaches rounded feet to quest or all non-enemy markers, and units emits meters when chosen")
{
    Told told;
    told.show = true;
    told.frames = kFrames;
    told.marks = {
        { 10.0, 100.0, 1 },  // quest
        { 40.0, 100.0, 9 },  // cave (location)
        { 70.0, 100.0, 4 },  // enemy
    };
    told.details = {
        Detail{ 101, Kind::kQuest, "Bleak Falls", "Find the Dragonstone", 2000.0, 0.0 },
        Detail{ 102, Kind::kLocation, "Embershard Mine", "", 8000.0, 0.0 },
        Detail{ 103, Kind::kEnemy, "Bandit", "", 500.0, 0.0 },
    };

    // Default ("quest"): only quest markers carry feet; default units ("feet") omitted.
    const Reading questOnly = Read(told);
    REQUIRE(questOnly.marks.size() == 3);
    CHECK(questOnly.marks[0].feet == Feet(2000.0));
    CHECK_FALSE(questOnly.marks[1].feet.has_value());
    CHECK_FALSE(questOnly.marks[2].feet.has_value());
    const Json questJson = Json::parse(Text(questOnly));
    CHECK(questJson["marks"][0]["feet"] == Feet(2000.0));
    CHECK_FALSE(questJson["marks"][1].contains("feet"));
    CHECK_FALSE(questJson.contains("units"));

    // "all" + "meters": quest + location carry feet (enemy still omitted), and units == "meters".
    Options allMeters;
    allMeters.markerDistances = MarkerDistances::kAll;
    allMeters.units = DistanceUnits::kMeters;
    const Reading allRead = Read(told, allMeters);
    CHECK(allRead.marks[0].feet == Feet(2000.0));
    CHECK(allRead.marks[1].feet == Feet(8000.0));
    CHECK_FALSE(allRead.marks[2].feet.has_value());
    const Json allJson = Json::parse(Text(allRead));
    CHECK(allJson["units"] == "meters");
    CHECK(allJson["marks"][1]["feet"] == Feet(8000.0));

    // "off": no mark carries feet.
    Options offOpts;
    offOpts.markerDistances = MarkerDistances::kOff;
    const Reading offRead = Read(told, offOpts);
    CHECK_FALSE(offRead.marks[0].feet.has_value());
    CHECK_FALSE(offRead.marks[1].feet.has_value());
}

TEST_CASE("compass opacity defaults to 100, clamps settings, and omits the default from JSON")
{
    CHECK(SettingDefaults()["opacity"] == 100);
    const Json fields = SettingFields();
    const bool hasOpacityField = std::ranges::any_of(fields, [](const Json& f) { return f.value("key", "") == "opacity"; });
    CHECK(hasOpacityField);

    CHECK(OptionsFrom(Json{ { "opacity", -10 } }).opacity == 0);
    CHECK(OptionsFrom(Json{ { "opacity", 150 } }).opacity == 100);
    CHECK(OptionsFrom(Json{ { "opacity", 42.6 } }).opacity == 43);
    CHECK(OptionsFrom(Json{ { "opacity", "50" } }).opacity == 100);

    Told told;
    told.show = true;
    told.frames = kFrames;
    const Reading defaultRead = Read(told, OptionsFrom(Json::object()));
    CHECK(defaultRead.opacity == 100);
    CHECK_FALSE(Json::parse(Text(defaultRead)).contains("opacity"));

    const Reading translucent = Read(told, OptionsFrom(Json{ { "opacity", 45 } }));
    CHECK(translucent.opacity == 45);
    CHECK(Json::parse(Text(translucent))["opacity"] == 45);
}

TEST_CASE("floating quest marker rules classify frames, validate bounds, and compute centered layouts")
{
    CHECK(Floating::KindFromFrame(0) == Floating::MarkerKind::kQuest);
    CHECK(Floating::KindFromFrame(1) == Floating::MarkerKind::kQuest);
    CHECK(Floating::KindFromFrame(2) == Floating::MarkerKind::kDoor);
    CHECK(Floating::KindFromFrame(3) == Floating::MarkerKind::kDoor);

    CHECK_FALSE(Floating::MeasureBounds(std::nan(""), 0.0, 20.0, 30.0).has_value());
    CHECK_FALSE(Floating::MeasureBounds(0.0, 0.0, std::numeric_limits<double>::infinity(), 30.0).has_value());
    CHECK_FALSE(Floating::MeasureBounds(0.0, 0.0, 4.0, 4.0).has_value());
    CHECK_FALSE(Floating::MeasureBounds(0.0, 0.0, 1000.0, 20.0).has_value());

    // Bottom-anchored marker bounds (-12..12, -36..0).
    const auto bottom = Floating::MeasureBounds(-12.0, -36.0, 12.0, 0.0);
    REQUIRE(bottom.has_value());
    CHECK(bottom->valid);
    CHECK(bottom->cx == Catch::Approx(0.0));
    CHECK(bottom->cy == Catch::Approx(-18.0));
    CHECK(bottom->measured == Catch::Approx(36.0));

    // Centered marker bounds (-15..15, -20..20).
    const auto centered = Floating::MeasureBounds(-15.0, -20.0, 15.0, 20.0);
    REQUIRE(centered.has_value());
    CHECK(centered->cx == Catch::Approx(0.0));
    CHECK(centered->cy == Catch::Approx(0.0));
    CHECK(centered->measured == Catch::Approx(40.0));

    const auto q = Floating::LayoutFor(*bottom, Floating::MarkerKind::kQuest);
    const double qIconSide = 36.0 * Floating::kQuestSizeMult;
    const double qHaloSide = qIconSide * Floating::kHaloSizeMult;
    CHECK(q.icon.x == Catch::Approx(bottom->cx - qIconSide * 0.5));
    CHECK(q.icon.y == Catch::Approx(bottom->cy - qIconSide * 0.5));
    CHECK(q.icon.scalePct == Catch::Approx((qIconSide / Floating::kMarkerTextureSide) * 100.0));
    CHECK(q.halo.x == Catch::Approx(bottom->cx - qHaloSide * 0.5));
    CHECK(q.halo.y == Catch::Approx(bottom->cy - qHaloSide * 0.5));
    CHECK(q.halo.scalePct == Catch::Approx((qHaloSide / Floating::kHaloTextureSide) * 100.0));

    const auto d = Floating::LayoutFor(*bottom, Floating::MarkerKind::kDoor);
    const double dIconSide = 36.0 * Floating::kDoorSizeMult;
    CHECK(d.icon.x == Catch::Approx(bottom->cx - dIconSide * 0.5));
    CHECK(d.icon.y == Catch::Approx(bottom->cy - dIconSide * 0.5));
    CHECK(d.icon.scalePct == Catch::Approx((dIconSide / Floating::kMarkerTextureSide) * 100.0));
    CHECK(d.icon.scalePct > q.icon.scalePct);
}
