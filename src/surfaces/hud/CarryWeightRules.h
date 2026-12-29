#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

// Pure carry-weight HUD widget rules (no RE/ or SKSE/ headers, unit tested in tests/CarryWeightTests.cpp).
namespace Lodestar::CarryWeightRules
{
    enum class Visibility
    {
        kAlways,
        kNear,
        kChange,
    };

    constexpr double kChangeShowSeconds = 4.0;
    constexpr double kGapResetSeconds = 2.0;

    struct Reading
    {
        double carried = 0.0;
        double max = 0.0;
        bool   still = false;
    };

    struct Config
    {
        Visibility visibility = Visibility::kAlways;
        int        thresholdPct = 75;
    };

    struct Watch
    {
        bool   seen = false;
        int    lastCarried = 0;
        int    lastMax = 0;
        double showUntil = -1e9;
        double lastNow = -1e9;
    };

    struct Output
    {
        int    carried = 0;
        int    max = 0;
        double ratio = 0.0;
        bool   warn = false;
        bool   over = false;
        bool   still = false;

        bool operator==(const Output&) const = default;
    };

    [[nodiscard]] inline Visibility ParseVisibility(std::string_view a_text)
    {
        if (a_text == "near") {
            return Visibility::kNear;
        }
        if (a_text == "change") {
            return Visibility::kChange;
        }
        return Visibility::kAlways;
    }

    [[nodiscard]] inline bool Shown(std::string_view a_mode)
    {
        return a_mode.empty() || a_mode == "All" || a_mode == "StealthMode" || a_mode == "Favor" || a_mode == "Swimming";
    }

    [[nodiscard]] inline std::optional<Output> Evaluate(Watch& a_watch, const Reading& a_in, const Config& a_cfg, double a_now)
    {
        if (!std::isfinite(a_now)) {
            return std::nullopt;
        }
        if (a_now - a_watch.lastNow > kGapResetSeconds) {
            a_watch.seen = false;
            a_watch.showUntil = -1e9;
        }
        a_watch.lastNow = a_now;

        const double carriedRaw = std::isfinite(a_in.carried) ? (std::max)(0.0, a_in.carried) : 0.0;
        const double maxRaw = std::isfinite(a_in.max) ? (std::max)(0.0, a_in.max) : 0.0;
        const int    carried = static_cast<int>(std::floor(carriedRaw + 0.5));
        const int    max = static_cast<int>(std::floor(maxRaw + 0.5));

        if (!a_watch.seen) {
            a_watch.seen = true;
            a_watch.lastCarried = carried;
            a_watch.lastMax = max;
        } else if (carried != a_watch.lastCarried || max != a_watch.lastMax) {
            a_watch.lastCarried = carried;
            a_watch.lastMax = max;
            a_watch.showUntil = a_now + kChangeShowSeconds;
        }

        const double ratio = maxRaw > 0.0 ? (carriedRaw / maxRaw) : (carriedRaw > 0.0 ? 1.0 : 0.0);
        const int    threshold = std::clamp(a_cfg.thresholdPct, 1, 100);
        const bool   over = maxRaw > 0.0 && carriedRaw > maxRaw;
        const bool   warn = !over && ratio * 100.0 >= static_cast<double>(threshold);

        bool visible = true;
        if (a_cfg.visibility == Visibility::kNear) {
            visible = warn || over;
        } else if (a_cfg.visibility == Visibility::kChange) {
            visible = over || a_now <= a_watch.showUntil;
        }
        if (!visible) {
            return std::nullopt;
        }

        return Output{
            .carried = carried,
            .max = max,
            .ratio = std::round(std::clamp(ratio, 0.0, 1.0) * 1000.0) / 1000.0,
            .warn = warn,
            .over = over,
            .still = !over && a_in.still,
        };
    }

    [[nodiscard]] inline std::string Format(const Output& a_out)
    {
        return nlohmann::json{
            { "carried", a_out.carried },
            { "max", a_out.max },
            { "ratio", a_out.ratio },
            { "warn", a_out.warn },
            { "over", a_out.over },
            { "still", a_out.still },
        }
            .dump();
    }
}
