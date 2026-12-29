#include "surfaces/hub/CharacterModel.h"

#include <algorithm>
#include <array>

namespace Lodestar::Hub
{
    namespace
    {
        // The civil war quests the two sides' titles and the Eastmarch and Whiterun thane titles wait on, named here
        // by the titles they give (SkyrimCharacterSheet_Faction.json, _Thane.json).
        constexpr std::uint32_t kLegionJoined = 0x0D517A;      // Auxiliary: stage 200
        constexpr std::uint32_t kStormcloaksJoined = 0x0E2D29; // Unblooded: stage 200
        constexpr std::uint32_t kSecondTitle = 0x096E71;       // Quaestor, Ice-Veins: stages 9000, 9999
        constexpr std::uint32_t kMidWar = 0x083042;            // with Praefect, Tribune, Snow-Hammer, Stormblade: 9000, 9999
        constexpr std::uint32_t kThirdTitle = 0x03BCC4;        // Praefect, Stormblade: stages 200, 255
        constexpr std::uint32_t kFourthTitle = 0x0504F0;       // Tribune, Snow-Hammer: stages 200, 255
        constexpr std::uint32_t kLastTitle = 0x035A23;         // Legate, Bone-Breaker: stages 200, 255

        QuestStages Q(std::uint32_t a_quest, std::initializer_list<std::uint16_t> a_stages)
        {
            return QuestStages{ a_quest, std::vector<std::uint16_t>(a_stages) };
        }

        constexpr std::array<SkillRule, 18> kSkills{ {
            { "one-handed", "warrior", "One-handed", 6, 96, 0 },
            { "two-handed", "warrior", "Two-handed", 7, 97, 1 },
            { "archery", "warrior", "Archery", 8, 98, 2 },
            { "block", "warrior", "Block", 9, 99, 3 },
            { "smithing", "warrior", "Smithing", 10, 100, 4 },
            { "heavy-armor", "warrior", "Heavy Armor", 11, 101, 5 },
            { "light-armor", "thief", "Light Armor", 12, 102, 6 },
            { "sneak", "thief", "Sneak", 15, 105, 9 },
            { "lockpicking", "thief", "Lockpicking", 14, 104, 8 },
            { "pickpocket", "thief", "Pickpocket", 13, 103, 7 },
            { "speech", "thief", "Speech", 17, 107, 11 },
            { "alchemy", "thief", "Alchemy", 16, 106, 10 },
            { "alteration", "mage", "Alteration", 18, 108, 12 },
            { "conjuration", "mage", "Conjuration", 19, 109, 13 },
            { "destruction", "mage", "Destruction", 20, 110, 14 },
            { "illusion", "mage", "Illusion", 21, 111, 15 },
            { "restoration", "mage", "Restoration", 22, 112, 16 },
            { "enchanting", "mage", "Enchanting", 23, 113, 17 },
        } };

        // ResistFire 41, ResistFrost 43, ResistShock 42, PoisonResist 40, ResistMagic 44, ResistDisease 45.
        constexpr std::array<ResistRule, 6> kResists{ {
            { "fire", 41, true },
            { "frost", 43, true },
            { "shock", 42, true },
            { "poison", 40, true },
            { "magic", 44, true },
            { "disease", 45, false },
        } };
    }

    bool StageFlagsDone(std::uint8_t a_flags)
    {
        return (a_flags & 1) != 0;
    }

    bool AnyStageDone(std::span<const std::uint16_t> a_done, std::span<const std::uint16_t> a_wanted)
    {
        return std::ranges::any_of(a_wanted, [&](std::uint16_t a_stage) { return std::ranges::find(a_done, a_stage) != a_done.end(); });
    }

