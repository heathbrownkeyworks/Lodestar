#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "surfaces/map/Places.h"

using Lodestar::Map::Listed;
using Lodestar::Map::ListedPlaces;
using Lodestar::Map::PickedIndex;
using Lodestar::Map::Place;
using Lodestar::Map::PlacesMessage;

namespace
{
    std::vector<std::string> Names(const std::vector<Place>& a_places)
    {
        std::vector<std::string> names;
        for (const auto& place : a_places) {
            names.push_back(place.name);
        }
        return names;
    }
}

TEST_CASE("the search lists the movie's places: vanilla types 1 to 59 and custom types > 66")
{
    CHECK_FALSE(Listed(0));
    CHECK(Listed(1));
    CHECK(Listed(59));
    CHECK_FALSE(Listed(60));
    CHECK_FALSE(Listed(61));  // a door
    CHECK_FALSE(Listed(65));  // custom destination
    CHECK_FALSE(Listed(66));  // the player
    CHECK(Listed(67));        // CoMAP / mod custom place type
    CHECK(Listed(120));

    const auto places = ListedPlaces({ { 0, "Whiterun", 40 }, { 1, "Whiterun Main Gate", 61 }, { 2, "You", 66 }, { 3, "Lake Ilinalta", 0 },
        { 4, "Riverwood", 2 }, { 5, "High Hrothgar", 88, true, "map-high-hrothgar" } });
    CHECK(Names(places) == std::vector<std::string>{ "High Hrothgar", "Riverwood", "Whiterun" });
}

TEST_CASE("a place with no name is left out, and a name loses the spaces round it")
{
    const auto places = ListedPlaces({ { 0, "", 2 }, { 1, "   ", 2 }, { 2, "  Spaced Out Camp \t", 5 }, { 3, "Alftand", 8 } });
    CHECK(Names(places) == std::vector<std::string>{ "Alftand", "Spaced Out Camp" });
}

TEST_CASE("places are in order of their names whatever the case, and two of one name by their marker's number")
{
    const auto places = ListedPlaces({ { 7, "abandoned Shack", 30 }, { 3, "Abandoned Shack", 30 }, { 1, "Whiterun Stables", 21 },
        { 2, "Whiterun", 40 }, { 5, "bleak Falls Barrow", 7 }, { 4, "Alftand", 8 } });
    CHECK(Names(places) == std::vector<std::string>{ "Abandoned Shack", "abandoned Shack", "Alftand", "bleak Falls Barrow", "Whiterun",
        "Whiterun Stables" });
    CHECK(places[0].index == 3);
    CHECK(places[1].index == 7);
}

TEST_CASE("the page is sent each place's number, name, type and whether it is discovered, and whether more are coming")
{
    const auto message = PlacesMessage({ { 12, "Bleak Falls Barrow", 7, true }, { 30, "Ustengrav", 7, false } }, true);
    CHECK(message.dump() ==
          R"({"loading":true,"places":[{"found":true,"index":12,"name":"Bleak Falls Barrow","type":7},)"
          R"({"found":false,"index":30,"name":"Ustengrav","type":7}]})");
    CHECK(PlacesMessage({}, false).dump() == R"({"loading":false,"places":[]})");
}

TEST_CASE("a pick names a marker's number, and anything else names none")
{
    CHECK(PickedIndex("pick|0") == 0);
    CHECK(PickedIndex("pick|417") == 417);
    CHECK(PickedIndex("pick|") == -1);
    CHECK(PickedIndex("pick|-3") == -1);
    CHECK(PickedIndex("pick|12a") == -1);
    CHECK(PickedIndex("pick|1234567890") == -1);
    CHECK(PickedIndex("close") == -1);
    CHECK(PickedIndex("") == -1);
}
