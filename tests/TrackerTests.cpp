#include <catch2/catch_test_macros.hpp>

#include "surfaces/tracker/Board.h"

using namespace Lodestar::Tracker;

namespace
{
    Seen Objective(std::uint32_t a_quest, std::uint16_t a_index, std::string a_text, State a_state = State::kShown, bool a_tracked = true)
    {
        return Seen{ .quest = a_quest,
            .name = "Quest " + std::to_string(a_quest),
            .art = "quest-side",
            .tracked = a_tracked,
            .index = a_index,
            .text = std::move(a_text),
            .state = a_state };
    }

    Seen Misc(std::uint32_t a_quest, std::uint16_t a_index, std::string a_text, State a_state = State::kShown)
    {
        Seen seen = Objective(a_quest, a_index, std::move(a_text), a_state);
        seen.misc = true;
        return seen;
    }

    std::vector<std::string> Names(const Reading& a_reading)
    {
        std::vector<std::string> names;
        for (const auto& quest : a_reading.quests) {
            names.push_back(quest.name);
        }
        return names;
    }
}

TEST_CASE("tracked quests with what is left to do, in the game's order; untracked ones and done ones are not drawn", "[tracker]")
{
    Board board;
    const auto reading = board.Update({ Objective(1, 0, "Old and done", State::kDone),
                                          Objective(1, 1, "Meet Malborn"),
                                          Objective(2, 0, "Speak to Nelacar", State::kShown, false),
                                          Objective(3, 0, "Burn the hives"),
                                          Objective(3, 1, "Find the safe"),
                                          Objective(4, 0, "Dormant", State::kOther) },
        0.0, "Miscellaneous");
    REQUIRE(Names(reading) == std::vector<std::string>{ "Quest 1", "Quest 3" });
    REQUIRE(reading.quests[0].objectives == std::vector<Line>{ { 1, "Meet Malborn", State::kShown } });
    REQUIRE(reading.quests[1].objectives.size() == 2);
    REQUIRE(reading.more == 0);
}

TEST_CASE("two quests at most, the Miscellaneous entry last, and how many more", "[tracker]")
{
    Board             board;
    std::vector<Seen> seen{ Misc(90, 2, "Bring Ysolda a tusk") };
    for (std::uint32_t quest = 1; quest <= 7; ++quest) {
        seen.push_back(Objective(quest, 0, "Do it"));
    }
    const auto reading = board.Update(seen, 0.0, "Miscellaneous");
    REQUIRE(Names(reading) == std::vector<std::string>{ "Quest 1", "Quest 2" });
    REQUIRE(reading.more == 6);

    const auto few = board.Update({ Misc(90, 2, "Bring Ysolda a tusk"), Objective(1, 0, "Do it"), Misc(91, 0, "Find a buyer") }, 0.0, "Divers");
    REQUIRE(Names(few) == std::vector<std::string>{ "Quest 1", "Divers" });
    REQUIRE(few.quests[1].id == 0);
    REQUIRE(few.quests[1].art == "quest-misc");
    REQUIRE(few.quests[1].objectives[0].id == ((90LL << 16) | 2));
    REQUIRE(few.quests[1].objectives[1].id == ((91LL << 16) | 0));
}

TEST_CASE("an objective done while drawn stays three seconds with its mark, then goes", "[tracker]")
{
    Board board;
    (void)board.Update({ Objective(1, 0, "Meet Malborn") }, 0.0, "");
    const auto done = board.Update({ Objective(1, 0, "Meet Malborn", State::kDone), Objective(1, 1, "Give him the gear") }, 1.0, "");
    REQUIRE(done.quests[0].objectives ==
            std::vector<Line>{ { 0, "Meet Malborn", State::kDone }, { 1, "Give him the gear", State::kShown } });
    REQUIRE(board.NextChange() == 4.0);

    const auto still = board.Update({ Objective(1, 0, "Meet Malborn", State::kDone), Objective(1, 1, "Give him the gear") }, 3.9, "");
    REQUIRE(still.quests[0].objectives.size() == 2);
    const auto gone = board.Update({ Objective(1, 0, "Meet Malborn", State::kDone), Objective(1, 1, "Give him the gear") }, 4.0, "");
    REQUIRE(gone.quests[0].objectives == std::vector<Line>{ { 1, "Give him the gear", State::kShown } });
    REQUIRE(board.NextChange() == 0.0);
    REQUIRE_FALSE(board.Wants(1, 0));
}

