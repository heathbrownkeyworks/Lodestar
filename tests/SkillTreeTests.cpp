#include <catch2/catch_test_macros.hpp>

#include <set>

#include "surfaces/skills/Tree.h"

using namespace Lodestar::Skills;

namespace
{
    // The foot of the smithing tree as the page's fixture has it: Steel (0) first, Elven (1) and Dwarven (2)
    // from it, and Dragon (5) from either Glass (3) or Daedric (4) at the top.
    std::vector<Node> Smithing()
    {
        std::vector<Node> tree{
            { 0, {}, { { true, true } } },
            { 1, { 0 }, { { false, true } } },
            { 2, { 0 }, { { true, true } } },
            { 3, { 1 }, { { false, false } } },
            { 4, { 2 }, { { true, true } } },
            { 5, { 3, 4 }, { { false, true } } },
        };
        Link(tree);
        return tree;
    }
}

TEST_CASE("the eighteen skills are each there once, by name and by actor value")
{
    std::set<int>              values;
    std::set<std::string_view> ids;
    for (const auto& skill : kSkills) {
        values.insert(skill.value);
        ids.insert(skill.id);
        CHECK((skill.group == "combat" || skill.group == "magic" || skill.group == "stealth"));
        CHECK(skill.id.find('|') == std::string_view::npos);
    }
    CHECK(values.size() == 18);
    CHECK(ids.size() == 18);
    CHECK(*values.begin() == kFirstSkill);
    CHECK(*values.rbegin() == kFirstSkill + 17);

    REQUIRE(SkillOf("OneHanded"));
    CHECK(SkillOf("OneHanded")->value == 6);
    REQUIRE(SkillOf(8));
    CHECK(SkillOf(8)->id == "Marksman");
    CHECK(SkillOf(17)->id == "Speechcraft");
    CHECK(SkillOf(23)->group == "magic");
    CHECK(SkillOf("VampirePerks") == nullptr);
    CHECK(SkillOf("") == nullptr);
    CHECK(SkillOf(-1) == nullptr);
    CHECK(SkillOf(24) == nullptr);
}

TEST_CASE("the page's messages are read by their parts")
{
    CHECK(Parse("skills").what == Asked::What::kSkills);
    CHECK(Parse("levelup").what == Asked::What::kLevelUp);

    const auto select = Parse("select|Marksman");
    CHECK(select.what == Asked::What::kSelect);
    CHECK(select.id == "Marksman");

    const auto take = Parse("take|OneHanded|12");
    CHECK(take.what == Asked::What::kTake);
    CHECK(take.id == "OneHanded");
    CHECK(take.node == 12);

    const auto legendary = Parse("legendary|Smithing");
    CHECK(legendary.what == Asked::What::kLegendary);
    CHECK(legendary.id == "Smithing");
}

TEST_CASE("a message with a part too many or too few, or a node that is no number, is nothing")
{
    for (const char* message : { "", "skills|", "skills|1", "levelup|now", "select", "select|Block|2", "take", "take|Block", "take|Block|",
             "take|Block|x", "take|Block|3x", "take|Block|-1", "take|Block|1.5", "take|Block|3|4", "take|Block|3|4|5", "legendary",
             "legendary|Block|1", "close", "painted|3", "Skills" }) {
        INFO(message);
        CHECK(Parse(message).what == Asked::What::kNothing);
    }
}

TEST_CASE("a node keeps only the parents that are nodes of the tree, each once, and never itself")
{
    // The game's first node (here 9) has no perk and is not in the tree: every first perk names it.
    std::vector<Node> tree{
        { 0, { 9 }, {} },
        { 1, { 0, 0, 1, 9 }, {} },
        { 2, { 1, 0, 7 }, {} },
    };
    Link(tree);
    CHECK(tree[0].parents.empty());
    CHECK(tree[1].parents == std::vector<std::uint32_t>{ 0 });
    CHECK(tree[2].parents == std::vector<std::uint32_t>{ 1, 0 });
}

TEST_CASE("the way to a perk is open when it hangs from none, or one it hangs from is taken")
{
    const auto tree = Smithing();
    CHECK(Open(tree[0], tree));
    CHECK(Open(tree[1], tree));
    CHECK(Open(tree[2], tree));
    CHECK_FALSE(Open(tree[3], tree));  // Elven is not taken
    CHECK(Open(tree[4], tree));
    CHECK(Open(tree[5], tree));  // Daedric is taken, Glass is not: one is enough
}

