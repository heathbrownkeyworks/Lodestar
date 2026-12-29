#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <set>

#include "surfaces/hub/CharacterModel.h"

using namespace Lodestar::Hub;

namespace
{
    // A game in which the listed stages of each quest are done.
    StageDone Done(std::map<std::uint32_t, std::vector<std::uint16_t>> a_done)
    {
        return [done = std::move(a_done)](const QuestStages& a_quest) {
            const auto it = done.find(a_quest.quest);
            return it != done.end() && AnyStageDone(it->second, a_quest.stages);
        };
    }

    const GuildRule& GuildById(std::string_view a_id)
    {
        for (const auto& guild : Guilds()) {
            if (guild.id == a_id) {
                return guild;
            }
        }
        FAIL("no guild " << a_id);
        return Guilds().front();
    }

    const ThaneRule& ThaneById(std::string_view a_id)
    {
        for (const auto& thane : Thanes()) {
            if (thane.id == a_id) {
                return thane;
            }
        }
        FAIL("no hold " << a_id);
        return Thanes().front();
    }

    const ChampionRule& ChampionById(std::string_view a_id)
    {
        for (const auto& champion : Champions()) {
            if (champion.id == a_id) {
                return champion;
            }
        }
        FAIL("no prince " << a_id);
        return Champions().front();
    }
}

TEST_CASE("a stage is done when the first bit of its flags is set, and one wanted stage done is enough")
{
    CHECK(StageFlagsDone(1));
    CHECK(StageFlagsDone(5));
    CHECK_FALSE(StageFlagsDone(0));
    CHECK_FALSE(StageFlagsDone(4));

    const std::vector<std::uint16_t> done{ 10, 200 };
    CHECK(AnyStageDone(done, std::vector<std::uint16_t>{ 200, 255 }));
    CHECK_FALSE(AnyStageDone(done, std::vector<std::uint16_t>{ 255 }));
    CHECK_FALSE(AnyStageDone({}, std::vector<std::uint16_t>{ 200 }));
}

TEST_CASE("the guilds are the mod's twelve, in its order, with the contract's ids")
{
    const std::vector<std::string_view> ids{ "companions", "dark-brotherhood", "college", "orc-friend", "thieves-guild",
        "imperial-legion", "stormcloaks", "greybeards", "volkihar", "dawnguard", "telvanni", "bards-college" };
    REQUIRE(Guilds().size() == ids.size());
    for (std::size_t i = 0; i < ids.size(); ++i) {
        CHECK(Guilds()[i].id == ids[i]);
        CHECK_FALSE(Guilds()[i].name.empty());
    }
    CHECK(GuildById("volkihar").plugin == "Dawnguard.esm");
    CHECK(GuildById("telvanni").plugin == "Dragonborn.esm");
    CHECK(GuildById("bards-college").faction == 0);
}

TEST_CASE("a guild with no titles of its own keeps the faction's title for the player's rank")
{
    CHECK(GuildRank(GuildById("companions"), "Harbinger", Done({})) == "Harbinger");
    CHECK(GuildRank(GuildById("thieves-guild"), "", Done({})) == "");
    CHECK(RankTitle("Blood-Kin", "Blood-Sister", true) == "Blood-Sister");
    CHECK(RankTitle("Blood-Kin", "", true) == "Blood-Kin");
    CHECK(RankTitle("Blood-Kin", "Blood-Sister", false) == "Blood-Kin");
}

TEST_CASE("a title with no quests is given to every member, over the faction's own")
{
    CHECK(GuildRank(GuildById("greybeards"), "Initiate", Done({})) == "Ysmir");
    CHECK(GuildRank(GuildById("dark-brotherhood"), "", Done({})) == "Assassin");
    CHECK(GuildRank(GuildById("dark-brotherhood"), "", Done({ { 0x01EA59, { 255 } } })) == "Listener");
}