    const std::vector<GuildRule>& Guilds()
    {
        // The faction's own rank titles stand for a guild with no titles here (the Companions' Harbinger, the
        // Thieves Guild's Guild Master, the College's Arch-Mage, the orcs' Blood-Kin): the game's records have them.
        static const std::vector<GuildRule> guilds{
            { "companions", "The Companions", "Skyrim.esm", 0x048362, {} },
            { "dark-brotherhood", "The Dark Brotherhood", "Skyrim.esm", 0x01BDB3,
                { { "Assassin", {} }, { "Listener", { Q(0x01EA59, { 200, 255 }) } } } },
            { "college", "College of Winterhold", "Skyrim.esm", 0x01F259, {} },
            { "orc-friend", "Blood-Kin of the Orcs", "Skyrim.esm", 0x024029, {} },
            { "thieves-guild", "Thieves Guild", "Skyrim.esm", 0x029DA9, {} },
            { "imperial-legion", "Imperial Legion", "Skyrim.esm", 0x02BF9A,
                {
                    { "Auxiliary", { Q(kLegionJoined, { 200 }) } },
                    { "Quaestor", { Q(kSecondTitle, { 9000, 9999 }) } },
                    { "Praefect", { Q(kThirdTitle, { 200, 255 }), Q(kMidWar, { 9000, 9999 }) } },
                    { "Tribune", { Q(kFourthTitle, { 200, 255 }), Q(kMidWar, { 9000, 9999 }) } },
                    { "Legate", { Q(kLastTitle, { 200, 255 }) } },
                } },
            // The mod's file names its last title "$ShowLegate"; its translations have Stormblade, which is the
            // Stormcloaks' own.
            { "stormcloaks", "Stormcloaks", "Skyrim.esm", 0x02BF9B,
                {
                    { "Unblooded", { Q(kStormcloaksJoined, { 200 }) } },
                    { "Ice-Veins", { Q(kSecondTitle, { 9000, 9999 }) } },
                    { "Bone-Breaker", { Q(kLastTitle, { 200, 255 }) } },
                    { "Snow-Hammer", { Q(kFourthTitle, { 200, 255 }), Q(kMidWar, { 9000, 9999 }) } },
                    { "Stormblade", { Q(kThirdTitle, { 200, 255 }), Q(kMidWar, { 9000, 9999 }) } },
                } },
            { "greybeards", "The Greybeards", "Skyrim.esm", 0x02C6C8, { { "Ysmir", {} } } },
            { "volkihar", "Volkihar Vampire Clan", "Dawnguard.esm", 0x003376, { { "Vampire Lord", {} } } },
            { "dawnguard", "Dawnguard", "Dawnguard.esm", 0x003375, { { "Vampire Hunter", {} } } },
            { "telvanni", "House Telvanni", "Dragonborn.esm", 0x019B8A, { { "Honorary Member", {} } } },
            { "bards-college", "Bards College", "Skyrim.esm", 0, { { "Bard", { Q(0x053511, { 300 }) } } } },
        };
        return guilds;
    }

    std::string_view RankTitle(std::string_view a_male, std::string_view a_female, bool a_femalePlayer)
    {
        return a_femalePlayer && !a_female.empty() ? a_female : a_male;
    }

    std::string GuildRank(const GuildRule& a_guild, std::string_view a_gameTitle, const StageDone& a_done)
    {
        std::string rank{ a_gameTitle };
        for (const auto& title : a_guild.ranks) {
            const bool reached = std::ranges::all_of(title.quests, [&](const QuestStages& a_quest) { return a_done(a_quest); });
            if (!reached) {
                break;
            }
            rank = title.title;
        }
        return rank;
    }

    const std::vector<ThaneRule>& Thanes()
    {
        // Each Jarl's thane quest and the stage that gives the title. Eastmarch waits on two civil war quests as
        // well, Whiterun on one; Whiterun's title also comes with Dragon Rising (0x02610C) stage 160 whatever the rest.
        static const std::vector<ThaneRule> thanes{
            { "eastmarch", "Eastmarch", "Windhelm", Q(0x0A2CA6, { 25 }),
                { Q(kLastTitle, { 200, 255 }), Q(kSecondTitle, { 9000, 9999 }) }, std::nullopt },
            { "falkreath", "Falkreath Hold", "Falkreath", Q(0x0A34DE, { 25 }), {}, std::nullopt },
            { "haafingar", "Haafingar", "Solitude", Q(0x0A2C9B, { 25 }), {}, std::nullopt },
            { "hjaalmarch", "Hjaalmarch", "Morthal", Q(0x0A34CE, { 25 }), {}, std::nullopt },
            { "pale", "The Pale", "Dawnstar", Q(0x0A34D4, { 25 }), {}, std::nullopt },
            { "reach", "The Reach", "Markarth", Q(0x0A2C86, { 25 }), {}, std::nullopt },
            { "rift", "The Rift", "Riften", Q(0x065BDF, { 20 }), {}, std::nullopt },
            { "whiterun", "Whiterun Hold", "Whiterun", Q(0x0A2C9E, { 25 }), { Q(kSecondTitle, { 9000, 9999 }) },
                Q(0x02610C, { 160 }) },
            { "winterhold", "Winterhold", "Winterhold", Q(0x0A34D7, { 25 }), {}, std::nullopt },
        };
        return thanes;
    }