TEST_CASE("a perk with several ranks opens the way from its first rank on")
{
    std::vector<Node> tree{
        { 0, {}, { { true, true }, { false, true }, { false, false } } },
        { 1, { 0 }, { { false, true } } },
    };
    Link(tree);
    CHECK(Open(tree[1], tree));
    tree[0].ranks[0].taken = false;
    CHECK_FALSE(Open(tree[1], tree));
}

TEST_CASE("the next rank is the first the player does not have")
{
    CHECK(NextRank({ 0, {}, { { true, true }, { true, true }, { false, true }, { false, false } } }) == 2);
    CHECK(NextRank({ 0, {}, { { false, true } } }) == 0);
    CHECK(NextRank({ 0, {}, { { true, true } } }) == -1);
    CHECK(NextRank({ 0, {}, {} }) == -1);
}

TEST_CASE("a perk can be taken with a point to spend, the way open and its conditions met")
{
    const auto tree = Smithing();
    CHECK(CanTake(tree, 1, 1) == Taking::kCan);
    CHECK(CanTake(tree, 5, 3) == Taking::kCan);
    CHECK(CanTake(tree, 1, 0) == Taking::kNoPoint);
    CHECK(CanTake(tree, 1, -1) == Taking::kNoPoint);
    CHECK(CanTake(tree, 0, 1) == Taking::kNoRank);
    CHECK(CanTake(tree, 3, 1) == Taking::kShut);
    CHECK(CanTake(tree, 42, 1) == Taking::kNoNode);
    CHECK(CanTake({}, 0, 1) == Taking::kNoNode);
}

TEST_CASE("a perk whose way is open is still not taken while its conditions fail")
{
    std::vector<Node> tree{
        { 0, {}, { { true, true }, { false, false } } },
        { 1, { 0 }, { { false, false } } },
    };
    Link(tree);
    CHECK(CanTake(tree, 0, 2) == Taking::kUnmet);
    CHECK(CanTake(tree, 1, 2) == Taking::kUnmet);
    tree[0].ranks[1].met = true;
    CHECK(CanTake(tree, 0, 2) == Taking::kCan);
}

TEST_CASE("every refusal has its words for the log")
{
    for (const auto taking : { Taking::kCan, Taking::kNoPoint, Taking::kNoNode, Taking::kNoRank, Taking::kShut, Taking::kUnmet }) {
        CHECK_FALSE(Why(taking).empty());
    }
}

TEST_CASE("the ranks of a tree are counted, taken and all")
{
    const auto smithing = Counted(Smithing());
    CHECK(smithing.taken == 3);
    CHECK(smithing.of == 6);

    const std::vector<Node> ranked{ { 0, {}, { { true, true }, { true, true }, { false, true } } }, { 1, { 0 }, {} } };
    CHECK(Counted(ranked).taken == 2);
    CHECK(Counted(ranked).of == 3);
    CHECK(Counted({}).of == 0);
}

TEST_CASE("the skill level a perk asks for is the highest its conditions name")
{
    CHECK(LevelAsked({}) == 0);
    CHECK(LevelAsked(std::vector<LevelCheck>{ { true, 20.0f } }) == 20);
    CHECK(LevelAsked(std::vector<LevelCheck>{ { true, 20.0f }, { true, 60.0f }, { true, 40.0f } }) == 60);
    // "More than 49" is 50; "at least 49.5" is 50.
    CHECK(LevelAsked(std::vector<LevelCheck>{ { false, 49.0f } }) == 50);
    CHECK(LevelAsked(std::vector<LevelCheck>{ { true, 49.5f } }) == 50);
    // What is no level is left out.
    CHECK(LevelAsked(std::vector<LevelCheck>{ { true, 0.0f }, { true, -5.0f }, { true, std::nanf("") }, { true, 1e9f } }) == 0);
}

TEST_CASE("a part of a level is within 0 and 1 whatever the game keeps")
{
    CHECK(Part(50.0f, 200.0f) == 0.25f);
    CHECK(Part(0.0f, 200.0f) == 0.0f);
    CHECK(Part(300.0f, 200.0f) == 1.0f);
    CHECK(Part(-3.0f, 200.0f) == 0.0f);
    CHECK(Part(5.0f, 0.0f) == 0.0f);
    CHECK(Part(5.0f, -1.0f) == 0.0f);
    CHECK(Part(std::nanf(""), 10.0f) == 0.0f);
}

TEST_CASE("a level is the whole part of what the game keeps")
{
    CHECK(Whole(54.0f) == 54);
    CHECK(Whole(54.97f) == 54);
    CHECK(Whole(0.0f) == 0);
    CHECK(Whole(-2.5f) == -3);
    CHECK(Whole(std::nanf("")) == 0);
}