TEST_CASE("the Legion's titles climb while each one's quests are all done, and stop at the first that is not")
{
    const auto& legion = GuildById("imperial-legion");
    CHECK(GuildRank(legion, "", Done({})) == "");
    CHECK(GuildRank(legion, "", Done({ { 0x0D517A, { 200 } } })) == "Auxiliary");
    CHECK(GuildRank(legion, "", Done({ { 0x0D517A, { 200 } }, { 0x096E71, { 9000 } } })) == "Quaestor");

    // Praefect wants both of its quests.
    CHECK(GuildRank(legion, "", Done({ { 0x0D517A, { 200 } }, { 0x096E71, { 9999 } }, { 0x03BCC4, { 200 } } })) == "Quaestor");
    CHECK(GuildRank(legion, "", Done({ { 0x0D517A, { 200 } }, { 0x096E71, { 9999 } }, { 0x03BCC4, { 200 } }, { 0x083042, { 9000 } } })) ==
          "Praefect");

    // The last quest done alone gives nothing: the climb stops at the first title not reached.
    CHECK(GuildRank(legion, "", Done({ { 0x035A23, { 255 } } })) == "");

    const auto all = Done({ { 0x0D517A, { 200 } }, { 0x096E71, { 9000 } }, { 0x03BCC4, { 255 } }, { 0x083042, { 9999 } },
        { 0x0504F0, { 200 } }, { 0x035A23, { 200 } } });
    CHECK(GuildRank(legion, "", all) == "Legate");
}

TEST_CASE("the Stormcloaks' last title is Stormblade")
{
    const auto all = Done({ { 0x0E2D29, { 200 } }, { 0x096E71, { 9000 } }, { 0x035A23, { 200 } }, { 0x0504F0, { 200 } },
        { 0x083042, { 9000 } }, { 0x03BCC4, { 200 } } });
    CHECK(GuildRank(GuildById("stormcloaks"), "", all) == "Stormblade");
}

TEST_CASE("the Bards College is joined only once its title is reached")
{
    CHECK(GuildRank(GuildById("bards-college"), "", Done({})) == "");
    CHECK(GuildRank(GuildById("bards-college"), "", Done({ { 0x053511, { 300 } } })) == "Bard");
}

TEST_CASE("the nine holds are in the contract's order, Solstheim left out")
{
    const std::vector<std::string_view> ids{ "eastmarch", "falkreath", "haafingar", "hjaalmarch", "pale", "reach", "rift", "whiterun",
        "winterhold" };
    REQUIRE(Thanes().size() == ids.size());
    for (std::size_t i = 0; i < ids.size(); ++i) {
        CHECK(Thanes()[i].id == ids[i]);
    }
    CHECK(ThaneById("pale").hold == "The Pale");
    CHECK(ThaneById("pale").city == "Dawnstar");
}

TEST_CASE("a thane title wants its quest's stage and every quest before it, or the bypass")
{
    CHECK(ThaneEarned(ThaneById("falkreath"), Done({ { 0x0A34DE, { 25 } } })));
    CHECK_FALSE(ThaneEarned(ThaneById("falkreath"), Done({ { 0x0A34DE, { 20 } } })));
    CHECK(ThaneEarned(ThaneById("rift"), Done({ { 0x065BDF, { 20 } } })));

    // Eastmarch wants both of its quests before.
    CHECK_FALSE(ThaneEarned(ThaneById("eastmarch"), Done({ { 0x0A2CA6, { 25 } } })));
    CHECK_FALSE(ThaneEarned(ThaneById("eastmarch"), Done({ { 0x0A2CA6, { 25 } }, { 0x035A23, { 200 } } })));
    CHECK(ThaneEarned(ThaneById("eastmarch"), Done({ { 0x0A2CA6, { 25 } }, { 0x035A23, { 200 } }, { 0x096E71, { 9999 } } })));

    // Whiterun: its quest and the one before, or Dragon Rising's stage 160 alone.
    CHECK_FALSE(ThaneEarned(ThaneById("whiterun"), Done({ { 0x0A2C9E, { 25 } } })));
    CHECK(ThaneEarned(ThaneById("whiterun"), Done({ { 0x0A2C9E, { 25 } }, { 0x096E71, { 9000 } } })));
    CHECK(ThaneEarned(ThaneById("whiterun"), Done({ { 0x02610C, { 160 } } })));
}