TEST_CASE("a quest completed and no longer tracked keeps its last objective its three seconds; a failed one is marked", "[tracker]")
{
    Board board;
    (void)board.Update({ Objective(1, 0, "Last step"), Objective(2, 0, "Doomed") }, 0.0, "");
    REQUIRE(board.Wants(1, 0));
    const auto after = board.Update({ Objective(1, 0, "Last step", State::kDone, false), Objective(2, 0, "Doomed", State::kFailed) }, 0.5, "");
    REQUIRE(after.quests.size() == 2);
    REQUIRE(after.quests[0].objectives[0].state == State::kDone);
    REQUIRE(after.quests[1].objectives[0].state == State::kFailed);
    REQUIRE(board.Update({ Objective(1, 0, "Last step", State::kDone, false), Objective(2, 0, "Doomed", State::kFailed) }, 3.5, "").quests.empty());
}

TEST_CASE("untracking takes a quest off at once; words that could not be filled are not drawn; repeats count once", "[tracker]")
{
    Board board;
    (void)board.Update({ Objective(1, 0, "Meet Malborn") }, 0.0, "");
    REQUIRE(board.Update({ Objective(1, 0, "Meet Malborn", State::kShown, false) }, 0.1, "").quests.empty());
    REQUIRE(board.Update({ Objective(1, 0, "") }, 0.2, "").quests.empty());
    const auto twice = board.Update({ Objective(1, 0, "Meet Malborn"), Objective(1, 0, "Meet Malborn") }, 0.3, "");
    REQUIRE(twice.quests[0].objectives.size() == 1);
}

TEST_CASE("the message: done, failed, more and still only when they hold; opacity is always sent", "[tracker]")
{
    Reading reading;
    reading.quests.push_back({ 115123, "Diplomatic Immunity", "quest-main", { { 0, "Meet Malborn", State::kDone }, { 1, "Give", State::kShown } } });
    REQUIRE(Text(reading) ==
            R"({"opacity":50,"quests":[{"art":"quest-main","id":115123,"name":"Diplomatic Immunity","objectives":[{"done":true,"id":0,"text":"Meet Malborn"},{"id":1,"text":"Give"}]}]})");
    reading.more = 2;
    reading.still = true;
    reading.opacity = 25;
    reading.quests[0].objectives[1].state = State::kFailed;
    REQUIRE(Text(reading) ==
            R"({"more":2,"opacity":25,"quests":[{"art":"quest-main","id":115123,"name":"Diplomatic Immunity","objectives":[{"done":true,"id":0,"text":"Meet Malborn"},{"failed":true,"id":1,"text":"Give"}]}],"still":true})");
}

TEST_CASE("tracker opacity defaults to 50% and clamps to 0..100", "[tracker]")
{
    REQUIRE(ReadOpacity(Lodestar::Core::Json::object()) == 50);
    REQUIRE(ReadOpacity(Lodestar::Core::Json{ { "opacity", "bad" } }) == 50);
    REQUIRE(ReadOpacity(Lodestar::Core::Json{ { "opacity", -15 } }) == 0);
    REQUIRE(ReadOpacity(Lodestar::Core::Json{ { "opacity", 140 } }) == 100);
    REQUIRE(ReadOpacity(Lodestar::Core::Json{ { "opacity", 74.6 } }) == 75);
}

TEST_CASE("misc objective IDs do not collide for uint16 indices >= 1000 on adjacent quest FormIDs", "[tracker]")
{
    Board      board;
    const auto reading = board.Update({ Misc(90, 1000, "Quest 90 objective 1000"), Misc(91, 0, "Quest 91 objective 0") }, 0.0, "Misc");
    REQUIRE(reading.quests.size() == 1);
    REQUIRE(reading.quests[0].objectives.size() == 2);
    CHECK(reading.quests[0].objectives[0].id != reading.quests[0].objectives[1].id);
}
