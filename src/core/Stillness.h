#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// Whether the player stands still: neither moving nor turning the camera, and not ready for a fight. The
// compass and the crosshair fade away while the player stands still, for a clear screen, and come back at
// the first step or turn (docs/contracts/compass.md, docs/contracts/hud.md).
//
// A Magelight page hears no gameplay input, so the plugin watches: once a frame it reads where the player
// stands and which way the camera looks, and counts the time both have stayed where they were. The rule is
// here with no game headers, so the unit tests build it on its own; the reading is in Stillness.cpp.
namespace Lodestar::Stillness
{
    // Seconds with nothing moving before the player counts as still.
    inline constexpr double kHold = 4.0;

    // How far the player may drift, in game units, and the camera turn, in degrees, and still count as
    // standing still: a breath of the idle animation, the first-person head's sway, a nudge from a door.
    // A walk covers the step in a tenth of a second; the slowest turn of the stick covers the angle in
    // well under a second.
    inline constexpr double kStep = 8.0;
    inline constexpr double kTurn = 1.5;

    // The most of one frame counted: a frame after a load screen or a hitch is not seconds of standing.
    inline constexpr double kLongest = 0.25;

    struct Pose
    {
        std::array<float, 3> at{};                                 // where the player stands
        std::array<float, 9> turn{ 1, 0, 0, 0, 1, 0, 0, 0, 1 };    // the camera's rotation in the world, row by row
    };

    // The angle, in degrees, of the turn that takes one rotation to the other: from the trace of the one's
    // transpose times the other, which is the sum of their entries multiplied pairwise.
    [[nodiscard]] inline double Between(const std::array<float, 9>& a_from, const std::array<float, 9>& a_to)
    {
        double trace = 0.0;
        for (std::size_t i = 0; i < 9; ++i) {
            trace += static_cast<double>(a_from[i]) * static_cast<double>(a_to[i]);
        }
        if (!std::isfinite(trace)) {
            return 180.0;
        }
        const double cosine = std::clamp((trace - 1.0) / 2.0, -1.0, 1.0);
        return std::acos(cosine) * 180.0 / 3.14159265358979323846;
    }

    [[nodiscard]] inline double Distance(const std::array<float, 3>& a_from, const std::array<float, 3>& a_to)
    {
        const double x = static_cast<double>(a_to[0]) - a_from[0];
        const double y = static_cast<double>(a_to[1]) - a_from[1];
        const double z = static_cast<double>(a_to[2]) - a_from[2];
        const double d = std::sqrt(x * x + y * y + z * z);
        return std::isfinite(d) ? d : kStep * 2.0;
    }

    // Counts how long the player has stood still. The pose is measured against where the stillness began,
    // not the last frame, so a slow drift adds up to a step and a sway that comes back never does.
    class Watch
    {
    public:
        // One frame of play: a_seconds since the last, the pose now, and whether the player is ready for a
        // fight (in combat, sneaking, a weapon or a spell out), which keeps the compass and crosshair up.
        void Sample(const Pose& a_pose, double a_seconds, bool a_engaged)
        {
            if (!m_anchored || a_engaged || Distance(m_anchor.at, a_pose.at) > kStep || Between(m_anchor.turn, a_pose.turn) > kTurn) {
                m_anchor = a_pose;
                m_anchored = true;
                m_quiet = 0.0;
                return;
            }
            if (std::isfinite(a_seconds) && a_seconds > 0.0) {
                m_quiet = (std::min)(m_quiet + (std::min)(a_seconds, kLongest), kHold);
            }
        }

        // Starts over: the next sample is where the stillness begins.
        void Reset()
        {
            m_anchored = false;
            m_quiet = 0.0;
        }

        [[nodiscard]] bool Still() const { return m_quiet >= kHold; }

    private:
        Pose   m_anchor;
        bool   m_anchored = false;
        double m_quiet = 0.0;  // seconds stood still, up to kHold
    };

    // Game side (Stillness.cpp). A surface that sends the stillness Uses the watch while it is on, and Unuses
    // it when it goes off; the watch reads the game once a frame while anyone uses it. Game thread.
    void Use();
    void Unuse();

    // The player has stood still for kHold seconds. False while nobody uses the watch.
    [[nodiscard]] bool Still();
}