TEST_CASE("the sixteen princes are alphabetical, and one is earned by a favour stage or an alternate one")
{
    REQUIRE(Champions().size() == 16);
    std::set<std::string_view> ids;
    for (std::size_t i = 0; i < Champions().size(); ++i) {
        ids.insert(Champions()[i].id);
        if (i > 0) {
            CHECK(Champions()[i - 1].name < Champions()[i].name);
        }
    }
    CHECK(ids.size() == 16);

    const auto& namira = ChampionById("namira");
    CHECK(ChampionEarned(namira, Done({ { 0x02C358, { 600 } } })));
    CHECK(ChampionEarned(namira, Done({ { 0x02C358, { 250 } } })));
    CHECK_FALSE(ChampionEarned(namira, Done({ { 0x02C358, { 200 } } })));

    const auto& meridia = ChampionById("meridia");
    CHECK(meridia.alternate.empty());
    CHECK(ChampionEarned(meridia, Done({ { 0x04E4E1, { 500 } } })));
    CHECK_FALSE(ChampionEarned(meridia, Done({})));
}

TEST_CASE("the eighteen skills have the game's groups and their actor values")
{
    const auto skills = Skills();
    REQUIRE(skills.size() == 18);
    std::set<int> values, modifiers, indices;
    std::map<std::string_view, int> groups;
    for (const auto& skill : skills) {
        values.insert(skill.value);
        modifiers.insert(skill.modifier);
        indices.insert(skill.index);
        ++groups[skill.group];
        // Each skill's place among the player's skills is its actor value less 6, its modifier its value plus 90.
        CHECK(skill.index == skill.value - 6);
        CHECK(skill.modifier == skill.value + 90);
    }
    CHECK(values.size() == 18);
    CHECK(*values.begin() == 6);
    CHECK(*values.rbegin() == 23);
    CHECK(indices.size() == 18);
    CHECK(groups["warrior"] == 6);
    CHECK(groups["thief"] == 6);
    CHECK(groups["mage"] == 6);
    CHECK(skills[2].id == "archery");
    CHECK(skills[2].group == "warrior");
    CHECK(skills[6].id == "light-armor");
    CHECK(skills[6].group == "thief");
}

TEST_CASE("the resistances are the contract's six, disease capped at 100")
{
    const auto resists = Resists();
    REQUIRE(resists.size() == 6);
    CHECK(resists[0].id == "fire");
    CHECK(resists[1].id == "frost");
    CHECK(resists[2].id == "shock");
    CHECK(resists[3].id == "poison");
    CHECK(resists[4].id == "magic");
    CHECK(resists[5].id == "disease");
    CHECK(resists[4].playerCap);
    CHECK_FALSE(resists[5].playerCap);
}

TEST_CASE("the sums")
{
    // Vanilla: fArmorScalingFactor 0.12, fArmorBaseFactor 0.03.
    CHECK(ArmorDamageResist(500, 4, 0.12, 0.03) == Catch::Approx(72.0));
    CHECK(ArmorDamageResist(0, 0, 0.12, 0.03) == Catch::Approx(0.0));

    CHECK(RegenPercent(0.7, 100) == Catch::Approx(0.7));
    CHECK(RegenPercent(3, 150) == Catch::Approx(4.5));

    CHECK(WeaponSpeed(0.75, 0) == Catch::Approx(0.75));
    CHECK(WeaponSpeed(0.75, 1.2) == Catch::Approx(0.9));

    CHECK(Part(50, 200) == Catch::Approx(0.25));
    CHECK(Part(300, 200) == Catch::Approx(1.0));
    CHECK(Part(5, 0) == 0.0);
}

