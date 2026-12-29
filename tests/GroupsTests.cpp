#include <catch2/catch_test_macros.hpp>

#include "surfaces/favorites/Groups.h"

using Lodestar::Favorites::GroupOptions;
using Lodestar::Favorites::Groups;
using Lodestar::Favorites::ItemKey;
using Lodestar::Favorites::NameHash;

TEST_CASE("a favorite goes into a group, and out of it the second time")
{
    Groups        groups;
    const ItemKey sword{ 0x12EB7, NameHash("Iron Sword") };

    CHECK(groups.Toggle(2, sword) == Groups::Change::kAdded);
    CHECK(groups.Items(2) == std::vector{ sword });
    CHECK(groups.Of(sword) == std::vector<std::size_t>{ 2 });

    CHECK(groups.Toggle(2, sword) == Groups::Change::kRemoved);
    CHECK(groups.Items(2).empty());
    CHECK(groups.Of(sword).empty());
}

TEST_CASE("a favorite can be in several groups, and two of one kind with different names are two favorites")
{
    Groups        groups;
    const ItemKey plain{ 0x12EB7, NameHash("Iron Sword") };
    const ItemKey fine{ 0x12EB7, NameHash("Iron Sword (Fine)") };
    REQUIRE_FALSE(plain == fine);

    groups.Toggle(0, plain);
    groups.Toggle(5, plain);
    groups.Toggle(5, fine);

    CHECK(groups.Of(plain) == std::vector<std::size_t>{ 0, 5 });
    CHECK(groups.Of(fine) == std::vector<std::size_t>{ 5 });
    CHECK(groups.Items(5) == std::vector{ plain, fine });
}

TEST_CASE("a group takes so many favorites and no more")
{
    Groups groups;
    for (std::uint32_t i = 0; i < Groups::kMost; ++i) {
        REQUIRE(groups.Toggle(0, { 0x100 + i, 0 }) == Groups::Change::kAdded);
    }

    CHECK(groups.Toggle(0, { 0x999, 0 }) == Groups::Change::kFull);
    CHECK(groups.Items(0).size() == Groups::kMost);
    // One that is in still comes out.
    CHECK(groups.Toggle(0, { 0x100, 0 }) == Groups::Change::kRemoved);
}

TEST_CASE("there are eight groups")
{
    Groups groups;
    CHECK(groups.Toggle(Groups::kGroups, { 0x100, 0 }) == Groups::Change::kNone);
    CHECK(groups.Items(Groups::kGroups).empty());
    CHECK(groups.Toggle(Groups::kGroups - 1, { 0x100, 0 }) == Groups::Change::kAdded);
}

TEST_CASE("a group as a save had it: one favorite twice is kept once, and too many are cut")
{
    Groups               groups;
    std::vector<ItemKey> saved{ { 0x100, 1 }, { 0x200, 0 }, { 0x100, 1 } };
    groups.Set(3, saved);
    CHECK(groups.Items(3) == std::vector<ItemKey>{ { 0x100, 1 }, { 0x200, 0 } });

    saved.clear();
    for (std::uint32_t i = 0; i < Groups::kMost + 10; ++i) {
        saved.push_back({ 0x100 + i, 0 });
    }
    groups.Set(3, saved);
    CHECK(groups.Items(3).size() == Groups::kMost);

    groups.Clear();
    CHECK(groups.Items(3).empty());
}

TEST_CASE("a group's hands are favorites of the group, and one taken out is a hand no more")
{
    Groups        groups;
    const ItemKey sword{ 0x100, 1 };
    const ItemKey spell{ 0x200, 0 };
    const ItemKey stranger{ 0x300, 0 };
    groups.Toggle(1, sword);
    groups.Toggle(1, spell);

    groups.SetOptions(1, { .unequipArmor = true, .mainHand = sword, .offHand = stranger });
    CHECK(groups.Options(1) == GroupOptions{ .unequipArmor = true, .mainHand = sword });

    groups.SetOptions(1, { .unequipHands = true, .mainHand = sword, .offHand = spell });
    groups.Toggle(1, sword);
    CHECK(groups.Options(1) == GroupOptions{ .unequipHands = true, .offHand = spell });

    // Another group's are its own, and there is none past the eighth.
    CHECK(groups.Options(2) == GroupOptions{});
    groups.SetOptions(Groups::kGroups, { .unequipArmor = true });
    CHECK(groups.Options(Groups::kGroups) == GroupOptions{});

    groups.Clear();
    CHECK(groups.Options(1) == GroupOptions{});
}

TEST_CASE("a name's number never changes, since saves hold it")
{
    CHECK(NameHash("") == 2166136261u);
    CHECK(NameHash("a") == 0xE40C292Cu);
    CHECK(NameHash("Iron Sword") != NameHash("Iron Sword (Fine)"));
}

TEST_CASE("rebinding a tempered item updates groups and hand bindings without duplicates")
{
    Groups        groups;
    const ItemKey plain{ 0x12EB7, NameHash("Iron Sword") };
    const ItemKey fine{ 0x12EB7, NameHash("Iron Sword (Fine)") };
    groups.Toggle(0, plain);
    groups.Toggle(1, plain);
    groups.Toggle(1, fine);
    groups.SetOptions(0, { .mainHand = plain });

    CHECK(groups.Rebind(plain, fine));
    CHECK(groups.Items(0) == std::vector{ fine });
    CHECK(groups.Items(1) == std::vector{ fine });
    CHECK(groups.Options(0).mainHand == fine);
    CHECK_FALSE(groups.Rebind(plain, fine));
}