    bool ThaneEarned(const ThaneRule& a_thane, const StageDone& a_done)
    {
        if (a_thane.bypass && a_done(*a_thane.bypass)) {
            return true;
        }
        if (a_thane.quest.stages.empty() || !a_done(a_thane.quest)) {
            return false;
        }
        return std::ranges::all_of(a_thane.preQuests, [&](const QuestStages& a_quest) { return a_done(a_quest); });
    }

    const std::vector<ChampionRule>& Champions()
    {
        static const std::vector<ChampionRule> champions{
            { "azura", "Azura", 0x028AD6, { 100 }, { 110 } },
            { "boethiah", "Boethiah", 0x04D8D6, { 50, 100 }, {} },
            { "clavicus-vile", "Clavicus Vile", 0x01BFC4, { 200 }, { 205 } },
            { "hermaeus-mora", "Hermaeus Mora", 0x02D512, { 100, 200 }, { 105 } },
            { "hircine", "Hircine", 0x02A49A, { 100 }, { 105 } },
            { "malacath", "Malacath", 0x03B681, { 200 }, {} },
            { "mehrunes-dagon", "Mehrunes Dagon", 0x0240B8, { 100 }, { 150 } },
            { "mephala", "Mephala", 0x04A37B, { 60, 80 }, {} },
            { "meridia", "Meridia", 0x04E4E1, { 500 }, {} },
            { "molag-bal", "Molag Bal", 0x022F08, { 200 }, { 500, 550 } },
            { "namira", "Namira", 0x02C358, { 100, 600 }, { 250, 500 } },
            { "nocturnal", "Nocturnal", 0x021555, { 200 }, {} },
            { "peryite", "Peryite", 0x08998D, { 100 }, {} },
            { "sanguine", "Sanguine", 0x01BB9B, { 200 }, {} },
            { "sheogorath", "Sheogorath", 0x02AC68, { 200 }, {} },
            { "vaermina", "Vaermina", 0x0242AF, { 200 }, {} },
        };
        return champions;
    }

    bool ChampionEarned(const ChampionRule& a_champion, const StageDone& a_done)
    {
        if (!a_champion.favour.empty() && a_done(QuestStages{ a_champion.quest, a_champion.favour })) {
            return true;
        }
        return !a_champion.alternate.empty() && a_done(QuestStages{ a_champion.quest, a_champion.alternate });
    }

    std::span<const SkillRule> Skills()
    {
        return kSkills;
    }

    std::span<const ResistRule> Resists()
    {
        return kResists;
    }

    double ArmorDamageResist(double a_rating, int a_pieces, double a_scaling, double a_baseFactor)
    {
        return a_rating * a_scaling + a_baseFactor * 100.0 * a_pieces;
    }

    double RegenPercent(double a_rate, double a_mult)
    {
        return a_rate * a_mult / 100.0;
    }

    double WeaponSpeed(double a_speed, double a_mult)
    {
        return a_mult > 0.0 ? a_speed * a_mult : a_speed;
    }

    double Part(double a_part, double a_whole)
    {
        return a_whole > 0.0 ? std::clamp(a_part / a_whole, 0.0, 1.0) : 0.0;
    }

    std::string_view WeaponKind(int a_type, bool a_warhammer)
    {
        switch (a_type) {
        case 0:
            return "unarmed";
        case 1:
            return "sword";
        case 2:
            return "dagger";
        case 3:
            return "war-axe";
        case 4:
            return "mace";
        case 5:
            return "greatsword";
        case 6:
            return a_warhammer ? "warhammer" : "battleaxe";
        case 7:
            return "bow";
        case 8:
            return "staff";
        case 9:
            return "crossbow";
        default:
            return "";
        }
    }

    bool TwoHanded(int a_type)
    {
        return a_type == 5 || a_type == 6 || a_type == 7 || a_type == 9;
    }

    std::string_view SpellSchool(int a_skill)
    {
        switch (a_skill) {
        case 18: return "alteration";
        case 19: return "conjuration";
        case 20: return "destruction";
        case 21: return "illusion";
        case 22: return "restoration";
        default: return {};
        }
    }

    std::string_view SpellTier(int a_minimumSkill)
    {
        if (a_minimumSkill < 25) {
            return "novice";
        }
        if (a_minimumSkill < 50) {
            return "apprentice";
        }
        if (a_minimumSkill < 75) {
            return "adept";
        }
        if (a_minimumSkill < 100) {
            return "expert";
        }
        return "master";
    }

