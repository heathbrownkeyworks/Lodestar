#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

// What the underwater oxygen / breath meter decides with no game in hand: max breath tracking, low-breath
// warning threshold, surfacing refill grace, and JSON message serialization. No game or host headers here,
// so unit tests build it on their own.
namespace Lodestar::OxygenRules
{
    constexpr double kDefaultMax = 20.0;     // fallback seconds when no GMST or above-water sample has been seen
    constexpr double kMaxBreath = 1.0e6;     // upper sanity bound preventing huge modded sentinels from overflowing int
    constexpr double kLowRatio = 0.25;       // <= 25% remaining triggers the crimson low-breath warning state
    constexpr double kGraceAfterFull = 0.65; // seconds to keep the full bar visible after surfacing so it fades cleanly
    constexpr double kGap = 1.0;             // frame gap (load screen) after which transient surfacing state resets

    struct Reading
    {
        bool   underwater = false;      // Actor::BOOL_BITS::kUnderwater
        double left = kDefaultMax;      // HighProcessData::breathTimer (seconds remaining)
        double gmstMax = kDefaultMax;   // fActorSwimBreathBase (fallback max breath)
        bool   waterbreathing = false;  // ActorValue::kWaterBreathing > 0
    };

    struct Watch
    {
        bool   active = false;
        bool   wasUnderwater = false;
        bool   hasMax = false;
        double max = kDefaultMax;
        double fullAt = -1e9;
        double at = -1e9;
    };

    struct Output
    {
        double part = 0.0;
        int    left = 0;
        int    max = 0;
        bool   low = false;
        bool   wb = false;
        bool   refilling = false;

        bool operator==(const Output&) const = default;
    };

    [[nodiscard]] inline bool Shown(std::string_view a_mode)
    {
        return a_mode.empty() || a_mode == "All" || a_mode == "Swimming" || a_mode == "StealthMode" || a_mode == "Favor";
    }

    [[nodiscard]] inline std::optional<Output> Evaluate(Watch& a_watch, const Reading& a_in, double a_now, bool a_showWaterbreathing)
    {
        if (!std::isfinite(a_now)) {
            return std::nullopt;
        }
        if (a_now - a_watch.at > kGap) {
            a_watch.active = false;
            a_watch.wasUnderwater = false;
            a_watch.fullAt = -1e9;
        }
        a_watch.at = a_now;

        const double gmst = std::isfinite(a_in.gmstMax) && a_in.gmstMax > 1.0 ? (std::min)(a_in.gmstMax, kMaxBreath) : kDefaultMax;
        if (!a_watch.hasMax || !std::isfinite(a_watch.max) || a_watch.max <= 1.0) {
            a_watch.max = gmst;
            a_watch.hasMax = true;
        }
        const bool   leftFinite = std::isfinite(a_in.left);
        const double rawLeft = leftFinite ? std::clamp(a_in.left, 0.0, kMaxBreath) : (a_in.underwater ? 0.0 : gmst);
        // Above water while idle (not refilling), Skyrim holds breathTimer at the player's true current maximum
        // breath (including modded breath extensions). While diving or refilling, only grow the ceiling upward.
        if (leftFinite) {
            if (!a_in.underwater && !a_watch.active && rawLeft > 1.0) {
                a_watch.max = (std::max)(gmst, rawLeft);
            } else if (rawLeft > a_watch.max) {
                a_watch.max = rawLeft;
            }
        }

        const double maxBreath = std::isfinite(a_watch.max) && a_watch.max > 1.0 ? (std::min)(a_watch.max, kMaxBreath) : kDefaultMax;
        const double left = std::clamp(rawLeft, 0.0, maxBreath);
        const double part = std::clamp(left / maxBreath, 0.0, 1.0);

        if (a_in.underwater) {
            a_watch.wasUnderwater = true;
            a_watch.fullAt = -1e9;
            if (a_in.waterbreathing && !a_showWaterbreathing) {
                a_watch.active = false;
                return std::nullopt;
            }
            a_watch.active = true;
        } else {
            if (!a_watch.active) {
                a_watch.wasUnderwater = false;
                return std::nullopt;
            }
            if (a_in.waterbreathing && !a_showWaterbreathing) {
                a_watch.active = false;
                a_watch.wasUnderwater = false;
                return std::nullopt;
            }
            if (part >= 0.995) {
                if (a_watch.fullAt < -1e8) {
                    a_watch.fullAt = a_now;
                }
                if (a_now - a_watch.fullAt >= kGraceAfterFull) {
                    a_watch.active = false;
                    a_watch.wasUnderwater = false;
                    return std::nullopt;
                }
            } else {
                a_watch.fullAt = -1e9;
            }
        }

        const bool   wb = a_in.waterbreathing;
        const bool   low = !wb && part <= kLowRatio;
        const bool   refilling = !a_in.underwater && !wb;
        const double qPart = wb ? 1.0 : std::round(part * 200.0) / 200.0;  // 0.5% steps
        const int    secs = wb ? 0 : (std::max)(0, static_cast<int>(std::ceil(left - 0.001)));

        return Output{
            .part = qPart,
            .left = secs,
            .max = static_cast<int>(std::lround(maxBreath)),
            .low = low,
            .wb = wb,
            .refilling = refilling,
        };
    }

    [[nodiscard]] inline std::string Format(const Output& a_out)
    {
        const nlohmann::json msg{
            { "part", a_out.part },
            { "left", a_out.left },
            { "max", a_out.max },
            { "low", a_out.low },
            { "wb", a_out.wb },
            { "refilling", a_out.refilling },
        };
        return msg.dump();
    }

    [[nodiscard]] inline std::string Step(Watch& a_watch, const Reading& a_in, double a_now, bool a_showWaterbreathing)
    {
        const auto out = Evaluate(a_watch, a_in, a_now, a_showWaterbreathing);
        return out ? Format(*out) : std::string{};
    }
}
