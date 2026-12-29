#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// What the prompt's window says of the thing the crosshair is on, with no game in hand: how far the window
// reaches, the lines it has for each kind of thing, and the words for a lock, a trainer, a crafting station.
// The plugin reads the thing into Seen (surfaces/hud/Look.cpp) and the lines are made here, so the unit tests
// build it on its own.
namespace Lodestar::HudFacts
{
    // The activation reach when the game's setting cannot be read: the game's own default.
    inline constexpr float kPickLength = 180.0f;

    // The most lines a window has, so that it stays small.
    inline constexpr std::size_t kMostLines = 4;

    // How far the window reaches: twice the game's activation reach (fActivatePickLength), so a lock or a
    // level can be read before the player walks up. A setting that is not a length counts as the default.
    [[nodiscard]] inline float Reach(float a_pickLength)
    {
        return 2.0f * (std::isfinite(a_pickLength) && a_pickLength > 0.0f ? a_pickLength : kPickLength);
    }

    // Whether a thing this far from the player is in the window's reach.
    [[nodiscard]] inline bool Within(float a_distance, float a_reach)
    {
        return std::isfinite(a_distance) && a_distance >= 0.0f && a_distance <= a_reach;
    }

    // What kind of thing it is, as far as the window is concerned. kNone has no window.
    enum class Kind
    {
        kNone,
        kPerson,     // someone with the NPC keyword, alive
        kCreature,   // any other actor, alive
        kCorpse,     // an actor who is dead
        kDoor,
        kContainer,
        kItem,       // anything that can be picked up and is not a book
        kBook,
        kPlant,      // a flora or a tree that yields something
        kStation,    // furniture to craft at
        kBed,        // furniture to sleep in
        kActivator   // anything else with a name that can be used
    };

    // What a crafting station is for.
    enum class Bench
    {
        kNone,
        kForge,
        kSmelter,
        kTanningRack,
        kCookingPot,
        kGrindstone,
        kWorkbench,
        kEnchanter,
        kAlchemyLab,
        kOther  // makes something, by a keyword the plugin does not know
    };

    // How someone stands with the player, from the game's relationship with the player: its levels in the
    // game's order, lover first.
    enum class Standing
    {
        kUnknown = -1,
        kLover = 0,
        kAlly,
        kConfidant,
        kFriend,
        kAcquaintance,
        kRival,
        kFoe,
        kEnemy,
        kArchnemesis
    };

    // A lock's level as the game keeps it (LOCK_LEVEL): -1 unlocked, 0 to 4 Novice to Master, 5 a key only.
    inline constexpr int kUnlocked = -1;
    inline constexpr int kRequiresKey = 5;

    // Skyrim.esm gives CurrentFollowerFaction the vendor flag even though it is not a shop, and leaves
    // WhiterunBanneredMareFaction with 0..0 trading hours.
    inline constexpr std::uint32_t kCurrentFollowerFaction = 0x05C84E;

    // Whether a faction carrying the vendor flag represents an actual merchant.
    [[nodiscard]] inline bool IsVendorFaction(
        bool          a_isVendor,
        std::uint32_t a_formID,
        std::uint16_t a_startHour,
        std::uint16_t a_endHour)
    {
        return a_isVendor && a_formID != kCurrentFollowerFaction && a_startHour != a_endHour;
    }

    namespace Detail
    {
        [[nodiscard]] inline bool ContainsCaseInsensitive(std::string_view a_haystack, std::string_view a_needle)
        {
            if (a_needle.empty() || a_haystack.size() < a_needle.size()) {
                return false;
            }
            return std::search(a_haystack.begin(), a_haystack.end(), a_needle.begin(), a_needle.end(),
                       [](char a_l, char a_r) {
                           return std::tolower(static_cast<unsigned char>(a_l)) ==
                                  std::tolower(static_cast<unsigned char>(a_r));
                       }) != a_haystack.end();
        }
    }

    // Coin purses (CoinPurseSmall/Medium/Large) are TESFlora records whose produceItem is Gold001 or a gold leveled list.
    [[nodiscard]] inline bool IsCoinPurseFlora(
        bool             a_produceIsGold,
        std::string_view a_name,
        std::string_view a_editorId,
        std::string_view a_produceEditorId)
    {
        if (a_produceIsGold) {
            return true;
        }
        return Detail::ContainsCaseInsensitive(a_name, "coin purse") ||
               Detail::ContainsCaseInsensitive(a_editorId, "coinpurse") ||
               Detail::ContainsCaseInsensitive(a_produceEditorId, "coinpurse");
    }

