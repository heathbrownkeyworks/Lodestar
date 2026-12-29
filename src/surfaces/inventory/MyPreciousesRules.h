#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

#include "core/KeyNames.h"

// Pure helpers for My Precious...es - Multiple Rings SKSE compatibility (no RE:: or host headers).
namespace Lodestar::MyPreciousesRules
{
    inline constexpr std::uint32_t kDefaultModifierKey = 42;     // DIK_LSHIFT
    inline constexpr std::uint32_t kDefaultModifierButton = 275; // SKSE gamepad Right Shoulder (RB)
    inline constexpr std::uint32_t kMouseButtonOffset = 256;
    inline constexpr std::uint32_t kMouseButtonCount = 8;

    struct Config
    {
        bool          alwaysChooseFinger = false;
        std::uint32_t modifierKey = kDefaultModifierKey;
        std::uint32_t modifierButton = kDefaultModifierButton;

        bool operator==(const Config&) const = default;
    };

    struct GamepadControl
    {
        std::string_view control;  // Magelight gamepad control name (e.g. "rightShoulder")
        std::string_view label;    // HintBar button label (e.g. "RB")

        bool operator==(const GamepadControl&) const = default;
    };

    struct KeyboardLabel
    {
        std::string code;   // DOM event.code (e.g. "ShiftLeft") or "Mouse1".."Mouse8"
        std::string label;  // Short HintBar label (e.g. "Shift")

        bool operator==(const KeyboardLabel&) const = default;
    };

    namespace Detail
    {
        [[nodiscard]] inline std::string_view Trim(std::string_view a_text)
        {
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.front()))) {
                a_text.remove_prefix(1);
            }
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.back()))) {
                a_text.remove_suffix(1);
            }
            return a_text;
        }

        [[nodiscard]] inline bool EqualsCI(std::string_view a_lhs, std::string_view a_rhs)
        {
            if (a_lhs.size() != a_rhs.size()) {
                return false;
            }
            for (std::size_t i = 0; i < a_lhs.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(a_lhs[i])) !=
                    std::tolower(static_cast<unsigned char>(a_rhs[i]))) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] inline bool ParseUInt(std::string_view a_text, std::uint32_t& a_out)
        {
            a_text = Trim(a_text);
            if (a_text.empty()) {
                return false;
            }
            std::uint32_t value = 0;
            const auto [ptr, ec] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), value);
            if (ec != std::errc{} || ptr != a_text.data() + a_text.size()) {
                return false;
            }
            a_out = value;
            return true;
        }

        [[nodiscard]] inline bool ParseBool(std::string_view a_text, bool& a_out)
        {
            a_text = Trim(a_text);
            if (EqualsCI(a_text, "1") || EqualsCI(a_text, "true") || EqualsCI(a_text, "yes")) {
                a_out = true;
                return true;
            }
            if (EqualsCI(a_text, "0") || EqualsCI(a_text, "false") || EqualsCI(a_text, "no")) {
                a_out = false;
                return true;
            }
            return false;
        }
    }

    // Parses [FingerSelector] settings from MyPreciouses.ini or MCM/Config/MyPreciouses/settings.ini,
    // overlaying recognized values on top of a_base.
    [[nodiscard]] inline Config ParseConfig(std::string_view a_ini, Config a_base = {})
    {
        bool        inSection = false;
        std::size_t pos = 0;
        while (pos < a_ini.size()) {
            const auto end = a_ini.find_first_of("\r\n", pos);
            auto       line = a_ini.substr(pos, end == std::string_view::npos ? a_ini.size() - pos : end - pos);
            pos = end == std::string_view::npos ? a_ini.size() : end + 1;

            // Strip ; and # comments.
            if (const auto comment = line.find_first_of(";#"); comment != std::string_view::npos) {
                line = line.substr(0, comment);
            }
            line = Detail::Trim(line);
            if (line.empty()) {
                continue;
            }
            if (line.front() == '[' && line.back() == ']') {
                const auto section = Detail::Trim(line.substr(1, line.size() - 2));
                inSection = Detail::EqualsCI(section, "FingerSelector");
                continue;
            }
            if (!inSection) {
                continue;
            }
            const auto eq = line.find('=');
            if (eq == std::string_view::npos) {
                continue;
            }
            const auto key = Detail::Trim(line.substr(0, eq));
            const auto val = Detail::Trim(line.substr(eq + 1));
            if (Detail::EqualsCI(key, "bAlwaysChooseFinger")) {
                bool parsed = false;
                if (Detail::ParseBool(val, parsed)) {
                    a_base.alwaysChooseFinger = parsed;
                }
            } else if (Detail::EqualsCI(key, "iFingerSelectModifierKey")) {
                std::uint32_t parsed = 0;
                if (Detail::ParseUInt(val, parsed)) {
                    a_base.modifierKey = parsed;
                }
            } else if (Detail::EqualsCI(key, "iFingerSelectModifierButton")) {
                std::uint32_t parsed = 0;
                if (Detail::ParseUInt(val, parsed)) {
                    a_base.modifierButton = parsed;
                }
            }
        }
        return a_base;
    }

    // Maps SKSE gamepad keycodes (266..281) to Magelight input.control names and short HintBar labels.
    [[nodiscard]] constexpr GamepadControl GamepadControlOf(std::uint32_t a_skseButton)
    {
        switch (a_skseButton) {
        case 266: return { "dpadUp", "D-Up" };
        case 267: return { "dpadDown", "D-Down" };
        case 268: return { "dpadLeft", "D-Left" };
        case 269: return { "dpadRight", "D-Right" };
        case 270: return { "start", "Start" };
        case 271: return { "back", "Back" };
        case 272: return { "leftThumb", "LS" };
        case 273: return { "rightThumb", "RS" };
        case 274: return { "leftShoulder", "LB" };
        case 275: return { "rightShoulder", "RB" };
        case 276: return { "a", "A" };
        case 277: return { "b", "B" };
        case 278: return { "x", "X" };
        case 279: return { "y", "Y" };
        case 280: return { "leftTrigger", "LT" };
        case 281: return { "rightTrigger", "RT" };
        default: return {};
        }
    }

    // Maps a DirectInput scan code (<256) or SKSE mouse button code (256..263) to DOM code + short HintBar label.
    [[nodiscard]] inline KeyboardLabel KeyboardLabelOf(std::uint32_t a_dxKey)
    {
        if (a_dxKey >= kMouseButtonOffset && a_dxKey < kMouseButtonOffset + kMouseButtonCount) {
            const std::string name = "Mouse" + std::to_string(a_dxKey - kMouseButtonOffset + 1);
            return { name, name };
        }
        const std::string_view code = Core::KeyName(a_dxKey);
        if (code.empty()) {
            return {};
        }
        std::string label{ code };
        if (code == "ShiftLeft" || code == "ShiftRight") {
            label = "Shift";
        } else if (code == "ControlLeft" || code == "ControlRight") {
            label = "Ctrl";
        } else if (code == "AltLeft" || code == "AltRight") {
            label = "Alt";
        } else if (code.starts_with("Key") && code.size() == 4) {
            label = code.substr(3);
        } else if (code.starts_with("Digit") && code.size() == 6) {
            label = code.substr(5);
        } else if (code.starts_with("Arrow")) {
            label = code.substr(5);
        }
        return { std::string{ code }, std::move(label) };
    }
}
