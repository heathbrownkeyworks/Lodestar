#include <catch2/catch_test_macros.hpp>

#include <limits>

#include "surfaces/hud/Facts.h"

using namespace Lodestar::HudFacts;

namespace
{
    std::vector<std::string> Texts(const std::vector<Fact>& a_lines)
    {
        std::vector<std::string> texts;
        for (const Fact& line : a_lines) {
            texts.push_back(line.text);
        }
        return texts;
    }
}

TEST_CASE("the window reaches twice as far as the game activates")
{
    CHECK(Reach(180.0f) == 360.0f);
    CHECK(Reach(250.0f) == 500.0f);

    // A setting that is not a length counts as the game's default.
    CHECK(Reach(0.0f) == 360.0f);
    CHECK(Reach(-5.0f) == 360.0f);
    CHECK(Reach(std::numeric_limits<float>::quiet_NaN()) == 360.0f);
    CHECK(Reach(std::numeric_limits<float>::infinity()) == 360.0f);

    CHECK(Within(0.0f, 360.0f));
    CHECK(Within(360.0f, 360.0f));
    CHECK_FALSE(Within(360.5f, 360.0f));
    CHECK_FALSE(Within(-1.0f, 360.0f));
    CHECK_FALSE(Within(std::numeric_limits<float>::quiet_NaN(), 360.0f));
}

TEST_CASE("a lock is named by the levels of the game's lockpicking")
{
    CHECK(LockWord(0) == "Novice");
    CHECK(LockWord(1) == "Apprentice");
    CHECK(LockWord(2) == "Adept");
    CHECK(LockWord(3) == "Expert");
    CHECK(LockWord(4) == "Master");
    CHECK(LockWord(kRequiresKey) == "Requires a key");
    CHECK(LockWord(kUnlocked).empty());
    CHECK(LockWord(9).empty());
}

TEST_CASE("someone: their level and race, how they stand with the player, what they offer")
{
    Seen belethor;
    belethor.kind = Kind::kPerson;
    belethor.name = "Belethor";
    belethor.level = 10;
    belethor.race = "Breton";
    belethor.role = "Citizen";
    belethor.standing = Standing::kFriend;
    belethor.services = { "Merchant" };
    CHECK(Lines(belethor) == std::vector<Fact>{ { "level", "Level 10 · Breton", "" }, { "", "Friend", "friend" }, { "merchant", "Merchant", "" } });

    // A trainer, with more trades than are said, and no standing to speak of.
    Seen eorlund;
    eorlund.kind = Kind::kPerson;
    eorlund.name = "Eorlund Gray-Mane";
    eorlund.level = 30;
    eorlund.race = "Nord";
    eorlund.standing = Standing::kAcquaintance;
    eorlund.services = { "Blacksmith", "Merchant", "Bard" };
    eorlund.trains = "Smithing";
    eorlund.trainsTo = 90;
    CHECK(Texts(Lines(eorlund)) == std::vector<std::string>{ "Level 30 · Nord", "Blacksmith · Merchant", "Trains Smithing up to 90" });

    // A creature named as its race is not named twice; hostility outranks any standing.
    Seen troll;
    troll.kind = Kind::kCreature;
    troll.name = "Frost Troll";
    troll.race = "Frost Troll";
    troll.level = 22;
    troll.hostile = true;
    troll.standing = Standing::kFriend;
    CHECK(Lines(troll) == std::vector<Fact>{ { "level", "Level 22", "" }, { "", "Hostile", "foe" } });

    // A follower: her class, and whether she can die, which is said of a follower alone.
    Seen lydia;
    lydia.kind = Kind::kPerson;
    lydia.name = "Lydia";
    lydia.level = 22;
    lydia.race = "Nord";
    lydia.role = "Warrior";
    lydia.follower = true;
    lydia.essential = true;
    CHECK(Lines(lydia) == std::vector<Fact>{ { "level", "Level 22 · Nord · Warrior", "" }, { "follower", "Follower", "friend" }, { "", "Essential", "mute" } });
    lydia.follower = false;
    CHECK(Texts(Lines(lydia)) == std::vector<std::string>{ "Level 22 · Nord" });

    Seen rival;
    rival.kind = Kind::kPerson;
    rival.name = "Nazeem";
    rival.level = 5;
    rival.standing = Standing::kArchnemesis;
    CHECK(Lines(rival) == std::vector<Fact>{ { "level", "Level 5", "" }, { "", "Enemy", "warn" } });

    // A level the game does not give is never drawn as none.
    Seen nobody;
    nobody.kind = Kind::kCreature;
    CHECK(Texts(Lines(nobody)) == std::vector<std::string>{ "Level 1" });
}

