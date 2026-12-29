#pragma once

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

// What the skills menu works out without the game: which skills there are, what the page asked for, how a
// tree's perks hang together and whether one can be taken. No game types here.
namespace Lodestar::Skills
{
    // One of the game's eighteen skills: its actor value's number, the name the page knows it by (the actor
    // value's own, docs/contracts/skills.md) and the group the page lists it under.
    struct Skill
    {
        int              value;
        std::string_view id;
        std::string_view group;
    };

    // In the order the page lists them: round the game's sky, the warrior's, the thief's, the mage's.
    inline constexpr Skill kSkills[] = {
        { 10, "Smithing", "combat" },    { 11, "HeavyArmor", "combat" },  { 9, "Block", "combat" },
        { 7, "TwoHanded", "combat" },    { 6, "OneHanded", "combat" },    { 8, "Marksman", "combat" },
        { 12, "LightArmor", "stealth" }, { 15, "Sneak", "stealth" },      { 14, "Lockpicking", "stealth" },
        { 13, "Pickpocket", "stealth" }, { 17, "Speechcraft", "stealth" }, { 16, "Alchemy", "stealth" },
        { 21, "Illusion", "magic" },     { 19, "Conjuration", "magic" },  { 20, "Destruction", "magic" },
        { 22, "Restoration", "magic" },  { 18, "Alteration", "magic" },   { 23, "Enchanting", "magic" },
    };

    // The first skill's actor value. The player's own record of a skill (its experience, how often it was
    // made legendary) is kept at the skill's number less this.
    inline constexpr int kFirstSkill = 6;

    [[nodiscard]] constexpr const Skill* SkillOf(std::string_view a_id)
    {
        const auto found = std::ranges::find(kSkills, a_id, &Skill::id);
        return found != std::end(kSkills) ? found : nullptr;
    }

    [[nodiscard]] constexpr const Skill* SkillOf(int a_value)
    {
        const auto found = std::ranges::find(kSkills, a_value, &Skill::value);
        return found != std::end(kSkills) ? found : nullptr;
    }

    // What the page asked for on "menu" (the shell's own "painted" and "close" never come here).
    struct Asked
    {
        enum class What
        {
            kNothing,    // not a message of this menu
            kSkills,     // "skills"
            kSelect,     // "select|<id>"
            kTake,       // "take|<id>|<node>"
            kLegendary,  // "legendary|<id>"
            kLevelUp     // "levelup"
        };

        What             what = What::kNothing;
        std::string_view id;        // the skill, for select, take and legendary
        std::uint32_t    node = 0;  // the node, for take
    };

    // Each message has exactly its parts: one too many or too few, or a node that is not a whole number, and
    // it is nothing.
    [[nodiscard]] inline Asked Parse(std::string_view a_message)
    {
        std::string_view parts[4];
        std::size_t      count = 0;
        for (auto rest = a_message;; ) {
            if (count == std::size(parts)) {
                return {};
            }
            const auto bar = rest.find('|');
            parts[count++] = rest.substr(0, bar);
            if (bar == rest.npos) {
                break;
            }
            rest = rest.substr(bar + 1);
        }
        if (count == 1 && parts[0] == "skills") {
            return { Asked::What::kSkills };
        }
        if (count == 1 && parts[0] == "levelup") {
            return { Asked::What::kLevelUp };
        }
        if (count == 2 && parts[0] == "select") {
            return { Asked::What::kSelect, parts[1] };
        }
        if (count == 2 && parts[0] == "legendary") {
            return { Asked::What::kLegendary, parts[1] };
        }
        if (count == 3 && parts[0] == "take") {
            std::uint32_t node = 0;
            const auto    end = parts[2].data() + parts[2].size();
            const auto    read = std::from_chars(parts[2].data(), end, node);
            if (read.ec == std::errc{} && read.ptr == end) {
                return { Asked::What::kTake, parts[1], node };
            }
        }
        return {};
    }

    // One rank of a perk, as far as taking it goes.
    struct Rank
    {
        bool taken = false;  // the player has it
        bool met = false;    // its conditions pass now
    };

    // One perk of a tree with all its ranks.
    struct Node
    {
        std::uint32_t              id = 0;   // its index in the game's tree
        std::vector<std::uint32_t> parents;  // the nodes it hangs from
        std::vector<Rank>          ranks;    // first to last
    };

    [[nodiscard]] inline const Node* Find(std::span<const Node> a_tree, std::uint32_t a_id)
    {
        const auto found = std::ranges::find(a_tree, a_id, &Node::id);
        return found != a_tree.end() ? &*found : nullptr;
    }

