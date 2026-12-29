#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// Pure TrueHUD compatibility state & formatting rules (no game or SKSE headers, unit tested in
// tests/TrueHudTests.cpp).
namespace Lodestar::Core::TrueHudRules
{
    inline constexpr std::uint32_t kNoOwner = 0xFFFFFFFFu;

    enum class BarSlot : std::uint8_t
    {
        kHealth,
        kMagicka,
        kStamina,
        kSpecial,
    };

    enum class ColorKind : std::uint8_t
    {
        kBar,
        kPhantom,
        kBackground,
        kPenalty,
        kFlash,
    };

    enum class ControlResult : std::uint8_t
    {
        kOk,
        kNotOwner,
        kAlreadyGiven,
        kAlreadyTaken,
    };

    // Formats a 24-bit RGB hex color (ignoring upper byte) as "#rrggbb".
    [[nodiscard]] inline std::string HexColor(std::uint32_t a_rgb)
    {
        char buf[8]{};
        std::snprintf(buf, sizeof(buf), "#%06x", a_rgb & 0x00FFFFFFu);
        return std::string{ buf, 7 };
    }

    struct BarVisual
    {
        std::optional<std::uint32_t> bar;
        std::optional<std::uint32_t> phantom;
        std::optional<std::uint32_t> background;
        std::optional<std::uint32_t> penalty;
        std::optional<std::uint32_t> flash;
        std::uint64_t                flashSeq = 0;
        bool                         flashLong = false;

        [[nodiscard]] bool Any() const noexcept
        {
            return bar.has_value() || phantom.has_value() || background.has_value() || penalty.has_value() || flash.has_value() || flashSeq > 0;
        }

        bool operator==(const BarVisual&) const = default;
    };

    struct SpecialMetrics
    {
        int   value = 0;
        int   max = 0;
        float share = 0.0f;
        bool  visible = false;

        bool operator==(const SpecialMetrics&) const = default;
    };

    // Computes display metrics and visibility for a TrueHUD special resource bar.
    //   a_specialMode == false: 0 is resting (e.g. Valhalla Stun meter building 0 -> max).
    //   a_specialMode == true:  max is resting (e.g. Poise meter draining max -> 0).
    [[nodiscard]] inline SpecialMetrics EvaluateSpecial(float a_current, float a_max, bool a_specialMode, bool a_inCombat, bool a_alwaysShow = false)
    {
        if (!std::isfinite(a_current) || !std::isfinite(a_max) || a_max < 0.5f) {
            return {};
        }
        const float clamped = std::clamp(a_current, 0.0f, a_max);
        const int   maxInt = static_cast<int>(std::lround((std::min)(a_max, 1.0e9f)));
        const int   valInt = clamped <= 0.0f ? 0 : (std::min)(static_cast<int>(std::ceil(clamped)), maxInt);
        const float share = std::clamp(clamped / a_max, 0.0f, 1.0f);
        const bool  atRest = a_specialMode ? (clamped >= a_max - 0.001f) : (clamped <= 0.001f);
        return { valInt, maxInt, share, !atRest || a_inCombat || a_alwaysShow };
    }

    // Pure state store backing the TrueHUD API provider. Caller synchronizes concurrent access.
    class RegistryState
    {
    public:
        [[nodiscard]] ControlResult RequestTargetControl(std::uint32_t a_owner) noexcept
        {
            return RequestControl(_targetOwner, a_owner);
        }

        [[nodiscard]] ControlResult ReleaseTargetControl(std::uint32_t a_owner) noexcept
        {
            const auto res = ReleaseControl(_targetOwner, a_owner);
            if (res == ControlResult::kOk) {
                _target = 0;
                _softTarget = 0;
            }
            return res;
        }

        [[nodiscard]] std::uint32_t TargetOwner() const noexcept { return _targetOwner; }

        [[nodiscard]] ControlResult RequestSpecialControl(std::uint32_t a_owner) noexcept
        {
            return RequestControl(_specialOwner, a_owner);
        }

        [[nodiscard]] ControlResult ReleaseSpecialControl(std::uint32_t a_owner) noexcept
        {
            return ReleaseControl(_specialOwner, a_owner);
        }

        [[nodiscard]] std::uint32_t SpecialOwner() const noexcept { return _specialOwner; }

        [[nodiscard]] ControlResult SetTarget(std::uint32_t a_owner, std::uint32_t a_handle) noexcept
        {
            if (_targetOwner != a_owner) {
                return ControlResult::kNotOwner;
            }
            _target = a_handle;
            return ControlResult::kOk;
        }

        [[nodiscard]] ControlResult SetSoftTarget(std::uint32_t a_owner, std::uint32_t a_handle) noexcept
        {
            if (_targetOwner != a_owner) {
                return ControlResult::kNotOwner;
            }
            _softTarget = a_handle;
            return ControlResult::kOk;
        }

        [[nodiscard]] std::uint32_t Target() const noexcept { return _target; }
        [[nodiscard]] std::uint32_t SoftTarget() const noexcept { return _softTarget; }

