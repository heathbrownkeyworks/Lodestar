#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

// What the casting progress bar decides with no game in hand: spell/school tinting, single vs dual-cast vs
// independent dual-hand layout, 3-word shout charge segmentation, bow draw timing + learned full-draw duration,
// and JSON serialization. No game or host headers here, so unit tests build it on their own.
namespace Lodestar::CastingRules
{
    constexpr double kGap = 1.0;            // frame gap (load screen) resetting transient charge timers
    constexpr double kMinCharge = 0.05;     // ignore sub-50ms instantaneous casts
    constexpr double kShoutHoldMin = 0.03;  // ignore 1-frame tap noise while still catching quick 1-word shouts
    constexpr double kMaxSeconds = 1.0e6;   // upper sanity bound on durations

    // ActorValue indices mirrored from RE::ActorValue (stable across SE/AE/VR) so rules stay game-header-free.
    constexpr int kAvAlteration = 18;
    constexpr int kAvConjuration = 19;
    constexpr int kAvDestruction = 20;
    constexpr int kAvIllusion = 21;
    constexpr int kAvRestoration = 22;
    constexpr int kAvResistFire = 41;
    constexpr int kAvResistShock = 42;
    constexpr int kAvResistFrost = 43;

    struct Visual
    {
        std::string_view icon;
        std::string_view tone;
    };

    [[nodiscard]] constexpr Visual SpellVisual(int a_resistAv, int a_schoolAv, bool a_isScroll, bool a_isStaff)
    {
        std::string_view tone = "arcane";
        std::string_view icon = "hub-magic";

        if (a_resistAv == kAvResistFire) {
            tone = "fire";
            icon = "fire";
        } else if (a_resistAv == kAvResistFrost) {
            tone = "frost";
            icon = "frost";
        } else if (a_resistAv == kAvResistShock) {
            tone = "shock";
            icon = "shock";
        } else {
            switch (a_schoolAv) {
            case kAvDestruction:
                tone = "fire";
                icon = "skill-destruction";
                break;
            case kAvRestoration:
                tone = "restore";
                icon = "skill-restoration";
                break;
            case kAvAlteration:
                tone = "alter";
                icon = "skill-alteration";
                break;
            case kAvConjuration:
                tone = "conjure";
                icon = "skill-conjuration";
                break;
            case kAvIllusion:
                tone = "illusion";
                icon = "skill-illusion";
                break;
            default:
                break;
            }
        }

        if (a_isScroll) {
            icon = "cat-scrolls";
            if (tone == "arcane") {
                tone = "restore";
            }
        } else if (a_isStaff) {
            icon = "staff";
        }

        return { icon, tone };
    }

    struct SpellInput
    {
        bool        active = false;
        bool        charging = false;
        bool        ready = false;
        bool        channeling = false;
        bool        dual = false;
        double      remaining = 0.0;
        double      chargeTime = 0.0;
        std::string name;
        std::string icon;
        std::string tone;
    };

    struct ShoutInput
    {
        bool                       active = false;
        double                     held = 0.0;
        double                     time1 = 0.2;
        double                     time2 = 0.9;
        int                        knownWords = 0;
        std::string                name;
        std::array<std::string, 3> words;
    };

    struct BowInput
    {
        bool        drawing = false;
        bool        full = false;
        double      estDrawTime = 1.25;
        std::string name;
    };

    struct Settings
    {
        bool spells = true;
        bool shouts = true;
        bool bows = true;
    };

    struct HandWatch
    {
        bool        charging = false;
        double      total = 0.0;
        std::string lastSpell;
    };

    struct Watch
    {
        HandWatch   left;
        HandWatch   right;
        bool        bowDrawing = false;
        bool        bowWasFull = false;
        double      bowStart = 0.0;
        double      learnedBowDraw = 0.0;
        std::string learnedBowName;
        double      at = -1e9;
    };

