#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

// The Tab menu's Character Sheet, behind the star (docs/contracts/hub.md, `update` `character`): the rules for what
// counts and the shape of the answer, with no game headers, so it is unit tested (tests/CharacterModelTests.cpp).
// Character.cpp reads the game and fills a Sheet.
//
// The rules are Skyrim Character Sheet's (Nexus 56069, by mlthelama): the quests and stages of its
// SkyrimCharacterSheet_Faction.json, _Thane.json and _Champion.json, and the logic of its C++ (actor/faction.cpp,
// actor/thane.cpp, actor/champion.cpp, util/quest/quest.cpp, util/player/player.cpp), written here so that no other
// mod is needed and the two agree.
namespace Lodestar::Hub
{
    using Json = nlohmann::json;

    // A quest of Skyrim.esm and the stages of it that count: one of them done is enough.
    struct QuestStages
    {
        std::uint32_t              quest = 0;
        std::vector<std::uint16_t> stages;
    };

    // Asks the game whether one of a quest's stages is done. False for a quest the game does not have.
    using StageDone = std::function<bool(const QuestStages&)>;

    // A stage counts as done when the game has set the first bit of its runtime flags, on a stage that has run or is
    // waiting to (the mod's util::quest::get_stages_if_complete, which asks for the flags to be exactly 1; any other
    // flag set beside it, a shut-down stage, is not taken to undo it here).
    [[nodiscard]] bool StageFlagsDone(std::uint8_t a_flags);

    // One of a_wanted is among a_done.
    [[nodiscard]] bool AnyStageDone(std::span<const std::uint16_t> a_done, std::span<const std::uint16_t> a_wanted);

    // ---- Guilds ----

    // A title a guild gives, and the quests that must all be done for it. A title with no quests is given to every
    // member.
    struct RankRule
    {
        std::string_view         title;
        std::vector<QuestStages> quests;
    };

    struct GuildRule
    {
        std::string_view      id;       // as the page knows it
        std::string_view      name;     // English
        std::string_view      plugin;   // the faction's
        std::uint32_t         faction;  // 0: no faction, a member only once one of its titles is reached (the Bards College)
        std::vector<RankRule> ranks;    // lowest first
    };

    // The mod's guilds, in its order.
    [[nodiscard]] const std::vector<GuildRule>& Guilds();

    // The faction's own rank title for the player: the female one for a woman when there is one, else the male one.
    [[nodiscard]] std::string_view RankTitle(std::string_view a_male, std::string_view a_female, bool a_femalePlayer);

    // The title the player has reached (the mod's faction::get_faction_rank). It starts as the faction's own title
    // for the player's rank, then each of the guild's titles is taken in turn: one with no quests is given, one
    // whose quests are all done is given, and the first whose quests are not stops the climb.
    [[nodiscard]] std::string GuildRank(const GuildRule& a_guild, std::string_view a_gameTitle, const StageDone& a_done);

    // ---- Thanes ----

    struct ThaneRule
    {
        std::string_view           id;
        std::string_view           hold;
        std::string_view           city;
        QuestStages                quest;      // the Jarl's thane quest and the stage that makes the title
        std::vector<QuestStages>   preQuests;  // every one must be done as well
        std::optional<QuestStages> bypass;     // done, the title is held whatever the rest
    };

    // The nine holds, in the contract's order.
    [[nodiscard]] const std::vector<ThaneRule>& Thanes();

    // The mod's thane::get_actor_thanes: the thane quest's stage and every quest before it, or the bypass.
    [[nodiscard]] bool ThaneEarned(const ThaneRule& a_thane, const StageDone& a_done);

    // ---- Daedric champions ----

    struct ChampionRule
    {
        std::string_view           id;
        std::string_view           name;
        std::uint32_t              quest;
        std::vector<std::uint16_t> favour;
        std::vector<std::uint16_t> alternate;
    };

    // The sixteen princes, alphabetical.
    [[nodiscard]] const std::vector<ChampionRule>& Champions();

    // One of the favour stages done, or one of the alternate ones.
    [[nodiscard]] bool ChampionEarned(const ChampionRule& a_champion, const StageDone& a_done);

    // ---- Skills and resistances ----

    struct SkillRule
    {
        std::string_view id;
        std::string_view group;     // warrior, mage or thief, as the game's skills menu groups them
        std::string_view english;   // when the game has no name for it
        int              value;     // its actor value
        int              modifier;  // the actor value of the fortify on its use (OneHandedModifier...)
        int              index;     // its place in PlayerSkills::Data::skills
    };

    // The eighteen, in the contract's order.
    [[nodiscard]] std::span<const SkillRule> Skills();

    struct ResistRule
    {
        std::string_view id;
        int              value;     // its actor value
        bool             playerCap; // capped at fPlayerMaxResistance; else at 100
    };

    // fire, frost, shock, poison, magic, disease.
    [[nodiscard]] std::span<const ResistRule> Resists();

    // ---- Spells ----