TEST_CASE("weapon kinds follow the game's weapon types, a warhammer by its keyword")
{
    CHECK(WeaponKind(1, false) == "sword");
    CHECK(WeaponKind(2, false) == "dagger");
    CHECK(WeaponKind(3, false) == "war-axe");
    CHECK(WeaponKind(4, false) == "mace");
    CHECK(WeaponKind(5, false) == "greatsword");
    CHECK(WeaponKind(6, false) == "battleaxe");
    CHECK(WeaponKind(6, true) == "warhammer");
    CHECK(WeaponKind(7, false) == "bow");
    CHECK(WeaponKind(8, false) == "staff");
    CHECK(WeaponKind(9, false) == "crossbow");
    CHECK(WeaponKind(0, false) == "unarmed");
    CHECK(WeaponKind(12, false) == "");

    CHECK(TwoHanded(5));
    CHECK(TwoHanded(7));
    CHECK(TwoHanded(9));
    CHECK_FALSE(TwoHanded(8));
    CHECK_FALSE(TwoHanded(1));
}

TEST_CASE("the answer has the contract's shape")
{
    Sheet sheet;
    sheet.name = "Lana";
    sheet.race = "Wood Elf";
    sheet.raceId = "WoodElfRace";
    sheet.female = true;
    sheet.level = 63;
    sheet.xp = 258.5;
    sheet.xpNeeded = 1650;
    sheet.perks = 12;
    sheet.dragonSouls = 37;
    sheet.trainingsUsed = 2;
    sheet.trainingsMax = 5;
    sheet.vitals = { { "health", 398, 415, 415, 1.5 } };
    sheet.carried = 132;
    sheet.capacity = 684;
    sheet.speed = 120;
    sheet.damageResist = 85;
    sheet.damageResistCap = 80;
    sheet.resists = { { "fire", 83, 85 } };
    sheet.hands = { { "right", "Daedric Bow", "bow", 190, 0.75, 0.5, 0.25 } };
    sheet.skills = { { "archery", "Archery", "warrior", 100, 90, 0.5, 1, 20 } };
    sheet.guilds = { { "thieves-guild", "Thieves Guild", "Guild Master" } };
    sheet.thanes = { { "whiterun", "Whiterun Hold", "Whiterun", true } };
    sheet.champions = { { "azura", "Azura", true } };

    const auto json = ToJson(sheet);
    CHECK(json["sex"] == "female");
    CHECK(json["beast"] == "");
    CHECK(json["trainings"] == Json::parse(R"({"used":2,"max":5})"));
    CHECK(json["vitals"][0] == Json::parse(R"({"id":"health","value":398.0,"max":415.0,"base":415.0,"rate":1.5})"));
    CHECK(json["burden"] == Json::parse(R"({"carried":132.0,"capacity":684.0})"));
    CHECK(json["movement"].contains("shoutRecovery"));
    CHECK(json["defence"]["damageResist"] == Json::parse(R"({"value":85.0,"cap":80.0})"));
    CHECK(json["defence"]["resists"][0]["cap"] == 85.0);
    CHECK(json["offence"]["hands"][0] ==
          Json::parse(R"({"hand":"right","name":"Daedric Bow","kind":"bow","damage":190.0,"speed":0.75,"reach":0.5,"stagger":0.25})"));
    CHECK(json["offence"]["arrow"].is_null());
    CHECK(json["skills"][0] ==
          Json::parse(R"({"id":"archery","name":"Archery","group":"warrior","level":100.0,"base":90.0,"progress":0.5,"legendary":1,"mod":20.0})"));
    CHECK(json["factions"]["guilds"][0]["rank"] == "Guild Master");
    CHECK(json["factions"]["thanes"][0]["earned"] == true);
    CHECK(json["factions"]["champions"][0]["id"] == "azura");

    sheet.arrow = Arrow{ "Daedric Arrow", 24 };
    CHECK(ToJson(sheet)["offence"]["arrow"] == Json::parse(R"({"name":"Daedric Arrow","damage":24.0})"));

    sheet.sleepToLevelUp = true;
    sheet.effects = { { "Hungry", "food-meat", true }, { "Well Rested", "buff", false } };
    const auto withSurvival = ToJson(sheet);
    CHECK(withSurvival["sleepToLevelUp"] == true);
    CHECK(withSurvival["effects"].size() == 2);
    CHECK(withSurvival["effects"][0] == Json::parse(R"({"name":"Hungry","art":"food-meat","harm":true})"));
}

