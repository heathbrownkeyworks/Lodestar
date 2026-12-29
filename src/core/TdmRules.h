#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>

// Pure geometry and state rules for True Directional Movement (TDM) target-lock reticle placement.
// No game or Windows headers so Catch2 unit tests exercise this directly.
namespace Lodestar::TdmRules
{
    constexpr float kAnchorTrust = 1500.0f;  // a bone or looking-at point farther than this from feet is ignored
    constexpr float kDefaultHeight = 128.0f;
    constexpr float kFullSizeAt = 700.0f;
    constexpr float kSmallest = 0.72f;
    constexpr float kLargest = 1.15f;
    constexpr float kScreenMargin = 0.05f;

    struct Vec3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    [[nodiscard]] inline bool Finite(const Vec3& a_point)
    {
        return std::isfinite(a_point.x) && std::isfinite(a_point.y) && std::isfinite(a_point.z);
    }

    [[nodiscard]] inline bool NonZero(const Vec3& a_point)
    {
        return a_point.x != 0.0f || a_point.y != 0.0f || a_point.z != 0.0f;
    }

    [[nodiscard]] inline float Distance(const Vec3& a_from, const Vec3& a_to)
    {
        const float dx = a_to.x - a_from.x;
        const float dy = a_to.y - a_from.y;
        const float dz = a_to.z - a_from.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    // World point where the target-lock reticle anchors on an actor:
    //   1. Torso/chest bone if valid and plausibly near the actor's feet.
    //   2. 65% of the way from feet to looking-at point (chest level) if looking-at is plausible.
    //   3. 60% of the actor's height above feet (or kDefaultHeight if height is implausible).
    [[nodiscard]] inline Vec3 AnchorPoint(
        const Vec3&                a_feet,
        const Vec3&                a_look,
        float                      a_height,
        const std::optional<Vec3>& a_bone)
    {
        if (a_bone && Finite(*a_bone) && NonZero(*a_bone) && Distance(a_feet, *a_bone) <= kAnchorTrust) {
            return *a_bone;
        }
        if (Finite(a_look) && NonZero(a_look) && Distance(a_feet, a_look) <= kAnchorTrust) {
            return {
                a_feet.x + (a_look.x - a_feet.x) * 0.65f,
                a_feet.y + (a_look.y - a_feet.y) * 0.65f,
                a_feet.z + (a_look.z - a_feet.z) * 0.65f,
            };
        }
        const float height = std::isfinite(a_height) && a_height >= 16.0f && a_height <= kAnchorTrust ? a_height : kDefaultHeight;
        return { a_feet.x, a_feet.y, a_feet.z + height * 0.6f };
    }

    // Cube-root distance scaling so the lock reticle stays legible at bow range without growing huge up close.
    [[nodiscard]] inline float Scale(float a_distance)
    {
        if (!std::isfinite(a_distance) || a_distance <= 1.0f) {
            return kLargest;
        }
        return std::clamp(std::cbrt(kFullSizeAt / a_distance), kSmallest, kLargest);
    }

    struct ReticleSpot
    {
        float x = 0.0f;      // 0..1 from left edge
        float y = 0.0f;      // 0..1 from top edge
        float scale = 1.0f;
    };

    // Converts camera WorldPtToScreenPt3 output (x from left, y from bottom) to top-left screen shares,
    // or std::nullopt when behind the camera or off-screen.
    [[nodiscard]] inline std::optional<ReticleSpot> PlaceReticle(bool a_front, float a_x, float a_y, float a_distance)
    {
        if (!a_front || !std::isfinite(a_x) || !std::isfinite(a_y) || !std::isfinite(a_distance)) {
            return std::nullopt;
        }
        const float y = 1.0f - a_y;
        if (a_x < -kScreenMargin || a_x > 1.0f + kScreenMargin || y < -kScreenMargin || y > 1.0f + kScreenMargin) {
            return std::nullopt;
        }
        return ReticleSpot{ a_x, y, Scale(a_distance) };
    }

    [[nodiscard]] constexpr std::string_view Tone(bool a_hostile, bool a_teammate)
    {
        if (a_teammate) {
            return "friend";
        }
        return a_hostile ? "foe" : "calm";
    }

    [[nodiscard]] inline int QuantizeCoord(float a_share)
    {
        return static_cast<int>(std::lround(a_share * 2000.0f));
    }

    [[nodiscard]] inline int QuantizeScale(float a_scale)
    {
        return static_cast<int>(std::lround(a_scale * 1000.0f));
    }
}
