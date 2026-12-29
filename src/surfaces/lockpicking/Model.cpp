#include "surfaces/lockpicking/Model.h"

#include <algorithm>
#include <cmath>

namespace Lodestar::Lockpicking::Model
{
    Difficulty DifficultyOf(std::int32_t a_level)
    {
        switch (a_level) {
        case 0:
            return { "novice", "Novice", "novice" };
        case 1:
            return { "apprentice", "Apprentice", "apprentice" };
        case 2:
            return { "adept", "Adept", "adept" };
        case 3:
            return { "expert", "Expert", "expert" };
        case 4:
            return { "master", "Master", "master" };
        default:
            return { "adept", "Locked", "adept" };
        }
    }

    double ClampPickAngle(float a_angle)
    {
        if (!std::isfinite(a_angle)) {
            return 0.0;
        }
        const double clamped = std::clamp(static_cast<double>(a_angle), -90.0, 90.0);
        return std::round(clamped * 10.0) / 10.0;
    }

    namespace
    {
        bool IsValidBreakSeconds(float a_sec)
        {
            return std::isfinite(a_sec) && a_sec >= -0.05f && a_sec <= 30.0f;
        }
    }

    double ClampLockAngle(float a_angle)
    {
        if (!std::isfinite(a_angle)) {
            return 0.0;
        }
        const double clamped = std::clamp(std::abs(static_cast<double>(a_angle)), 0.0, 90.0);
        return std::round(clamped * 10.0) / 10.0;
    }

    double ComputeStress(double a_elapsedStrainSeconds, float a_breakBudgetSeconds)
    {
        if (!std::isfinite(a_elapsedStrainSeconds) || a_elapsedStrainSeconds <= 0.0) {
            return 0.0;
        }
        const double budget = IsValidBreakSeconds(a_breakBudgetSeconds) && a_breakBudgetSeconds > 0.05f
                                  ? static_cast<double>(a_breakBudgetSeconds)
                                  : 0.55;
        const double ratio = std::clamp(a_elapsedStrainSeconds / budget, 0.0, 1.0);
        return std::round(ratio * 100.0) / 100.0;
    }

    void PickDamageTracker::Reset()
    {
        m_lastBrokenCount = 0;
        m_sawBreakAnim = false;
        ResetForNewPick();
    }

    void PickDamageTracker::ResetForNewPick()
    {
        m_elapsedStrainSec = 0.0;
        m_stress = 0.0;
    }

    DamageState PickDamageTracker::Update(const SampleInput& a_in)
    {
        if (a_in.unlocked) {
            return { .stress = 0.0, .straining = false };
        }

        if (a_in.brokenCount > m_lastBrokenCount) {
            m_lastBrokenCount = a_in.brokenCount;
            m_sawBreakAnim = false;
            ResetForNewPick();
        } else if (a_in.brokenCount < m_lastBrokenCount) {
            m_lastBrokenCount = a_in.brokenCount;
        }

        if (a_in.inBreakAnim) {
            m_sawBreakAnim = true;
            return { .stress = a_in.skeletonKey ? 0.0 : 1.0, .straining = false };
        }

        if (m_sawBreakAnim && a_in.inIntro) {
            m_sawBreakAnim = false;
            ResetForNewPick();
        }

        // During 3D initialization or fresh-pick intro animation, pick is steady at 0%.
        if (!a_in.init3D || a_in.inIntro) {
            return { .stress = 0.0, .straining = false };
        }

        // Actively straining ONLY while the player is holding Turn Lock (unk10A) AND Skyrim's
        // tension loop is in kPlaying state (cylinder jammed against resistance).
        const bool straining = a_in.turningLock && a_in.tensionSound;

        if (a_in.skeletonKey) {
            m_stress = 0.0;
        } else if (straining) {
            const double dt = (std::isfinite(a_in.dtSeconds) && a_in.dtSeconds > 0.0)
                                  ? (std::min)(a_in.dtSeconds, 0.25)
                                  : 0.0;
            m_elapsedStrainSec += dt;
            const float budget = IsValidBreakSeconds(a_in.pickBreakSeconds) && a_in.pickBreakSeconds > 0.05f
                                     ? a_in.pickBreakSeconds
                                     : a_in.fallbackMaxBreakSec;
            // Cap below 0.99 until Skyrim actually triggers pickBreak so the bar doesn't sit at 100% before snapping.
            m_stress = (std::min)(0.99, ComputeStress(m_elapsedStrainSec, budget));
        }

        return { .stress = m_stress, .straining = straining };
    }

    std::string_view StressLabel(double a_stress, bool a_straining, double a_lockDeg,
        bool a_skeletonKey, bool a_unlocked)
    {
        if (a_unlocked) {
            return "Lock Opened";
        }
        if (a_skeletonKey) {
            return a_straining ? "Resistance — Adjust Pick" : "Skeleton Key — Unbreakable";
        }
        if (a_straining) {
            if (a_stress >= 0.72) {
                return "Critical — Pick Bending!";
            }
            if (a_stress >= 0.32) {
                return "Straining";
            }
            return "Resistance";
        }
        if (a_lockDeg > 2.0) {
            return "Turning Cylinder";
        }
        if (a_stress >= 0.72) {
            return "Fragile — Almost Snapped";
        }
        if (a_stress >= 0.32) {
            return "Worn";
        }
        return "Steady";
    }

    QuantizedFrame Quantize(double a_pickDeg, double a_lockDeg, double a_stress, bool a_straining,
        std::int32_t a_picks, std::uint32_t a_broken, bool a_unlocked, bool a_crime, bool a_skeletonKey, int a_skill,
        double a_xpProgress, bool a_gamepad, bool a_showDegrees, bool a_hide3D)
    {
        return QuantizedFrame{
            .pickDeciDeg = static_cast<int>(std::lround(a_pickDeg * 5.0)),
            .lockDeciDeg = static_cast<int>(std::lround(a_lockDeg * 5.0)),
            .stressPct = static_cast<int>(std::lround(std::clamp(a_stress, 0.0, 1.0) * 100.0)),
            .straining = a_straining,
            .picks = a_picks,
            .broken = a_broken,
            .unlocked = a_unlocked,
            .crime = a_crime,
            .skeletonKey = a_skeletonKey,
            .skill = a_skill,
            .xpPct = static_cast<int>(std::lround(std::clamp(a_xpProgress, 0.0, 1.0) * 100.0)),
            .gamepad = a_gamepad,
            .showDegrees = a_showDegrees,
            .hide3D = a_hide3D,
        };
    }
}
