#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

// Pure math and clamping rules for independent mouse head movement in RaceMenu (both via native
// AIProcess headtracking and via direct neck/head bone rotation when Hold Still freezes the anim
// graph). No game headers so the unit tests build it directly.
namespace Lodestar::RaceMenu::HeadLookRules
{
    struct HeadLookState
    {
        float yaw = 0.0f;    // [-1, +1]: negative = character's left (screen-right when facing camera)
        float pitch = 0.0f;  // [-1, +1]: positive = look up
    };

    struct Vec3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    struct Mat3
    {
        float m[3][3]{};
    };

    inline constexpr float kSensX = 1.0f / 450.0f;
    inline constexpr float kSensY = 1.0f / 300.0f;
    inline constexpr float kTargetMaxYawRad = 2.0943951f;    // 120 deg (matches vanilla RaceSexMenu::ProcessMouseMove)
    inline constexpr float kTargetMaxPitchRad = 0.5235988f;  // 30 deg (matches vanilla RaceSexMenu::ProcessMouseMove)
    inline constexpr float kTargetDistance = 50.0f;          // matches vanilla RaceSexMenu::ProcessMouseMove
    inline constexpr float kBoneMaxYawRad = 1.2217305f;      // 70 deg anatomical neck+head limit under Hold Still
    inline constexpr float kBoneMaxPitchRad = 0.5235988f;    // 30 deg pitch limit under Hold Still
    inline constexpr float kNeckShare = 0.35f;

    [[nodiscard]] constexpr HeadLookState Step(HeadLookState a_now, float a_dx, float a_dy)
    {
        return {
            .yaw = std::clamp(a_now.yaw - a_dx * kSensX, -1.0f, 1.0f),
            .pitch = std::clamp(a_now.pitch - a_dy * kSensY, -1.0f, 1.0f),
        };
    }

    // Target offset in actor-local space (+Y forward, +X right, +Z up).
    [[nodiscard]] inline Vec3 LocalTargetOffset(HeadLookState a_state)
    {
        const float yawRad = std::clamp(a_state.yaw, -1.0f, 1.0f) * kTargetMaxYawRad;
        const float pitchRad = std::clamp(a_state.pitch, -1.0f, 1.0f) * kTargetMaxPitchRad;
        const float cp = std::cos(pitchRad);
        return {
            .x = cp * std::sin(yawRad) * kTargetDistance,
            .y = cp * std::cos(yawRad) * kTargetDistance,
            .z = std::sin(pitchRad) * kTargetDistance,
        };
    }

    // Row-major Rz(-a_yawRad) * Rx(+a_pitchRad), mapping (0, 1, 0) to
    // (cos(pitch) * sin(yaw), cos(pitch) * cos(yaw), sin(pitch)).
    [[nodiscard]] inline Mat3 ActorDeltaMatrix(float a_yawRad, float a_pitchRad)
    {
        const float cy = std::cos(a_yawRad);
        const float sy = std::sin(a_yawRad);
        const float cp = std::cos(a_pitchRad);
        const float sp = std::sin(a_pitchRad);
        return Mat3{ {
            { cy, sy * cp, -sy * sp },
            { -sy, cy * cp, -cy * sp },
            { 0.0f, sp, cp },
        } };
    }

    // Returns {deltaYawRad, deltaPitchRad} relative to a_origin so Hold Still toggles preserve
    // the current pose and resetting to {0, 0} returns frozen bones cleanly to straight ahead.
    [[nodiscard]] constexpr std::pair<float, float> BoneDeltaAngles(HeadLookState a_current, HeadLookState a_origin)
    {
        const float yawRad = (std::clamp(a_current.yaw, -1.0f, 1.0f) - std::clamp(a_origin.yaw, -1.0f, 1.0f)) * kBoneMaxYawRad;
        const float pitchRad = (std::clamp(a_current.pitch, -1.0f, 1.0f) - std::clamp(a_origin.pitch, -1.0f, 1.0f)) * kBoneMaxPitchRad;
        return { yawRad, pitchRad };
    }

    // Computes row-major Rz(a_degrees) * a_base for turning the character root around the world Z axis.
    [[nodiscard]] inline std::array<float, 9> ApplyYawDegrees(const std::array<float, 9>& a_base, double a_degrees)
    {
        constexpr double kPi = 3.14159265358979323846;
        const double     a = a_degrees * kPi / 180.0;
        const double     c = std::cos(a);
        const double     s = std::sin(a);
        const double     rz[9]{ c, -s, 0.0, s, c, 0.0, 0.0, 0.0, 1.0 };
        std::array<float, 9> out{};
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                double sum = 0.0;
                for (int k = 0; k < 3; ++k) {
                    sum += rz[row * 3 + k] * static_cast<double>(a_base[static_cast<std::size_t>(k * 3 + col)]);
                }
                out[static_cast<std::size_t>(row * 3 + col)] = static_cast<float>(sum);
            }
        }
        return out;
    }

    // Converts a base heading angle (Skyrim's clockwise data.angle.z in radians) and a signed RMB turn
    // offset (counter-clockwise degrees, matching ApplyYawDegrees) into a normalized heading in [0, 2*pi).
    [[nodiscard]] inline float TurnedHeadingRadians(float a_baseAngleZ, double a_turnedDegrees)
    {
        constexpr double kPi = 3.14159265358979323846;
        constexpr double kTwoPi = 2.0 * kPi;
        double           angle = static_cast<double>(a_baseAngleZ) - a_turnedDegrees * (kPi / 180.0);
        angle = std::fmod(angle, kTwoPi);
        if (angle < 0.0) {
            angle += kTwoPi;
        }
        return static_cast<float>(angle);
    }
}
