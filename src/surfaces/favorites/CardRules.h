#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>

// Pure helpers for Favorites menu item/spell tooltip formatting.
// No RE/ or SKSE/ headers, so unit tests build it directly (tests/FavoritesCardTests.cpp).
namespace Lodestar::FavoritesCardRules
{
    [[nodiscard]] inline std::string FormatNumber(double a_value)
    {
        if (!std::isfinite(a_value)) {
            return "0";
        }
        const double rounded = std::round(a_value);
        if (std::fabs(a_value - rounded) < 0.05) {
            return std::format("{}", static_cast<std::int64_t>(rounded));
        }
        std::string text = std::format("{:.1f}", a_value);
        if (text.ends_with(".0")) {
            text.resize(text.size() - 2);
        }
        return text;
    }

    [[nodiscard]] inline bool EqualsIgnoreCase(std::string_view a_left, std::string_view a_right)
    {
        if (a_left.size() != a_right.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a_left.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(a_left[i])) != std::tolower(static_cast<unsigned char>(a_right[i]))) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] inline std::string Trim(std::string_view a_text)
    {
        while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.front()))) {
            a_text.remove_prefix(1);
        }
        while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.back()))) {
            a_text.remove_suffix(1);
        }
        return std::string{ a_text };
    }

    // Expands Skyrim magicItemDescription placeholders (<mag>, <dur>, <area>) case-insensitively while leaving
    // markup like <font ...> intact for ItemCard.svelte's segments() parser.
    [[nodiscard]] inline std::string FormatEffectDescription(
        std::string_view a_template,
        float            a_magnitude,
        std::uint32_t    a_duration,
        std::uint32_t    a_area)
    {
        std::string out;
        out.reserve(a_template.size() + 16);
        std::size_t pos = 0;
        while (pos < a_template.size()) {
            const auto open = a_template.find('<', pos);
            if (open == std::string_view::npos) {
                out.append(a_template.substr(pos));
                break;
            }
            out.append(a_template.substr(pos, open - pos));
            const auto close = a_template.find('>', open + 1);
            if (close == std::string_view::npos) {
                out.append(a_template.substr(open));
                break;
            }
            const std::string_view token = a_template.substr(open + 1, close - open - 1);
            if (EqualsIgnoreCase(token, "mag")) {
                out.append(FormatNumber(static_cast<double>(a_magnitude)));
            } else if (EqualsIgnoreCase(token, "dur")) {
                out.append(std::to_string(a_duration));
            } else if (EqualsIgnoreCase(token, "area")) {
                out.append(std::to_string(a_area));
            } else {
                out.append(a_template.substr(open, close - open + 1));
            }
            pos = close + 1;
        }
        return Trim(out);
    }

    // Joins non-empty trimmed effect lines with single spaces, dropping exact duplicates (preserving order).
    [[nodiscard]] inline std::string JoinEffects(std::span<const std::string> a_lines)
    {
        std::string out;
        for (std::size_t i = 0; i < a_lines.size(); ++i) {
            const std::string cleaned = Trim(a_lines[i]);
            if (cleaned.empty()) {
                continue;
            }
            bool duplicate = false;
            for (std::size_t j = 0; j < i; ++j) {
                if (Trim(a_lines[j]) == cleaned) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) {
                continue;
            }
            if (!out.empty()) {
                out.push_back(' ');
            }
            out.append(cleaned);
        }
        return out;
    }

    // Skyrim SE/AE ActorValue enum numeric values for magic schools.
    [[nodiscard]] constexpr std::string_view MagicSchoolName(int a_actorValue)
    {
        switch (a_actorValue) {
        case 18: return "Alteration";
        case 19: return "Conjuration";
        case 20: return "Destruction";
        case 21: return "Illusion";
        case 22: return "Restoration";
        default: return "";
        }
    }

    // Skyrim SE/AE ActorValue enum numeric values for combat/armor skills.
    [[nodiscard]] constexpr std::string_view CombatSkillName(int a_actorValue)
    {
        switch (a_actorValue) {
        case 6: return "One-Handed";
        case 7: return "Two-Handed";
        case 8: return "Archery";
        case 9: return "Block";
        case 11: return "Heavy Armor";
        case 12: return "Light Armor";
        default: return "";
        }
    }

    // Formats shout word recovery times as comma-separated whole numbers, matching ItemCard.svelte's spellCost format.
    [[nodiscard]] inline std::string FormatShoutCooldowns(std::span<const float> a_recoveries)
    {
        std::string out;
        bool        any = false;
        for (std::size_t i = 0; i < a_recoveries.size(); ++i) {
            if (i > 0) {
                out.push_back(',');
            }
            if (std::isfinite(a_recoveries[i]) && a_recoveries[i] > 0.0f) {
                out.append(FormatNumber(static_cast<double>(a_recoveries[i])));
                any = true;
            }
        }
        return any ? out : std::string{};
    }
}