    struct BarOutput
    {
        std::string label;
        std::string icon;
        std::string tone;
        std::string badge;
        double      part = 0.0;
        double      left = 0.0;
        int         pct = 0;
        bool        ready = false;
        bool        channel = false;

        bool operator==(const BarOutput&) const = default;
    };

    struct Output
    {
        std::string              kind;
        std::string              label;
        std::string              icon;
        std::vector<std::string> words;
        std::vector<double>      segs;
        int                      lit = 0;
        bool                     ready = false;
        std::vector<BarOutput>   bars;

        bool operator==(const Output&) const = default;
    };

    [[nodiscard]] inline bool Shown(std::string_view a_mode)
    {
        return a_mode.empty() || a_mode == "All" || a_mode == "StealthMode" || a_mode == "Swimming" ||
               a_mode == "HorseMode" || a_mode == "WarHorseMode" || a_mode == "Favor";
    }

    namespace detail
    {
        inline double QuantPart(double a_value)
        {
            if (!std::isfinite(a_value)) {
                return 0.0;
            }
            const double clamped = std::clamp(a_value, 0.0, 1.0);
            return std::round(clamped * 200.0) / 200.0;  // 0.5% steps
        }

        inline double QuantTenth(double a_seconds)
        {
            if (!std::isfinite(a_seconds)) {
                return 0.0;
            }
            const double clamped = std::clamp(a_seconds, 0.0, kMaxSeconds);
            return std::round(clamped * 10.0) / 10.0;
        }

        inline bool BuildSpellBar(HandWatch& a_hw, const SpellInput& a_in, std::string_view a_handBadge, BarOutput& a_out)
        {
            if (!a_in.active || a_in.name.empty()) {
                a_hw.charging = false;
                a_hw.total = 0.0;
                a_hw.lastSpell.clear();
                return false;
            }

            if (a_in.charging) {
                const double remaining = std::isfinite(a_in.remaining) ? std::clamp(a_in.remaining, 0.0, kMaxSeconds) : 0.0;
                const double chargeTime = std::isfinite(a_in.chargeTime) ? std::clamp(a_in.chargeTime, 0.0, kMaxSeconds) : 0.0;
                const double base = (std::max)(chargeTime, remaining);
                if (!a_hw.charging || a_hw.lastSpell != a_in.name || !std::isfinite(a_hw.total)) {
                    a_hw.charging = true;
                    a_hw.total = base;
                    a_hw.lastSpell = a_in.name;
                } else if (base > a_hw.total) {
                    a_hw.total = base;
                }
                if (a_hw.total < kMinCharge) {
                    return false;
                }
                const double rem = std::clamp(remaining, 0.0, a_hw.total);
                const double part = std::clamp(1.0 - (rem / a_hw.total), 0.0, 1.0);
                a_out = BarOutput{
                    .label = a_in.name,
                    .icon = a_in.icon.empty() ? "hub-magic" : a_in.icon,
                    .tone = a_in.tone.empty() ? "arcane" : a_in.tone,
                    .badge = std::string{ a_handBadge },
                    .part = QuantPart(part),
                    .left = QuantTenth(rem),
                    .ready = false,
                    .channel = false,
                };
                return true;
            }

            a_hw.charging = false;
            if (a_in.ready || a_in.channeling) {
                a_out = BarOutput{
                    .label = a_in.name,
                    .icon = a_in.icon.empty() ? "hub-magic" : a_in.icon,
                    .tone = a_in.tone.empty() ? "arcane" : a_in.tone,
                    .badge = std::string{ a_handBadge },
                    .part = 1.0,
                    .left = 0.0,
                    .ready = a_in.ready,
                    .channel = a_in.channeling,
                };
                return true;
            }
            return false;
        }
    }

