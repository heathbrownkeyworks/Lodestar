#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <nlohmann/json.hpp>
#include <vector>

#include "surfaces/hud/FollowerRules.h"

using namespace Lodestar::FollowerRules;

namespace
{
    Member Follower(std::uint32_t a_form, const char* a_name, bool a_nearby = true)
    {
        Member member;
        member.form = a_form;
        member.name = a_name;
        member.file = std::string("Lodestar/portraits/") + a_name + ".png";
        member.nearby = a_nearby;
        member.health = 42;
        member.healthMax = 100;
        member.magicka = 85;
        member.magickaMax = 100;
        return member;
    }

    nlohmann::json Parse(const std::string& a_text) { return nlohmann::json::parse(a_text); }
}

TEST_CASE("a ring share is a fraction in two places")
{
    CHECK(Share(42, 100) == 0.42);
    CHECK(Share(0.2f, 100) == 0.01);  // a sliver is never drawn as empty
    CHECK(Share(0, 100) == 0);
    CHECK(Share(150, 100) == 1);
    CHECK(Share(5, 0) == 0);
    CHECK(Share(std::numeric_limits<float>::quiet_NaN(), 100) == 0);
}

TEST_CASE("nobody drawn sends nothing")
{
    CHECK(Message({}, false).empty());

    std::vector<Member> onlyPlayer{ Follower(kPlayer, "Player") };
    CHECK(Message(onlyPlayer, true).empty());
}

TEST_CASE("the player is left out and the first twenty followers are kept in order")
{
    std::vector<Member> party{ Follower(kPlayer, "Player") };
    for (std::uint32_t i = 0; i < 24; ++i) {
        party.push_back(Follower(4100 + i, "Kelsa"));
    }

    const auto json = Parse(Message(party, false));
    const auto& members = json["members"];
    REQUIRE(members.size() == kMost);
    for (std::size_t i = 0; i < kMost; ++i) {
        CHECK(members[i]["id"] == 4100 + i);
    }
    CHECK(json["style"] == "chalkline");  // > 6 followers auto-switches Frost Aperture to Chalkline
    CHECK(members[0]["name"] == "Kelsa");
    CHECK(members[0]["file"] == "Lodestar/portraits/Kelsa.png");
    CHECK(members[0]["near"] == true);
    CHECK(members[0]["hp"] == 0.42);
    CHECK(members[0]["mp"] == 0.85);
    CHECK(members[0]["beast"] == false);
}

TEST_CASE("an away member carries no health or magicka")
{
    std::vector<Member> party{ Follower(4100, "Kelsa", false) };
    const auto json = Parse(Message(party, false));
    const auto& member = json["members"][0];
    CHECK(member["near"] == false);
    CHECK_FALSE(member.contains("hp"));
    CHECK_FALSE(member.contains("mp"));
}

TEST_CASE("a name with quotes and brackets survives the round trip")
{
    const std::string name = "J'zargo \"the\" <S\xC3\xA9rana>";
    std::vector<Member> party{ Follower(4100, "x") };
    party[0].name = name;
    CHECK(Parse(Message(party, false))["members"][0]["name"] == name);
}

TEST_CASE("still is sent only when true")
{
    std::vector<Member> party{ Follower(4100, "Kelsa") };
    CHECK(Parse(Message(party, true))["still"] == true);
    CHECK_FALSE(Parse(Message(party, false)).contains("still"));
}

TEST_CASE("the party message names each member's race")
{
    auto kelsa = Follower(0x1000, "Kelsa");
    kelsa.raceId = "BretonRace";
    std::vector<Member> party{ kelsa };
    CHECK(Parse(Message(party, false))["members"][0]["raceId"] == "BretonRace");
}

TEST_CASE("the party message marks the one the player is talking with, and only them")
{
    auto kelsa = Follower(0x1000, "Kelsa");
    auto lydia = Follower(0x1001, "Lydia");
    lydia.talking = true;
    std::vector<Member> party{ kelsa, lydia };
    const auto message = Parse(Message(party, false));
    CHECK_FALSE(message["members"][0].contains("talking"));
    CHECK(message["members"][1]["talking"] == true);
}

TEST_CASE("the frame shows where the game's health bar does, and in a conversation too")
{
    CHECK(Shown(""));
    CHECK(Shown("All"));
    CHECK(Shown("StealthMode"));
    CHECK(Shown("DialogueMode"));
    CHECK_FALSE(Shown("TweenMode"));
    CHECK_FALSE(Shown("BookMode"));
}

TEST_CASE("follower frame style defaults to frost, accepts chalkline, and auto-switches above six")
{
    CHECK(Style("frost") == "frost");
    CHECK(Style("chalkline") == "chalkline");
    CHECK(Style("") == "frost");
    CHECK(Style("unknown") == "frost");

    CHECK(EffectiveStyle("frost", 6) == "frost");
    CHECK(EffectiveStyle("frost", 7) == "chalkline");
    CHECK(EffectiveStyle("chalkline", 2) == "chalkline");

    std::vector<Member> six;
    for (std::uint32_t i = 0; i < 6; ++i) {
        six.push_back(Follower(4100 + i, "Kelsa"));
    }
    CHECK(Parse(Message(six, false))["style"] == "frost");
    CHECK(Parse(Message(six, false, "chalkline"))["style"] == "chalkline");
    CHECK(Parse(Message(six, false, "other"))["style"] == "frost");

    six.push_back(Follower(4106, "Lydia"));
    CHECK(Parse(Message(six, false, "frost"))["style"] == "chalkline");
}
