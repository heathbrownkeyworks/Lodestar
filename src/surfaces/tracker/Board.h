#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/Settings.h"

// What the quest tracker's page is sent (docs/contracts/tracker.md), made from what the game holds of the
// player's objectives. No game or host headers here, so the unit tests build it on its own.
namespace Lodestar::Tracker
{
    constexpr std::size_t kMostQuests = 2;  // drawn; past that, "more" (two at a time)
    constexpr double      kLinger = 3.0;  // seconds an objective just done or failed stays
    constexpr int         kDefaultOpacity = 50;

    [[nodiscard]] inline int ReadOpacity(const Core::Json& a_settings)
    {
        if (a_settings.is_object()) {
            if (const auto it = a_settings.find("opacity"); it != a_settings.end() && it->is_number()) {
                return std::clamp(static_cast<int>(std::lround(it->get<double>())), 0, 100);
            }
        }
        return kDefaultOpacity;
    }

    enum class State
    {
        kShown,  // the game shows it and it is still to do
        kDone,
        kFailed,
        kOther  // dormant, or anything else: never drawn
    };

    // One of the player's objectives as the game lists them (PlayerCharacter's objectives), in the game's
    // order (the order they were given), with what is known of its quest.
    struct Seen
    {
        std::uint32_t quest = 0;  // the quest's form ID
        std::string   name;  // the quest's name
        std::string   art;  // the quest's icon
        bool          misc = false;  // it goes under the Miscellaneous entry
        bool          tracked = false;  // the player tracks its quest (a quest just completed may no longer be)
        std::uint16_t index = 0;  // the objective's index in its quest
        std::string   text;  // its words with its aliases filled; empty when they could not be
        State         state = State::kOther;
    };

    struct Line
    {
        std::int64_t id = 0;
        std::string  text;
        State        state = State::kShown;  // kShown, kDone or kFailed

        bool operator==(const Line&) const = default;
    };

    struct Quest
    {
        std::uint32_t     id = 0;  // 0 for the Miscellaneous entry
        std::string       name;
        std::string       art;
        std::vector<Line> objectives;

        bool operator==(const Quest&) const = default;
    };

    struct Reading
    {
        std::vector<Quest> quests;
        std::size_t        more = 0;
        bool               still = false;
        int                opacity = kDefaultOpacity;

        bool operator==(const Reading&) const = default;
    };

    // The page names an objective by its index in its quest; under Miscellaneous, where objectives of many
    // quests stand together, by its quest's form ID shifted left 16 bits OR'd with the uint16 index so
    // indices >= 1000 can never collide across adjacent quest FormIDs.
    [[nodiscard]] inline std::int64_t IdOf(const Seen& a_seen)
    {
        return a_seen.misc ? ((static_cast<std::int64_t>(a_seen.quest) << 16) | a_seen.index) : a_seen.index;
    }

    // Remembers what was drawn, so that an objective done or failed while on the board stays its kLinger
    // seconds with its mark, and one done long ago is never drawn.
    class Board
    {
    public:
        // What to draw now, from the objectives as the game lists them, at a_now seconds. a_miscName is the
        // Miscellaneous entry's name in the player's language.
        [[nodiscard]] Reading Update(const std::vector<Seen>& a_seen, double a_now, const std::string& a_miscName)
        {
            std::map<Key, double> lingering;
            std::map<Key, bool>   shown;
            std::vector<Quest>    quests;  // in the order the game first lists each, Miscellaneous apart
            Quest                 misc{ .id = 0, .name = a_miscName, .art = "quest-misc" };

            for (const Seen& seen : a_seen) {
                const Key key{ seen.quest, seen.index };
                if (shown.contains(key) || lingering.contains(key) || seen.text.empty()) {
                    continue;
                }
                // An objective to do is drawn while its quest is tracked. One done or failed is drawn only if it
                // was on the board, tracked or not: completing a quest can take its tracking away.
                State state = State::kOther;
                if (seen.state == State::kShown && seen.tracked) {
                    state = State::kShown;
                    shown[key] = true;
                } else if (seen.state == State::kDone || seen.state == State::kFailed) {
                    // It was drawn to do the last time: it stays from now. It was already staying: until then.
                    const auto was = m_until.find(key);
                    const double until = m_drawn.contains(key) ? a_now + kLinger : was != m_until.end() ? was->second : 0.0;
                    if (until > a_now) {
                        state = seen.state;
                        lingering[key] = until;
                    }
                }
                if (state == State::kOther) {
                    continue;
                }
                Quest* into = &misc;
                if (!seen.misc) {
                    auto found = std::ranges::find(quests, seen.quest, &Quest::id);
                    if (found == quests.end()) {
                        quests.push_back({ .id = seen.quest, .name = seen.name, .art = seen.art });
                        found = quests.end() - 1;
                    }
                    into = &*found;
                }
                into->objectives.push_back({ IdOf(seen), seen.text, state });
            }
            m_drawn = std::move(shown);
            m_until = std::move(lingering);

            if (!misc.objectives.empty()) {
                quests.push_back(std::move(misc));
            }
            Reading reading;
            if (quests.size() > kMostQuests) {
                reading.more = quests.size() - kMostQuests;
                quests.resize(kMostQuests);
            }
            reading.quests = std::move(quests);
            return reading;
        }

        // Whether an objective done or failed could be drawn: it was on the board to do, or is staying. The
        // game keeps every objective it has ever shown, so the rest need not be read.
        [[nodiscard]] bool Wants(std::uint32_t a_quest, std::uint16_t a_index) const
        {
            const Key key{ a_quest, a_index };
            return m_drawn.contains(key) || m_until.contains(key);
        }

        // The next time an objective stops lingering, in seconds; 0 when none lingers.
        [[nodiscard]] double NextChange() const
        {
            double next = 0.0;
            for (const auto& [key, until] : m_until) {
                next = next == 0.0 ? until : (std::min)(next, until);
            }
            return next;
        }

        void Clear()
        {
            m_drawn.clear();
            m_until.clear();
        }

    private:
        using Key = std::pair<std::uint32_t, std::uint16_t>;  // quest, objective

        std::map<Key, bool>   m_drawn;  // drawn as still to do at the last update
        std::map<Key, double> m_until;  // done or failed: drawn until then
    };

    // The message for the page.
    [[nodiscard]] inline std::string Text(const Reading& a_reading)
    {
        Core::Json quests = Core::Json::array();
        for (const Quest& quest : a_reading.quests) {
            Core::Json objectives = Core::Json::array();
            for (const Line& line : quest.objectives) {
                Core::Json one{ { "id", line.id }, { "text", line.text } };
                if (line.state == State::kDone) {
                    one["done"] = true;
                } else if (line.state == State::kFailed) {
                    one["failed"] = true;
                }
                objectives.push_back(std::move(one));
            }
            quests.push_back({ { "id", quest.id }, { "name", quest.name }, { "art", quest.art }, { "objectives", std::move(objectives) } });
        }
        Core::Json message{ { "quests", std::move(quests) }, { "opacity", a_reading.opacity } };
        if (a_reading.more > 0) {
            message["more"] = a_reading.more;
        }
        if (a_reading.still) {
            message["still"] = true;
        }
        return message.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
    }
}