TEST_CASE("a door and a chest: the lock and its level, the key, the owner")
{
    Seen door;
    door.kind = Kind::kDoor;
    door.lock = 3;
    CHECK(Lines(door) == std::vector<Fact>{ { "locked", "Locked · Expert", "warn" } });
    door.haveKey = true;
    CHECK(Texts(Lines(door)) == std::vector<std::string>{ "Locked · Expert", "You have the key" });
    door.lock = kRequiresKey;
    door.haveKey = false;
    CHECK(Texts(Lines(door)) == std::vector<std::string>{ "Locked · Requires a key" });
    door.lock = kUnlocked;
    door.crime = true;
    CHECK(Texts(Lines(door)) == std::vector<std::string>{ "Private" });

    Seen chest;
    chest.kind = Kind::kContainer;
    CHECK(Lines(chest).empty());
    chest.lock = 0;
    chest.crime = true;
    chest.owner = "Belethor";
    CHECK(Lines(chest) == std::vector<Fact>{ { "locked", "Locked · Novice", "warn" }, { "stolen", "Owned by Belethor", "crime" } });
    chest.owner.clear();
    CHECK(Texts(Lines(chest)) == std::vector<std::string>{ "Locked · Novice", "Owned: taking is stealing" });

    // A lock level the game does not know is not drawn.
    chest.lock = 7;
    CHECK(Texts(Lines(chest)) == std::vector<std::string>{ "Owned: taking is stealing" });
}

TEST_CASE("an item, a book, a plant, a station, a bed: what it is and what it gives")
{
    Seen sword;
    sword.kind = Kind::kItem;
    CHECK(Lines(sword).empty());
    sword.enchanted = true;
    sword.crime = true;
    CHECK(Texts(Lines(sword)) == std::vector<std::string>{ "Enchanted", "Owned: taking is stealing" });

    Seen book;
    book.kind = Kind::kBook;
    book.skill = "Smithing";
    CHECK(Lines(book) == std::vector<Fact>{ { "skill-up", "Skill book · Smithing", "good" }, { "new", "Unread", "good" } });
    book.read = true;
    CHECK(Lines(book) == std::vector<Fact>{ { "read", "Read", "mute" } });
    book.crime = true;
    CHECK(Lines(book) == std::vector<Fact>{ { "read", "Read", "mute" }, { "stolen", "Owned", "crime" } });

    Seen tome;
    tome.kind = Kind::kBook;
    tome.spell = "Flames";
    tome.known = true;
    tome.read = true;
    CHECK(Texts(Lines(tome)) == std::vector<std::string>{ "Teaches Flames", "Already known", "Read" });

    Seen flower;
    flower.kind = Kind::kPlant;
    flower.yields = "Blue Mountain Flower";
    CHECK(Lines(flower) == std::vector<Fact>{ { "cat-ingredients", "Yields Blue Mountain Flower", "" } });
    flower.harvested = true;
    CHECK(Texts(Lines(flower)) == std::vector<std::string>{ "Yields Blue Mountain Flower", "Harvested" });

    Seen forge;
    forge.kind = Kind::kStation;
    forge.bench = Bench::kForge;
    CHECK(Lines(forge) == std::vector<Fact>{ { "forge", "Make weapons and armor", "" } });
    for (const Bench bench : { Bench::kSmelter, Bench::kTanningRack, Bench::kCookingPot, Bench::kGrindstone, Bench::kWorkbench,
             Bench::kEnchanter, Bench::kAlchemyLab, Bench::kOther }) {
        CHECK_FALSE(BenchFact(bench).text.empty());
        CHECK_FALSE(BenchFact(bench).art.empty());
    }
    CHECK(BenchFact(Bench::kNone).text.empty());

    Seen bed;
    bed.kind = Kind::kBed;
    bed.crime = true;
    bed.owner = "Hulda";
    CHECK(Texts(Lines(bed)) == std::vector<std::string>{ "Sleep or wait", "Owned by Hulda" });

    Seen lever;
    lever.kind = Kind::kActivator;
    CHECK(Lines(lever).empty());

    Seen corpse;
    corpse.kind = Kind::kCorpse;
    corpse.level = 30;
    CHECK(Lines(corpse) == std::vector<Fact>{ { "", "Dead", "mute" } });

    CHECK(Lines(Seen{}).empty());
}