    Json ToJson(const Sheet& a_sheet)
    {
        Json vitals = Json::array();
        for (const auto& vital : a_sheet.vitals) {
            vitals.push_back({ { "id", vital.id }, { "value", vital.value }, { "max", vital.max }, { "base", vital.base }, { "rate", vital.rate } });
        }
        Json resists = Json::array();
        for (const auto& resist : a_sheet.resists) {
            resists.push_back({ { "id", resist.id }, { "value", resist.value }, { "cap", resist.cap } });
        }
        Json hands = Json::array();
        for (const auto& hand : a_sheet.hands) {
            hands.push_back({ { "hand", hand.hand }, { "name", hand.name }, { "kind", hand.kind }, { "damage", hand.damage },
                { "speed", hand.speed }, { "reach", hand.reach }, { "stagger", hand.stagger } });
        }
        Json skills = Json::array();
        for (const auto& skill : a_sheet.skills) {
            Json one = { { "id", skill.id }, { "name", skill.name }, { "group", skill.group }, { "level", skill.level },
                { "base", skill.base }, { "mod", skill.mod } };
            if (!a_sheet.follower) {
                one["progress"] = skill.progress;
                one["legendary"] = skill.legendary;
            }
            skills.push_back(std::move(one));
        }
        Json guilds = Json::array();
        for (const auto& guild : a_sheet.guilds) {
            guilds.push_back({ { "id", guild.id }, { "name", guild.name }, { "rank", guild.rank } });
        }
        Json thanes = Json::array();
        for (const auto& thane : a_sheet.thanes) {
            thanes.push_back({ { "id", thane.id }, { "hold", thane.hold }, { "city", thane.city }, { "earned", thane.earned } });
        }
        Json champions = Json::array();
        for (const auto& champion : a_sheet.champions) {
            champions.push_back({ { "id", champion.id }, { "name", champion.name }, { "earned", champion.earned } });
        }

        Json arrow = nullptr;
        if (a_sheet.arrow) {
            arrow = { { "name", a_sheet.arrow->name }, { "damage", a_sheet.arrow->damage } };
        }

        Json json = {
            { "name", a_sheet.name },
            { "race", a_sheet.race },
            { "raceId", a_sheet.raceId },
            { "sex", a_sheet.female ? "female" : "male" },
            { "level", a_sheet.level },
            { "beast", a_sheet.beast },
            { "vitals", std::move(vitals) },
            { "burden", { { "carried", a_sheet.carried }, { "capacity", a_sheet.capacity } } },
            { "movement", { { "speed", a_sheet.speed }, { "noise", a_sheet.noise }, { "shoutRecovery", a_sheet.shoutRecovery } } },
            { "defence", { { "armor", a_sheet.armor },
                             { "damageResist", { { "value", a_sheet.damageResist }, { "cap", a_sheet.damageResistCap } } },
                             { "resists", std::move(resists) } } },
            { "offence", { { "hands", std::move(hands) }, { "arrow", std::move(arrow) }, { "critChance", a_sheet.critChance } } },
            { "skills", std::move(skills) },
            { "file", a_sheet.file },
        };
        if (!a_sheet.effects.empty()) {
            Json effects = Json::array();
            for (const auto& effect : a_sheet.effects) {
                effects.push_back({ { "name", effect.name }, { "art", effect.art }, { "harm", effect.harm } });
            }
            json["effects"] = std::move(effects);
        }
        if (a_sheet.follower) {
            Json spells = Json::array();
            for (const auto& spell : a_sheet.spells) {
                spells.push_back({ { "name", spell.name }, { "school", spell.school }, { "tier", spell.tier }, { "cost", spell.cost },
                    { "perSecond", spell.perSecond } });
            }
            json["follower"] = true;
            json["form"] = a_sheet.form;
            json["spells"] = std::move(spells);
            return json;
        }
        json["xp"] = a_sheet.xp;
        json["xpNeeded"] = a_sheet.xpNeeded;
        if (a_sheet.sleepToLevelUp) {
            json["sleepToLevelUp"] = true;
        }
        json["perks"] = a_sheet.perks;
        json["dragonSouls"] = a_sheet.dragonSouls;
        json["trainings"] = { { "used", a_sheet.trainingsUsed }, { "max", a_sheet.trainingsMax } };
        json["factions"] = { { "guilds", std::move(guilds) }, { "thanes", std::move(thanes) }, { "champions", std::move(champions) } };
        return json;
    }
}