    // Hide harvested flora when its 3D mesh is culled/empty or it is a coin purse (which disappears after pickup).
    [[nodiscard]] constexpr bool ShouldHideHarvestedFlora(
        bool a_harvested,
        bool a_hasVisibleGeometry,
        bool a_isCoinPurse)
    {
        return a_harvested && (!a_hasVisibleGeometry || a_isCoinPurse);
    }

    // What was read of the thing, in the game's own words where it has them.
    struct Seen
    {
        Kind        kind = Kind::kNone;
        std::string name;  // what the window is headed with

        // Someone.
        int                      level = 0;
        std::string              race;     // the race's name
        std::string              role;     // the class's name, said of a follower only
        bool                     hostile = false;
        bool                     follower = false;
        bool                     spouse = false;
        bool                     essential = false;
        bool                     protect = false;  // protected: only the player can kill them
        Standing                 standing = Standing::kUnknown;
        std::vector<std::string> services;  // "Blacksmith", "Innkeeper", in order
        std::string              trains;    // the skill they train, by the game's name for it
        int                      trainsTo = 0;

        // A lock.
        int  lock = kUnlocked;
        bool haveKey = false;  // the lock has a key, and the player carries it

        // Whose it is: using it is a crime, and the owner's name when they have one.
        bool        crime = false;
        std::string owner;

        // An item.
        bool enchanted = false;

        // A book.
        bool        read = false;
        std::string skill;  // the skill it raises, while unread
        std::string spell;  // the spell it teaches
        bool        known = false;  // the player has that spell

        // A plant.
        std::string yields;
        bool        harvested = false;

        // A station.
        Bench bench = Bench::kNone;
    };

    // One line of the window: a painted icon (Art.svelte), the words, and how they are coloured.
    struct Fact
    {
        std::string art;
        std::string text;
        std::string tone;  // "" plain, "foe", "friend", "warn" (a lock, a grudge), "crime" (whose it is), "good", "mute"

        friend bool operator==(const Fact&, const Fact&) = default;
    };

    // A lock's level by the names the game's lockpicking uses.
    [[nodiscard]] inline std::string_view LockWord(int a_level)
    {
        switch (a_level) {
        case 0: return "Novice";
        case 1: return "Apprentice";
        case 2: return "Adept";
        case 3: return "Expert";
        case 4: return "Master";
        case kRequiresKey: return "Requires a key";
        default: return "";
        }
    }

    // What a station is for.
    [[nodiscard]] inline Fact BenchFact(Bench a_bench)
    {
        switch (a_bench) {
        case Bench::kForge: return { "forge", "Make weapons and armor", "" };
        case Bench::kSmelter: return { "smelter", "Smelt ore into ingots", "" };
        case Bench::kTanningRack: return { "tanning-rack", "Make leather and strips", "" };
        case Bench::kCookingPot: return { "cooking-pot", "Cook food", "" };
        case Bench::kGrindstone: return { "grindstone", "Improve weapons", "" };
        case Bench::kWorkbench: return { "workbench", "Improve armor", "" };
        case Bench::kEnchanter: return { "enchanter", "Enchant items, learn enchantments", "" };
        case Bench::kAlchemyLab: return { "alchemy-lab", "Mix potions and poisons", "" };
        case Bench::kOther: return { "forge", "Craft here", "" };
        case Bench::kNone: break;
        }
        return {};
    }

    // How someone stands with the player, when it is worth a line: kin and friends, and those who bear a grudge.
    [[nodiscard]] inline Fact StandingFact(Standing a_standing)
    {
        switch (a_standing) {
        case Standing::kLover: return { "", "Lover", "friend" };
        case Standing::kAlly: return { "", "Ally", "friend" };
        case Standing::kConfidant: return { "", "Confidant", "friend" };
        case Standing::kFriend: return { "", "Friend", "friend" };
        case Standing::kRival: return { "", "Rival", "warn" };
        case Standing::kFoe:
        case Standing::kEnemy:
        case Standing::kArchnemesis: return { "", "Enemy", "warn" };
        default: return {};
        }
    }