        void AddInfoBar(std::uint32_t a_handle)
        {
            if (a_handle == 0) {
                return;
            }
            if (std::ranges::find(_pinnedInfoBars, a_handle) == _pinnedInfoBars.end()) {
                _pinnedInfoBars.push_back(a_handle);
            }
        }

        void RemoveInfoBar(std::uint32_t a_handle)
        {
            std::erase(_pinnedInfoBars, a_handle);
        }

        [[nodiscard]] bool HasPinnedInfoBar(std::uint32_t a_handle) const noexcept
        {
            return a_handle != 0 && std::ranges::find(_pinnedInfoBars, a_handle) != _pinnedInfoBars.end();
        }

        [[nodiscard]] const std::vector<std::uint32_t>& PinnedInfoBars() const noexcept { return _pinnedInfoBars; }

        void AddBoss(std::uint32_t a_handle)
        {
            if (a_handle == 0) {
                return;
            }
            if (std::ranges::find(_bosses, a_handle) == _bosses.end()) {
                _bosses.push_back(a_handle);
            }
        }

        void RemoveBoss(std::uint32_t a_handle)
        {
            std::erase(_bosses, a_handle);
        }

        [[nodiscard]] bool HasBoss(std::uint32_t a_handle) const noexcept
        {
            return a_handle != 0 && std::ranges::find(_bosses, a_handle) != _bosses.end();
        }

        [[nodiscard]] std::uint32_t PrimaryBoss() const noexcept
        {
            return _bosses.empty() ? 0u : _bosses.front();
        }

        [[nodiscard]] const std::vector<std::uint32_t>& Bosses() const noexcept { return _bosses; }

        void OverrideColor(std::uint32_t a_handle, BarSlot a_slot, ColorKind a_kind, std::uint32_t a_rgb)
        {
            if (a_handle == 0) {
                return;
            }
            auto& visual = _visuals[Key(a_handle, a_slot)];
            *ColorField(visual, a_kind) = a_rgb & 0x00FFFFFFu;
        }

        void RevertColor(std::uint32_t a_handle, BarSlot a_slot, ColorKind a_kind)
        {
            const auto it = _visuals.find(Key(a_handle, a_slot));
            if (it == _visuals.end()) {
                return;
            }
            ColorField(it->second, a_kind)->reset();
            if (!it->second.Any()) {
                _visuals.erase(it);
            }
        }

        void RecordFlash(std::uint32_t a_handle, BarSlot a_slot, bool a_long)
        {
            if (a_handle == 0) {
                return;
            }
            auto& visual = _visuals[Key(a_handle, a_slot)];
            visual.flashSeq = ++_flashCounter;
            visual.flashLong = a_long;
        }

        [[nodiscard]] BarVisual VisualOf(std::uint32_t a_handle, BarSlot a_slot) const
        {
            if (a_handle == 0) {
                return {};
            }
            const auto it = _visuals.find(Key(a_handle, a_slot));
            return it == _visuals.end() ? BarVisual{} : it->second;
        }

        // Clears per-save / per-actor state while preserving plugin control owners (mods do not
        // re-request control on every save load).
        void ClearSession()
        {
            _target = 0;
            _softTarget = 0;
            _pinnedInfoBars.clear();
            _bosses.clear();
            _visuals.clear();
        }

    private:
        [[nodiscard]] static constexpr std::uint64_t Key(std::uint32_t a_handle, BarSlot a_slot) noexcept
        {
            return (static_cast<std::uint64_t>(a_handle) << 8) | static_cast<std::uint64_t>(a_slot);
        }

        [[nodiscard]] static ControlResult RequestControl(std::uint32_t& a_slot, std::uint32_t a_owner) noexcept
        {
            if (a_slot != kNoOwner) {
                return a_slot == a_owner ? ControlResult::kAlreadyGiven : ControlResult::kAlreadyTaken;
            }
            a_slot = a_owner;
            return ControlResult::kOk;
        }

        [[nodiscard]] static ControlResult ReleaseControl(std::uint32_t& a_slot, std::uint32_t a_owner) noexcept
        {
            if (a_slot != a_owner) {
                return ControlResult::kNotOwner;
            }
            a_slot = kNoOwner;
            return ControlResult::kOk;
        }

        [[nodiscard]] static std::optional<std::uint32_t>* ColorField(BarVisual& a_visual, ColorKind a_kind) noexcept
        {
            switch (a_kind) {
            case ColorKind::kBar:
                return &a_visual.bar;
            case ColorKind::kPhantom:
                return &a_visual.phantom;
            case ColorKind::kBackground:
                return &a_visual.background;
            case ColorKind::kPenalty:
                return &a_visual.penalty;
            case ColorKind::kFlash:
                return &a_visual.flash;
            }
            return &a_visual.bar;
        }

        std::uint32_t                               _targetOwner = kNoOwner;
        std::uint32_t                               _specialOwner = kNoOwner;
        std::uint32_t                               _target = 0;
        std::uint32_t                               _softTarget = 0;
        std::vector<std::uint32_t>                  _pinnedInfoBars;
        std::vector<std::uint32_t>                  _bosses;
        std::unordered_map<std::uint64_t, BarVisual> _visuals;
        std::uint64_t                               _flashCounter = 0;
    };
}
