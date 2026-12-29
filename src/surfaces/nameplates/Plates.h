#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// Who gets a plate, where a plate goes on the screen, and what is remembered of who the player can see.
// No game types: the surface reads the game and asks here, and the unit tests ask the same.
// A length is in the game's units (a person is about 128 of them tall).
namespace Lodestar::Nameplates
{
    constexpr std::size_t kMostTracked = 32;  // actors followed from one choosing to the next
    constexpr std::size_t kMostPlates = 12;   // plates drawn at once

    constexpr float kReach = 4000.0f;    // an actor farther than this from the player has no plate
    constexpr float kFarFrom = 2000.0f;  // a plate farther than this from the camera is the bar alone

    constexpr float kFullSizeAt = 700.0f;  // the distance at which a plate is drawn at its own size
    constexpr float kSmallest = 0.6f;
    constexpr float kLargest = 1.15f;

    // How far past an edge of the screen a plate's point may be while some of the plate still shows, as a
    // share of the screen. The plate stands over its point, so the top edge has none.
    constexpr float kPastSide = 0.08f;
    constexpr float kPastFoot = 0.08f;

    // From where the game looks at an actor (about the top of its head) up to the plate's foot: 30 units stood
    // too far over the head, and 8 sat on it.
    constexpr float kOverLook = 18.0f;
    constexpr float kOverBound = 6.0f;    // from the top of an actor's bound up to the same
    constexpr float kLookTrust = 1500.0f;  // a looking-at point farther than this from the actor is not believed
    constexpr float kHeight = 128.0f;     // the height used for an actor whose own is not believable

    constexpr int kMissesToHide = 2;  // in a row, before a plate goes: one stray answer does not blink it

    struct Vec3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    [[nodiscard]] inline float Distance(const Vec3& a_from, const Vec3& a_to)
    {
        const float x = a_to.x - a_from.x;
        const float y = a_to.y - a_from.y;
        const float z = a_to.z - a_from.z;
        return std::sqrt(x * x + y * y + z * z);
    }

    // When floating bars appear on actors within reach:
    //   kDefault  enemies once in combat; allies, neutral NPCs and wildlife in combat or under the crosshair
    //   kAlways   every nearby living actor in reach
    //   kCombat   anyone actively in combat with or alongside the player
    //   kHostile  only hostile enemies in combat (never friendly NPCs, guards, followers or passive wildlife)
    enum class ShowMode
    {
        kDefault,
        kAlways,
        kCombat,
        kHostile,
    };

    [[nodiscard]] constexpr ShowMode ParseShowMode(std::string_view a_mode)
    {
        if (a_mode == "always") {
            return ShowMode::kAlways;
        }
        if (a_mode == "combat") {
            return ShowMode::kCombat;
        }
        if (a_mode == "hostile") {
            return ShowMode::kHostile;
        }
        return ShowMode::kDefault;
    }

    struct Filter
    {
        ShowMode mode = ShowMode::kDefault;
        bool     followers = true;
    };

    // One actor as the game has it when the plates are chosen.
    struct Who
    {
        float distance = 0.0f;  // from the player
        bool  alive = true;
        bool  loaded = true;   // its 3D is loaded
        bool  player = false;
        bool  hostile = false;  // will attack the player (enemy)
        bool  combat = false;   // in combat with the player (or player's combat side)
        bool  aimed = false;    // the crosshair is on it
        bool  teammate = false; // follower / player teammate
        bool  pinned = false;   // explicitly added via TrueHUD AddActorInfoBar()
    };

    // Whether an actor gets a floating health bar under a_filter.
    [[nodiscard]] inline bool Wanted(const Who& a_who, Filter a_filter = {})
    {
        if (!a_who.alive || !a_who.loaded || a_who.player || !std::isfinite(a_who.distance) || a_who.distance > kReach) {
            return false;
        }
        if (a_who.pinned) {
            return true;
        }
        if (a_who.teammate && !a_filter.followers) {
            return false;
        }
        switch (a_filter.mode) {
            case ShowMode::kAlways:
                return true;
            case ShowMode::kCombat:
                return a_who.combat;
            case ShowMode::kHostile:
                return a_who.hostile && a_who.combat;
            case ShowMode::kDefault:
            default:
                if (a_who.hostile) {
                    return a_who.combat;
                }
                return a_who.combat || a_who.aimed;
        }
    }

