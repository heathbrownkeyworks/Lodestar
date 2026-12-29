#include "surfaces/hud/ShoutRules.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <nlohmann/json.hpp>

namespace Lodestar::ShoutRules
{
    namespace
    {
        constexpr double kNone = 0.01;   // less than this is no wait at all
        constexpr double kGrown = 0.05;  // a wait longer than the last frame's by this is a new one

        double Tenths(double a_seconds)
        {
            return std::round(a_seconds * 10.0) / 10.0;
        }
    }

    std::optional<Output> Evaluate(Watch& a_watch, double a_left, double a_now, bool a_pressed)
    {
        if (!std::isfinite(a_now)) {
            return std::nullopt;
        }
        if (a_now - a_watch.at > kGap) {
            a_watch = {};
        }
        a_watch.at = a_now;
        if (!std::isfinite(a_left) || a_left < 0.0) {
            a_left = 0.0;
        }

        if (a_left > kNone) {
            if (!a_watch.active || a_left > a_watch.last + kGrown) {
                a_watch.total = a_left;
                a_watch.flash = 0;
            } else {
                a_watch.total = (std::max)(a_watch.total, a_left);
            }
            a_watch.active = true;
            if (a_pressed) {
                ++a_watch.flash;
            }
        } else if (a_watch.active) {
            a_watch.active = false;
            a_watch.backAt = a_now;
        }
        a_watch.last = a_left;

        if (a_watch.active) {
            return Output{ (std::max)(Tenths(a_left), 0.1), Tenths(a_watch.total), a_watch.flash };
        }
        if (a_watch.total > 0.0 && a_now - a_watch.backAt < kReadyFor) {
            return Output{ 0.0, Tenths(a_watch.total), a_watch.flash };
        }
        return std::nullopt;
    }

    std::string Format(const Output& a_out)
    {
        return nlohmann::json{ { "left", a_out.left }, { "total", a_out.total }, { "flash", a_out.flash } }.dump();
    }

    std::string Step(Watch& a_watch, double a_left, double a_now, bool a_pressed)
    {
        const auto out = Evaluate(a_watch, a_left, a_now, a_pressed);
        return out ? Format(*out) : std::string{};
    }

    bool Shown(std::string_view a_mode)
    {
        constexpr std::array<std::string_view, 7> kShown{ "", "All", "Favor", "Swimming", "HorseMode", "WarHorseMode", "StealthMode" };
        return std::ranges::find(kShown, a_mode) != kShown.end();
    }
}