    // Evaluates one frame of casting/shout/bow state into quantized plain output (or nullopt when idle).
    // Priority: Shout charging -> Spell charging/ready/channeling -> Bow draw.
    [[nodiscard]] inline std::optional<Output> Evaluate(Watch& a_watch, const SpellInput& a_left, const SpellInput& a_right,
        const ShoutInput& a_shout, const BowInput& a_bow, const Settings& a_settings, double a_now)
    {
        if (!std::isfinite(a_now)) {
            return std::nullopt;
        }
        if (a_now - a_watch.at > kGap) {
            a_watch.left = {};
            a_watch.right = {};
            a_watch.bowDrawing = false;
            a_watch.bowWasFull = false;
        }
        a_watch.at = a_now;

        // 1. Shout charging (segmented 1..3 words).
        const double held = std::isfinite(a_shout.held) ? std::clamp(a_shout.held, 0.0, kMaxSeconds) : 0.0;
        if (a_settings.shouts && a_shout.active && a_shout.knownWords > 0 && held >= kShoutHoldMin && !a_shout.name.empty()) {
            const int    totalWords = std::clamp(a_shout.knownWords, 1, 3);
            const double t1 = std::isfinite(a_shout.time1) && a_shout.time1 > 0.05 ? (std::min)(a_shout.time1, kMaxSeconds) : 0.2;
            const double t2 = std::isfinite(a_shout.time2) && a_shout.time2 > t1 + 0.05 ? (std::min)(a_shout.time2, kMaxSeconds) : t1 + 0.7;

            int wordsLit = 1;
            if (totalWords >= 2 && held >= t1) {
                wordsLit = 2;
            }
            if (totalWords >= 3 && held >= t2) {
                wordsLit = 3;
            }

            Output out;
            out.kind = "shout";
            out.label = a_shout.name;
            out.icon = "cat-shouts";
            out.lit = wordsLit;
            out.ready = wordsLit >= totalWords;
            out.words.reserve(static_cast<std::size_t>(totalWords));
            out.segs.reserve(static_cast<std::size_t>(totalWords));
            // Per-segment fill [0..1] for each unlocked word.
            for (int i = 0; i < totalWords; ++i) {
                double fill = 0.0;
                if (i == 0) {
                    // Word 1 is immediately ready on press.
                    fill = 1.0;
                } else if (i == 1) {
                    fill = std::clamp(held / t1, 0.0, 1.0);
                } else {
                    fill = held <= t1 ? 0.0 : std::clamp((held - t1) / (t2 - t1), 0.0, 1.0);
                }
                out.segs.push_back(detail::QuantPart(fill));
                const std::string& w = a_shout.words[static_cast<std::size_t>(i)];
                out.words.push_back(w.empty() ? (i == 0 ? "I" : i == 1 ? "II" : "III") : w);
            }
            return out;
        }

        // 2. Spells (dual-cast merges to one bar; independent two-hand casting stacks two slim hairlines).
        if (a_settings.spells) {
            const bool dual = (a_left.active && a_left.dual) || (a_right.active && a_right.dual);
            if (dual) {
                const SpellInput& primary = a_right.active ? a_right : a_left;
                BarOutput         bar;
                if (detail::BuildSpellBar(a_watch.right, primary, "DUAL", bar)) {
                    a_watch.left = {};
                    Output out;
                    out.kind = "spell";
                    out.bars.push_back(std::move(bar));
                    return out;
                }
            } else {
                const bool both = a_left.active && a_right.active;
                BarOutput  leftBar;
                BarOutput  rightBar;
                const bool hasLeft = detail::BuildSpellBar(a_watch.left, a_left, both ? "L" : "", leftBar);
                const bool hasRight = detail::BuildSpellBar(a_watch.right, a_right, both ? "R" : "", rightBar);
                if (hasLeft || hasRight) {
                    Output out;
                    out.kind = "spell";
                    if (hasLeft) {
                        out.bars.push_back(std::move(leftBar));
                    }
                    if (hasRight) {
                        out.bars.push_back(std::move(rightBar));
                    }
                    return out;
                }
            }
        } else {
            a_watch.left = {};
            a_watch.right = {};
        }

        // 3. Bow draw tension.
        if (a_settings.bows && (a_bow.drawing || a_bow.full)) {
            if (!a_watch.bowDrawing || !std::isfinite(a_watch.bowStart)) {
                a_watch.bowDrawing = true;
                a_watch.bowWasFull = false;
                a_watch.bowStart = a_now;
            }
            const double elapsed = (std::max)(0.0, a_now - a_watch.bowStart);
            if (a_bow.full && !a_watch.bowWasFull) {
                a_watch.bowWasFull = true;
                if (elapsed >= 0.2 && elapsed <= 4.0) {
                    a_watch.learnedBowDraw = elapsed;
                    a_watch.learnedBowName = a_bow.name;
                }
            }
            double drawTime = std::isfinite(a_bow.estDrawTime) && a_bow.estDrawTime > 0.2 ? (std::min)(a_bow.estDrawTime, kMaxSeconds) : 1.25;
            if (!a_bow.name.empty() && a_watch.learnedBowName == a_bow.name && std::isfinite(a_watch.learnedBowDraw) && a_watch.learnedBowDraw > 0.2) {
                drawTime = a_watch.learnedBowDraw;
            }
            const double part = a_bow.full ? 1.0 : std::clamp(elapsed / drawTime, 0.0, 0.96);
            Output       out;
            out.kind = "bow";
            out.bars.push_back(BarOutput{
                .label = a_bow.name.empty() ? "Bow" : a_bow.name,
                .icon = "arrow",
                .tone = "bow",
                .part = detail::QuantPart(part),
                .pct = static_cast<int>(std::lround(part * 100.0)),
                .ready = a_bow.full,
                .channel = false,
            });
            return out;
        }

        a_watch.bowDrawing = false;
        a_watch.bowWasFull = false;
        return std::nullopt;
    }