    // The actors to follow, as places in a_all: the aimed one first, then the nearest, kMostTracked at most.
    [[nodiscard]] inline std::vector<std::size_t> Choose(const std::vector<Who>& a_all, Filter a_filter = {})
    {
        std::vector<std::size_t> chosen;
        for (std::size_t i = 0; i < a_all.size(); ++i) {
            if (Wanted(a_all[i], a_filter)) {
                chosen.push_back(i);
            }
        }
        std::ranges::stable_sort(chosen, [&](std::size_t a_left, std::size_t a_right) {
            const Who& left = a_all[a_left];
            const Who& right = a_all[a_right];
            return left.aimed != right.aimed ? left.aimed : left.distance < right.distance;
        });
        if (chosen.size() > kMostTracked) {
            chosen.resize(kMostTracked);
        }
        return chosen;
    }

    // The light a plate is set in:
    //   "foe"     ruby red for someone who will attack the player (never a teammate)
    //   "passive" cool gray for non-aggressive animals (deer, rabbits, foxes, livestock, calm wildlife)
    //   "friend"  emerald green for allies, teammates, and friendly NPCs
    [[nodiscard]] constexpr std::string_view Tone(bool a_hostile, bool a_teammate, bool a_passiveAnimal = false)
    {
        if (a_teammate) {
            return "friend";
        }
        if (a_hostile) {
            return "foe";
        }
        return a_passiveAnimal ? "passive" : "friend";
    }

    // The point a plate stands on: clear of the actor's head.
    //   a_feet    where the actor is
    //   a_look    where the game says to look at the actor: its head, when the game knows one
    //   a_height  how tall the actor's bound is
    // The looking-at point follows the head as it moves. When it cannot be believed, the plate stands over the
    // top of the bound instead.
    [[nodiscard]] inline Vec3 Above(const Vec3& a_feet, const Vec3& a_look, float a_height)
    {
        const bool known = std::isfinite(a_look.x) && std::isfinite(a_look.y) && std::isfinite(a_look.z);
        if (known && Distance(a_feet, a_look) <= kLookTrust && (a_look.x != 0.0f || a_look.y != 0.0f || a_look.z != 0.0f)) {
            return { a_look.x, a_look.y, a_look.z + kOverLook };
        }
        const float height = std::isfinite(a_height) && a_height >= 16.0f && a_height <= kLookTrust ? a_height : kHeight;
        return { a_feet.x, a_feet.y, a_feet.z + height + kOverBound };
    }

    // How large a plate is drawn: its own size at kFullSizeAt, smaller farther off and a little larger nearer.
    // It falls with the cube root of the distance, far slower than the world does, so a plate far off can still
    // be read.
    [[nodiscard]] inline float Scale(float a_distance)
    {
        if (!std::isfinite(a_distance) || a_distance <= 1.0f) {
            return kLargest;
        }
        return std::clamp(std::cbrt(kFullSizeAt / a_distance), kSmallest, kLargest);
    }

    // Where a plate is drawn.
    struct Spot
    {
        float x = 0.0f;      // of the plate's point, as a share of the screen's width from its left edge
        float y = 0.0f;      // and of its height from its top edge
        float scale = 1.0f;
        bool  barOnly = false;  // too far off to read: the bar alone
    };

    // From what the camera says of a plate's point to where the plate is drawn, or nothing when it is not on
    // the screen.
    //   a_front     the point is in front of the camera
    //   a_x, a_y    where the camera puts it: shares of the view, x from the left edge and y from the bottom
    //   a_distance  from the camera to the point
    //   a_aimed     the crosshair is on the actor: its plate is whole however far off it is
    [[nodiscard]] inline std::optional<Spot> Place(bool a_front, float a_x, float a_y, float a_distance, bool a_aimed)
    {
        if (!a_front || !std::isfinite(a_x) || !std::isfinite(a_y) || !std::isfinite(a_distance)) {
            return std::nullopt;
        }
        const float y = 1.0f - a_y;
        if (a_x < -kPastSide || a_x > 1.0f + kPastSide || y < 0.0f || y > 1.0f + kPastFoot) {
            return std::nullopt;
        }
        return Spot{ a_x, y, Scale(a_distance), !a_aimed && a_distance > kFarFrom };
    }