    // The page's school for a spell's skill (its actor value: Alteration 18 ... Restoration 22), or "" for any other.
    [[nodiscard]] std::string_view SpellSchool(int a_skill);

    // The tier of a spell, by the least skill its costliest effect asks for, as the game's spell tomes are named:
    // novice under 25, apprentice under 50, adept under 75, expert under 100, master from 100.
    [[nodiscard]] std::string_view SpellTier(int a_minimumSkill);

    // ---- Sums ----

    // The physical damage the armor takes off, in percent, before the cap (the mod's calculate_armor_damage_resistance,
    // vanilla rule): the rating times fArmorScalingFactor, and fArmorBaseFactor for each piece of light or heavy armor
    // or shield worn.
    [[nodiscard]] double ArmorDamageResist(double a_rating, int a_pieces, double a_scaling, double a_baseFactor);

    // What a vital regenerates in percent of its most a second: its rate times its rate multiplier, over 100.
    [[nodiscard]] double RegenPercent(double a_rate, double a_mult);

    // A weapon's speed with the player's multiplier. The game takes a multiplier of 0 (the player's to begin with)
    // as 1.
    [[nodiscard]] double WeaponSpeed(double a_speed, double a_mult);

    // a_part over a_whole within 0 and 1; 0 when the whole is nothing.
    [[nodiscard]] double Part(double a_part, double a_whole);

    // The page's kind for RE::WEAPON_TYPE (0 hand to hand ... 9 crossbow). A two-handed axe with the
    // WeapTypeWarhammer keyword is a warhammer. "" for a number the game does not have.
    [[nodiscard]] std::string_view WeaponKind(int a_type, bool a_warhammer);

    // The type holds both hands: a greatsword, a battleaxe or warhammer, a bow or a crossbow.
    [[nodiscard]] bool TwoHanded(int a_type);

    // ---- The answer ----

    struct Vital
    {
        std::string id;
        double      value = 0;
        double      max = 0;
        double      base = 0;
        double      rate = 0;
    };

    struct Resist
    {
        std::string id;
        double      value = 0;
        double      cap = 0;
    };

    struct Hand
    {
        std::string hand;  // right or left
        std::string name;
        std::string kind;
        double      damage = 0;
        double      speed = 0;
        double      reach = 0;
        double      stagger = 0;
    };

    struct Arrow
    {
        std::string name;
        double      damage = 0;
    };

    struct Skill
    {
        std::string id;
        std::string name;
        std::string group;
        double      level = 0;
        double      base = 0;
        double      progress = 0;
        int         legendary = 0;
        double      mod = 0;
    };

    // A spell or power a follower can cast (Follower Character Sheets' Spells tab).
    struct Spell
    {
        std::string name;
        std::string school;  // alteration, conjuration, destruction, illusion, restoration, or power
        std::string tier;    // novice ... master; "" for a power
        double      cost = 0;
        bool        perSecond = false;  // a concentration spell: its cost is a second's
    };

    struct Guild
    {
        std::string id;
        std::string name;
        std::string rank;
    };

    struct Thane
    {
        std::string id;
        std::string hold;
        std::string city;
        bool        earned = false;
    };

    struct Champion
    {
        std::string id;
        std::string name;
        bool        earned = false;
    };

    struct StatusEffect
    {
        std::string name;
        std::string art;
        bool        harm = false;
    };

    struct Sheet
    {
        // A follower's sheet (Follower Character Sheets): their form ID and spells, and none of what only the
        // player has (the way to the next level, perk points, dragon souls, trainings, a skill's progress and
        // legendary count, factions). Both have their portrait.
        bool          follower = false;
        std::uint32_t form = 0;
        std::string   file;  // the portrait, "Lodestar/portraits/...png" under Data\Magelight, or ""
        std::vector<Spell> spells;  // a follower's: their spells and powers, sorted by tier and name

        std::string name;
        std::string race;
        std::string raceId;
        bool        female = false;
        int         level = 1;
        double      xp = 0;
        double      xpNeeded = 0;
        bool        sleepToLevelUp = false;
        int         perks = 0;
        int         dragonSouls = 0;
        std::string beast;  // vampire, werewolf or ""
        int         trainingsUsed = 0;
        int         trainingsMax = 0;

        std::vector<Vital> vitals;  // health, magicka, stamina
        double             carried = 0;
        double             capacity = 0;
        double             speed = 0;
        double             noise = 0;
        double             shoutRecovery = 0;

        double              armor = 0;
        double              damageResist = 0;
        double              damageResistCap = 0;
        std::vector<Resist> resists;

        std::vector<Hand>    hands;
        std::optional<Arrow> arrow;
        double               critChance = 0;

        std::vector<Skill>    skills;
        std::vector<StatusEffect> effects;
        std::vector<Guild>    guilds;
        std::vector<Thane>    thanes;
        std::vector<Champion> champions;
    };

    // The `character` object of the contract, or one of `followers` for a follower's sheet.
    [[nodiscard]] Json ToJson(const Sheet& a_sheet);
}