    [[nodiscard]] inline std::string Format(const Output& a_out)
    {
        if (a_out.kind == "shout") {
            const nlohmann::json msg{
                { "kind", "shout" },
                { "label", a_out.label },
                { "icon", a_out.icon },
                { "words", a_out.words },
                { "segs", a_out.segs },
                { "lit", a_out.lit },
                { "ready", a_out.ready },
            };
            return msg.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        }
        auto bars = nlohmann::json::array();
        if (a_out.kind == "bow") {
            for (const BarOutput& bar : a_out.bars) {
                bars.push_back({
                    { "label", bar.label },
                    { "icon", bar.icon },
                    { "tone", bar.tone },
                    { "part", bar.part },
                    { "pct", bar.pct },
                    { "ready", bar.ready },
                    { "channel", bar.channel },
                });
            }
        } else {
            for (const BarOutput& bar : a_out.bars) {
                nlohmann::json item{
                    { "label", bar.label },
                    { "icon", bar.icon },
                    { "tone", bar.tone },
                    { "part", bar.part },
                    { "left", bar.left },
                    { "ready", bar.ready },
                    { "channel", bar.channel },
                };
                if (!bar.badge.empty()) {
                    item["badge"] = bar.badge;
                }
                bars.push_back(std::move(item));
            }
        }
        const nlohmann::json msg{
            { "kind", a_out.kind },
            { "bars", std::move(bars) },
        };
        return msg.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    }

    // Evaluates one frame of casting/shout/bow state and returns the JSON payload for the HUD channel "casting"
    // (or "" when idle). Priority: Shout charging -> Spell charging/ready/channeling -> Bow draw.
    [[nodiscard]] inline std::string Step(Watch& a_watch, const SpellInput& a_left, const SpellInput& a_right,
        const ShoutInput& a_shout, const BowInput& a_bow, const Settings& a_settings, double a_now)
    {
        const auto out = Evaluate(a_watch, a_left, a_right, a_shout, a_bow, a_settings, a_now);
        return out ? Format(*out) : std::string{};
    }
}
