#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace Lodestar::Lockpicking::Model
{
    struct Difficulty
    {
        std::string_view id;
        std::string_view label;
        std::string_view gem;
    };

    // Maps Skyrim's LOCK_LEVEL (0..4) to display id, label, and gemstone name.
    [[nodiscard]] Difficulty DifficultyOf(std::int32_t a_level);

    // Clamps pick angle to Skyrim's [-90, +90] range (degrees from 12 o'clock).
    [[nodiscard]] double ClampPickAngle(float a_angle);

    // Clamps lock cylinder rotation magnitude to [0, 90] degrees (handles either sign convention).
    [[nodiscard]] double ClampLockAngle(float a_angle);

    // Computes normalized pick stress in [0, 1] from elapsed strain seconds and pickBreakSeconds budget.
    [[nodiscard]] double ComputeStress(double a_elapsedStrainSeconds, float a_breakBudgetSeconds);

    struct SampleInput
    {
        float         pickBreakSeconds = 2.1f;  // Skyrim's per-lock/skill total break duration budget (e.g. 2.1s Novice)
        float         fallbackMaxBreakSec = 0.55f;
        double        dtSeconds = 0.0;          // Frame delta time in seconds (>= 0)
        double        lockDeg = 0.0;
        std::uint32_t brokenCount = 0;
        bool          init3D = true;
        bool          inIntro = false;
        bool          inBreakAnim = false;
        bool          turningLock = false;      // LockpickingMenu::unk10A (player actively pressing Turn Lock)
        bool          tensionSound = false;     // pickTensionSound state == kPlaying
        bool          skeletonKey = false;
        bool          unlocked = false;
    };

    struct DamageState
    {
        double stress = 0.0;      // 0..1 accumulated wear on the active pick
        bool   straining = false; // true ONLY while actively forcing the lock against resistance
    };

    // Tracks active straining and accumulated pick damage smoothly across frames.
    class PickDamageTracker
    {
    public:
        void Reset();
        [[nodiscard]] DamageState Update(const SampleInput& a_in);

    private:
        void ResetForNewPick();

        std::uint32_t m_lastBrokenCount = 0;
        bool          m_sawBreakAnim = false;
        double        m_elapsedStrainSec = 0.0;
        double        m_stress = 0.0;
    };

    // Human-readable tactile status caption for the stress meter.
    [[nodiscard]] std::string_view StressLabel(double a_stress, bool a_straining, double a_lockDeg,
        bool a_skeletonKey, bool a_unlocked);

    // Quantized per-frame state used to skip redundant JSON updates when nothing moved.
    struct QuantizedFrame
    {
        int           pickDeciDeg = 0;  // 0.2 deg steps
        int           lockDeciDeg = 0;  // 0.2 deg steps
        int           stressPct = 0;    // 0..100
        bool          straining = false;
        std::int32_t  picks = 0;
        std::uint32_t broken = 0;
        bool          unlocked = false;
        bool          crime = false;
        bool          skeletonKey = false;
        int           skill = 0;
        int           xpPct = 0;
        bool          gamepad = false;
        bool          showDegrees = true;
        bool          hide3D = true;

        bool operator==(const QuantizedFrame&) const = default;
    };

    [[nodiscard]] QuantizedFrame Quantize(double a_pickDeg, double a_lockDeg, double a_stress, bool a_straining,
        std::int32_t a_picks, std::uint32_t a_broken, bool a_unlocked, bool a_crime, bool a_skeletonKey, int a_skill,
        double a_xpProgress, bool a_gamepad, bool a_showDegrees, bool a_hide3D);
}