TEST_CASE("a follower's sheet has their form, portrait and spells, and nothing that is the player's alone")
{
    Sheet sheet;
    sheet.follower = true;
    sheet.form = 0xA2C94;
    sheet.file = "Lodestar/portraits/lydia-0011.png";
    sheet.name = "Lydia";
    sheet.level = 14;
    sheet.xp = 10;
    sheet.perks = 3;
    sheet.vitals = { { "health", 200, 200, 200, 0.7 } };
    sheet.skills = { { "one-handed", "One-Handed", "warrior", 40, 40, 0.5, 1, 0 } };
    sheet.guilds = { { "companions", "The Companions", "" } };
    sheet.thanes = { { "whiterun", "Whiterun Hold", "Whiterun", true } };
    sheet.spells = { { "Flames", "destruction", "novice", 14, true }, { "Battle Cry", "power", "", 0, false } };

    const auto json = ToJson(sheet);
    CHECK(json["follower"] == true);
    CHECK(json["form"] == 0xA2C94);
    CHECK(json["file"] == "Lodestar/portraits/lydia-0011.png");
    CHECK(json["name"] == "Lydia");
    for (const char* mine : { "xp", "xpNeeded", "perks", "dragonSouls", "trainings", "factions" }) {
        CHECK_FALSE(json.contains(mine));
    }
    CHECK(json["skills"][0] == Json::parse(R"({"id":"one-handed","name":"One-Handed","group":"warrior","level":40.0,"base":40.0,"mod":0.0})"));
    CHECK(json["spells"] == Json::parse(R"([{"name":"Flames","school":"destruction","tier":"novice","cost":14.0,"perSecond":true},
        {"name":"Battle Cry","school":"power","tier":"","cost":0.0,"perSecond":false}])"));
    CHECK(json["vitals"][0]["id"] == "health");
    CHECK(json.contains("offence"));

    // The player's sheet has no follower fields.
    sheet.follower = false;
    const auto mine = ToJson(sheet);
    CHECK_FALSE(mine.contains("follower"));
    CHECK_FALSE(mine.contains("form"));
    CHECK_FALSE(mine.contains("spells"));
    CHECK(mine["file"] == "Lodestar/portraits/lydia-0011.png");
    CHECK(mine["factions"].contains("thanes"));
}

TEST_CASE("a spell's school is its skill's, and its tier the least skill its costliest effect asks for")
{
    CHECK(SpellSchool(18) == "alteration");
    CHECK(SpellSchool(19) == "conjuration");
    CHECK(SpellSchool(20) == "destruction");
    CHECK(SpellSchool(21) == "illusion");
    CHECK(SpellSchool(22) == "restoration");
    CHECK(SpellSchool(23).empty());
    CHECK(SpellSchool(-1).empty());

    CHECK(SpellTier(0) == "novice");
    CHECK(SpellTier(24) == "novice");
    CHECK(SpellTier(25) == "apprentice");
    CHECK(SpellTier(50) == "adept");
    CHECK(SpellTier(75) == "expert");
    CHECK(SpellTier(99) == "expert");
    CHECK(SpellTier(100) == "master");
}