    // The lines of the window for what was seen, most telling first, kMostLines at most. The name, the
    // numbers (weight, value, damage) and the key are the window's own and are not among them.
    [[nodiscard]] inline std::vector<Fact> Lines(const Seen& a_seen)
    {
        std::vector<Fact> lines;
        const auto        add = [&lines](Fact a_fact) {
            if (!a_fact.text.empty()) {
                lines.push_back(std::move(a_fact));
            }
        };

        const auto lock = [&]() {
            if (a_seen.lock == kUnlocked || LockWord(a_seen.lock).empty()) {
                return;
            }
            add({ "locked", "Locked · " + std::string{ LockWord(a_seen.lock) }, "warn" });
            if (a_seen.haveKey) {
                add({ "cat-keys", "You have the key", "good" });
            }
        };
        const auto owner = [&](std::string_view a_deed) {
            if (a_seen.crime) {
                add({ "stolen", a_seen.owner.empty() ? std::string{ a_deed } : "Owned by " + a_seen.owner, "crime" });
            }
        };

        switch (a_seen.kind) {
        case Kind::kPerson:
        case Kind::kCreature: {
            // Their level and race; a follower's class besides. A race named as they are is not said twice.
            std::string who = "Level " + std::to_string(a_seen.level > 0 ? a_seen.level : 1);
            if (!a_seen.race.empty() && a_seen.race != a_seen.name) {
                who += " · " + a_seen.race;
            }
            if (a_seen.follower && !a_seen.role.empty() && a_seen.role != a_seen.race) {
                who += " · " + a_seen.role;
            }
            add({ "level", who, "" });

            if (a_seen.hostile) {
                add({ "", "Hostile", "foe" });
            } else if (a_seen.spouse) {
                add({ "follower", "Spouse", "friend" });
            } else if (a_seen.follower) {
                add({ "follower", "Follower", "friend" });
            } else {
                add(StandingFact(a_seen.standing));
            }

            std::string services;
            for (std::size_t i = 0; i < a_seen.services.size() && i < 2; ++i) {
                services += (i ? " · " : "") + a_seen.services[i];
            }
            add({ "merchant", services, "" });
            if (!a_seen.trains.empty() && a_seen.trainsTo > 0) {
                add({ "trainer", "Trains " + a_seen.trains + " up to " + std::to_string(a_seen.trainsTo), "" });
            }
            if (a_seen.follower && (a_seen.essential || a_seen.protect)) {
                add({ "", a_seen.essential ? "Essential" : "Protected", "mute" });
            }
            break;
        }
        case Kind::kCorpse:
            add({ "", "Dead", "mute" });
            break;
        case Kind::kDoor:
            lock();
            owner("Private");
            break;
        case Kind::kContainer:
            lock();
            owner("Owned: taking is stealing");
            break;
        case Kind::kItem:
            if (a_seen.enchanted) {
                add({ "enchanted", "Enchanted", "" });
            }
            owner("Owned: taking is stealing");
            break;
        case Kind::kBook:
            if (!a_seen.spell.empty()) {
                add({ "spell-tome", "Teaches " + a_seen.spell, "" });
                if (a_seen.known) {
                    add({ "", "Already known", "mute" });
                }
            } else if (!a_seen.skill.empty() && !a_seen.read) {
                add({ "skill-up", "Skill book · " + a_seen.skill, "good" });
            }
            add(a_seen.read ? Fact{ "read", "Read", "mute" } : Fact{ "new", "Unread", "good" });
            owner("Owned: taking is stealing");
            break;
        case Kind::kPlant:
            if (!a_seen.yields.empty()) {
                add({ "cat-ingredients", "Yields " + a_seen.yields, "" });
            }
            if (a_seen.harvested) {
                add({ "", "Harvested", "mute" });
            }
            owner("Owned: picking is stealing");
            break;
        case Kind::kStation:
            add(BenchFact(a_seen.bench));
            owner("Owned: using it is a crime");
            break;
        case Kind::kBed:
            add({ "sleep", "Sleep or wait", "" });
            owner("Owned: sleeping is a crime");
            break;
        case Kind::kActivator:
            owner("Owned: using it is a crime");
            break;
        case Kind::kNone:
            break;
        }

        if (lines.size() > kMostLines) {
            lines.resize(kMostLines);
        }
        return lines;
    }
}