    // Cuts the plates on the screen to kMostPlates: the aimed one, then the nearest. What is left is in the
    // order of the actors' ids, so the same plates make the same message whoever is nearest.
    // A plate is anything with an id, a distance and aimed.
    template <class Plate>
    void Keep(std::vector<Plate>& a_plates)
    {
        if (a_plates.size() > kMostPlates) {
            std::ranges::stable_sort(a_plates, [](const Plate& a_left, const Plate& a_right) {
                return a_left.aimed != a_right.aimed ? a_left.aimed : a_left.distance < a_right.distance;
            });
            a_plates.resize(kMostPlates);
        }
        std::ranges::sort(a_plates, {}, &Plate::id);
    }

    // How full a bar is, 0 to 1.
    [[nodiscard]] inline float Share(float a_value, float a_most)
    {
        if (!std::isfinite(a_value) || !std::isfinite(a_most) || a_most <= 0.0f) {
            return 0.0f;
        }
        return std::clamp(a_value / a_most, 0.0f, 1.0f);
    }

    // A number cut to a_places after the point: a message of short numbers, and a plate that has not moved
    // makes the same message again.
    [[nodiscard]] inline double Rounded(float a_value, int a_places)
    {
        const double by = std::pow(10.0, a_places);
        return std::round(static_cast<double>(a_value) * by) / by + 0.0;  // the sum makes a zero below nothing plain zero
    }

    // Who the player can see. Asking the game costs rays through the world, so only a few actors are asked
    // about each frame, in turn, and the last answer for each is remembered here until its turn comes again.
    class Sight
    {
    public:
        // The actors to ask about now: a_most of a_ids, those never asked about first and then those asked
        // about longest ago. Among equals, the order of a_ids.
        [[nodiscard]] std::vector<std::uint32_t> Due(const std::vector<std::uint32_t>& a_ids, std::size_t a_most) const
        {
            std::vector<std::uint32_t> due = a_ids;
            std::ranges::stable_sort(due, {}, [this](std::uint32_t a_id) {
                const Answer* answer = Find(a_id);
                return answer ? answer->asked : 0;
            });
            if (due.size() > a_most) {
                due.resize(a_most);
            }
            return due;
        }

        // The game's answer for a_id.
        void Note(std::uint32_t a_id, bool a_seen)
        {
            auto answer = std::ranges::find(_answers, a_id, &Answer::id);
            if (answer == _answers.end()) {
                answer = _answers.insert(answer, Answer{ .id = a_id });
            }
            answer->asked = ++_turn;
            answer->misses = a_seen ? 0 : (std::min)(answer->misses + 1, kMissesToHide);
        }

        // Whether a_id's plate may be drawn: it has been seen, and not missed kMissesToHide times in a row
        // since. An actor not asked about yet has none, so no plate shows through a wall while its turn comes.
        [[nodiscard]] bool Shows(std::uint32_t a_id) const
        {
            const Answer* answer = Find(a_id);
            return answer && answer->misses < kMissesToHide;
        }

        // Forgets every actor not in a_ids.
        void Keep(const std::vector<std::uint32_t>& a_ids)
        {
            std::erase_if(_answers, [&](const Answer& a_answer) { return std::ranges::find(a_ids, a_answer.id) == a_ids.end(); });
        }

        void Clear() { _answers.clear(); }

    private:
        struct Answer
        {
            std::uint32_t id = 0;
            std::uint64_t asked = 0;  // the turn it was last asked about: 1 or more
            int           misses = kMissesToHide;  // answers of "not seen" in a row: hidden until it is seen once
        };

        [[nodiscard]] const Answer* Find(std::uint32_t a_id) const
        {
            const auto at = std::ranges::find(_answers, a_id, &Answer::id);
            return at == _answers.end() ? nullptr : &*at;
        }

        std::vector<Answer> _answers;
        std::uint64_t       _turn = 0;
    };
}