    // Leaves each node only the parents the page can draw a line to: nodes of this tree, each once, and not
    // the node itself. The game's tree starts at a node with no perk, which every first perk hangs from: it is
    // not in a_tree, so a first perk ends up with no parents.
    inline void Link(std::vector<Node>& a_tree)
    {
        for (auto& node : a_tree) {
            std::vector<std::uint32_t> kept;
            for (const auto parent : node.parents) {
                if (parent != node.id && Find(a_tree, parent) && std::ranges::find(kept, parent) == kept.end()) {
                    kept.push_back(parent);
                }
            }
            node.parents = std::move(kept);
        }
    }

    // Is the way to a perk open: it hangs from no other, or the player has a rank of one it hangs from.
    // One is enough: from play, the unmodded game opens a perk with two ways to it from either (the tree's
    // data does not say "any" or "all").
    [[nodiscard]] inline bool Open(const Node& a_node, std::span<const Node> a_tree)
    {
        bool hangs = false;
        for (const auto id : a_node.parents) {
            if (const auto* parent = Find(a_tree, id)) {
                hangs = true;
                if (std::ranges::any_of(parent->ranks, &Rank::taken)) {
                    return true;
                }
            }
        }
        return !hangs;
    }

    // The place of the rank that would be taken next: the first the player does not have. -1 when the player
    // has them all, or there are none.
    [[nodiscard]] inline int NextRank(const Node& a_node)
    {
        const auto next = std::ranges::find(a_node.ranks, false, &Rank::taken);
        return next != a_node.ranks.end() ? static_cast<int>(next - a_node.ranks.begin()) : -1;
    }

    // Can the next rank of a node be taken, and if not, the first thing in the way.
    enum class Taking
    {
        kCan,
        kNoPoint,  // no perk to spend
        kNoNode,   // the tree has no such node
        kNoRank,   // every rank is taken
        kShut,     // no perk before it is taken
        kUnmet     // the rank's conditions do not pass
    };

    [[nodiscard]] inline Taking CanTake(std::span<const Node> a_tree, std::uint32_t a_node, int a_points)
    {
        const auto* node = Find(a_tree, a_node);
        if (!node) {
            return Taking::kNoNode;
        }
        const int next = NextRank(*node);
        if (next < 0) {
            return Taking::kNoRank;
        }
        if (a_points <= 0) {
            return Taking::kNoPoint;
        }
        if (!Open(*node, a_tree)) {
            return Taking::kShut;
        }
        return node->ranks[static_cast<std::size_t>(next)].met ? Taking::kCan : Taking::kUnmet;
    }

    // For the log.
    [[nodiscard]] constexpr std::string_view Why(Taking a_taking)
    {
        switch (a_taking) {
        case Taking::kCan:
            return "it can be taken";
        case Taking::kNoPoint:
            return "there is no perk to spend";
        case Taking::kNoNode:
            return "the tree has no such node";
        case Taking::kNoRank:
            return "every rank of it is taken";
        case Taking::kShut:
            return "no perk before it is taken";
        case Taking::kUnmet:
            return "its conditions do not pass";
        }
        return "";
    }

    // The ranks taken in a tree, and how many it has.
    struct Count
    {
        int taken = 0;
        int of = 0;
    };

    [[nodiscard]] inline Count Counted(std::span<const Node> a_tree)
    {
        Count count;
        for (const auto& node : a_tree) {
            count.of += static_cast<int>(node.ranks.size());
            count.taken += static_cast<int>(std::ranges::count(node.ranks, true, &Rank::taken));
        }
        return count;
    }

    // One of a perk's conditions on its skill's level: "at least" (>=) or "more than" (>) a level.
    struct LevelCheck
    {
        bool  atLeast = true;
        float level = 0.0f;
    };

    // The skill level a perk asks for: the highest its conditions name, 0 when they name none.
    [[nodiscard]] inline int LevelAsked(std::span<const LevelCheck> a_checks)
    {
        int asked = 0;
        for (const auto& check : a_checks) {
            if (std::isfinite(check.level) && check.level > 0.0f && check.level < 100000.0f) {
                const int level = check.atLeast ? static_cast<int>(std::ceil(check.level)) : static_cast<int>(std::floor(check.level)) + 1;
                asked = level > asked ? level : asked;
            }
        }
        return asked;
    }

    // How far a level is: the experience gathered as a part of what the level takes, within 0 and 1.
    [[nodiscard]] inline float Part(float a_gathered, float a_needed)
    {
        return std::isfinite(a_gathered) && std::isfinite(a_needed) && a_needed > 0.0f ? std::clamp(a_gathered / a_needed, 0.0f, 1.0f) : 0.0f;
    }

    // A level as the game shows it: the whole part of the value it keeps. 0 for what is no number.
    [[nodiscard]] inline int Whole(float a_value)
    {
        return std::isfinite(a_value) ? static_cast<int>(std::floor(std::clamp(a_value, -100000.0f, 100000.0f))) : 0;
    }
}