TEST_CASE("vendor faction check excludes CurrentFollowerFaction and zero-hour ownership factions")
{
    CHECK_FALSE(IsVendorFaction(true, kCurrentFollowerFaction, 0, 24));
    CHECK_FALSE(IsVendorFaction(true, 0x09E1B4, 0, 0));
    CHECK_FALSE(IsVendorFaction(false, 0x05091D, 8, 20));

    CHECK(IsVendorFaction(true, 0x051596, 8, 20));
    CHECK(IsVendorFaction(true, 0x05001234, 0, 24));
    CHECK(IsVendorFaction(true, 0x02000DF3, 0, 24));
}

TEST_CASE("a window has four lines at most")
{
    Seen busy;
    busy.kind = Kind::kPerson;
    busy.name = "Farengar";
    busy.level = 20;
    busy.race = "Nord";
    busy.role = "Mage";
    busy.follower = true;
    busy.essential = true;
    busy.services = { "Court wizard", "Spell vendor" };
    busy.trains = "Destruction";
    busy.trainsTo = 50;
    const auto lines = Lines(busy);
    CHECK(lines.size() == kMostLines);
    CHECK(Texts(lines) == std::vector<std::string>{ "Level 20 · Nord · Mage", "Follower", "Court wizard · Spell vendor", "Trains Destruction up to 50" });
}

TEST_CASE("coin purses and culled harvested flora are hidden after pickup")
{
    CHECK(IsCoinPurseFlora(true, "Small Pouch", "MiscPouch01", "Gold001"));
    CHECK(IsCoinPurseFlora(false, "Coin Purse", "CustomPurse", "LItemGold"));
    CHECK(IsCoinPurseFlora(false, "Bourse", "CoinPurseSmall", "LItemGoldCoinPurseSmall"));
    CHECK(IsCoinPurseFlora(false, "Pouch", "TreasurePouch", "LItemGoldCoinPurseMedium"));
    CHECK_FALSE(IsCoinPurseFlora(false, "Blue Mountain Flower", "TreeFloraMountainFlower01Blue", "FloraMountainFlower01Blue"));

    // Harvested flower with visible stem stays shown.
    CHECK_FALSE(ShouldHideHarvestedFlora(true, true, false));
    // Harvested coin purse is hidden even if a placeholder mesh remains.
    CHECK(ShouldHideHarvestedFlora(true, true, true));
    // Any harvested flora whose 3D mesh is culled/empty is hidden.
    CHECK(ShouldHideHarvestedFlora(true, false, false));
    // Unharvested coin purse stays shown.
    CHECK_FALSE(ShouldHideHarvestedFlora(false, true, true));
    CHECK_FALSE(ShouldHideHarvestedFlora(false, false, true));
}
