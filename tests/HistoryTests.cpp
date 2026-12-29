#include <catch2/catch_test_macros.hpp>

#include "surfaces/notifications/History.h"

using Lodestar::Core::Json;
using Lodestar::Notifications::History;

TEST_CASE("the history lists the newest line first")
{
    History history{ 10 };
    CHECK(history.List() == Json::array());

    history.Add("Iron Sword added", "Morndas, 9:14 AM");
    history.Add("Quest started", "Morndas, 9:20 AM");

    const Json list = history.List();
    REQUIRE(list.size() == 2);
    CHECK(list[0] == Json{ { "text", "Quest started" }, { "when", "Morndas, 9:20 AM" } });
    CHECK(list[1]["text"] == "Iron Sword added");
}

TEST_CASE("the history keeps only so many lines, and the oldest goes first")
{
    History history{ 3 };
    for (const char* text : { "one", "two", "three", "four", "five" }) {
        history.Add(text, "");
    }

    const Json list = history.List();
    REQUIRE(list.size() == 3);
    CHECK(list[0]["text"] == "five");
    CHECK(list[2]["text"] == "three");
}

TEST_CASE("a line without text is not kept, and the same line twice is kept twice")
{
    History history{ 10 };
    history.Add("", "Morndas, 9:14 AM");
    history.Add("Lockpick added", "");
    history.Add("Lockpick added", "");

    CHECK(history.List().size() == 2);
}
