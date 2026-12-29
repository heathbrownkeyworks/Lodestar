#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

// What the follower frame decides with no game in hand: how much of a ring is full, and the one message
// that tells the page who to draw. No game or host headers here, so the unit tests build it on their own.
namespace Lodestar::FollowerRules
{
    constexpr std::uint32_t kPlayer = 0x14;   // the player is in the party list but has no frame
    constexpr std::size_t   kFrostMost = 6;   // Frost Aperture shows up to 6 portraits; above that switches to Chalkline
    constexpr std::size_t   kMost = 20;       // Chalkline displays up to 20 followers (2 columns of 10)

    struct Member
    {
        std::uint32_t form = 0;
        std::string   name;
        std::string   file;  // the portrait, relative to Data\Magelight
        bool          nearby = false;  // loaded, so its health and magicka can be read
        bool          beast = false;
        std::string   raceId;  // the race's editor ID (NordRace), read near or away
        bool          talking = false;  // in conversation with the player, or speaking a line of their own
        float      health = 0, healthMax = 0, magicka = 0, magickaMax = 0;
    };

    // A ring's fill, 0..1 in two places. A value above zero never rounds down to empty, so a nearly dead
    // follower still shows a sliver. Anything unreadable counts as empty.
    double Share(float a_value, float a_max);

    // Which follower frame style is selected in settings ("frost" for Frost Aperture, "chalkline" for Chalkline).
    // Unknown or missing values fall back to "frost".
    [[nodiscard]] std::string Style(std::string_view a_style);

    // The active style rendered for a_count followers: Frost Aperture automatically switches to Chalkline
    // once the party grows past kFrostMost (6) so followers never crowd the notifications area.
    [[nodiscard]] std::string EffectiveStyle(std::string_view a_style, std::size_t a_count);

    // The JSON the page draws from, or "" when nobody is drawn. The player is skipped and the first kMost
    // others kept, in the order given. Health and magicka go only for members who are nearby; a member's
    // "talking" and "still" only when true.
    std::string Message(std::span<const Member> a_party, bool a_still, std::string_view a_style = "frost");

    // Whether the frame is drawn in a HUD mode: where the game draws its health bar, and in a conversation
    // too, so the one the player talks with can be lit.
    bool Shown(std::string_view a_mode);
}
