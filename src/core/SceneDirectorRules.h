#pragma once

#include <algorithm>
#include <charconv>
#include <cctype>
#include <string_view>

// Pure-logic INI parser for Cinematic Conversation Camera (SceneDirector.dll).
// No game or Windows headers so LodestarTests exercises it directly.
namespace Lodestar::Core::SceneDirectorRules
{
    // Defaults matching SceneDirector's shipped SD.ini ([Direction]).
    inline constexpr int kDefaultHeightThousandths = 120;  // 12.0% of screen height
    inline constexpr int kMaxHeightThousandths = 250;      // clamp at 25.0% so malformed values never crush the UI

    struct Config
    {
        bool enabled = true;
        bool letterbox = true;
        int  heightThousandths = kDefaultHeightThousandths;
    };

    namespace detail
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

        [[nodiscard]] inline bool EqualsIgnoreCase(std::string_view a_left, std::string_view a_right)
        {
            if (a_left.size() != a_right.size()) {
                return false;
            }
            for (std::size_t i = 0; i < a_left.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(a_left[i])) !=
                    std::tolower(static_cast<unsigned char>(a_right[i]))) {
                    return false;
                }
            }
            return true;
        }

        inline bool ParseBool(std::string_view a_value, bool& a_out)
        {
            if (a_value == "1" || EqualsIgnoreCase(a_value, "true") || EqualsIgnoreCase(a_value, "yes") ||
                EqualsIgnoreCase(a_value, "on")) {
                a_out = true;
                return true;
            }
            if (a_value == "0" || EqualsIgnoreCase(a_value, "false") || EqualsIgnoreCase(a_value, "no") ||
                EqualsIgnoreCase(a_value, "off")) {
                a_out = false;
                return true;
            }
            return false;
        }

        inline bool ParseInt(std::string_view a_value, int& a_out)
        {
            int         parsed = 0;
            const auto* begin = a_value.data();
            const auto* end = a_value.data() + a_value.size();
            const auto  result = std::from_chars(begin, end, parsed);
            if (result.ec != std::errc{} || result.ptr != end) {
                return false;
            }
            a_out = parsed;
            return true;
        }
    }

    // Applies keys from a SceneDirector INI file (SD.ini, SD_user.ini, or MCM\Settings\SceneDirector.ini)
    // onto a_config. Only keys present in [Direction] overwrite fields in a_config.
    inline void ApplyIni(Config& a_config, std::string_view a_text)
    {
        if (a_text.size() >= 3 && static_cast<unsigned char>(a_text[0]) == 0xEF &&
            static_cast<unsigned char>(a_text[1]) == 0xBB && static_cast<unsigned char>(a_text[2]) == 0xBF) {
            a_text.remove_prefix(3);
        }

        bool        inDirection = false;
        std::size_t pos = 0;
        while (pos < a_text.size()) {
            const std::size_t nl = a_text.find('\n', pos);
            std::string_view  line = nl == std::string_view::npos ? a_text.substr(pos) : a_text.substr(pos, nl - pos);
            pos = nl == std::string_view::npos ? a_text.size() : nl + 1;

            // Strip comments (';' or '#') and surrounding whitespace.
            if (const std::size_t comment = line.find_first_of(";#"); comment != std::string_view::npos) {
                line = line.substr(0, comment);
            }
            line = detail::Trim(line);
            if (line.empty()) {
                continue;
            }

            if (line.front() == '[' && line.back() == ']') {
                const std::string_view section = detail::Trim(line.substr(1, line.size() - 2));
                inDirection = detail::EqualsIgnoreCase(section, "Direction");
                continue;
            }

            if (!inDirection) {
                continue;
            }

            const std::size_t eq = line.find('=');
            if (eq == std::string_view::npos) {
                continue;
            }
            const std::string_view key = detail::Trim(line.substr(0, eq));
            const std::string_view value = detail::Trim(line.substr(eq + 1));
            if (value.empty()) {
                continue;
            }

            if (detail::EqualsIgnoreCase(key, "bEnabled")) {
                detail::ParseBool(value, a_config.enabled);
            } else if (detail::EqualsIgnoreCase(key, "bLetterbox")) {
                detail::ParseBool(value, a_config.letterbox);
            } else if (detail::EqualsIgnoreCase(key, "iLetterboxHeight")) {
                detail::ParseInt(value, a_config.heightThousandths);
            }
        }
    }

    // Returns the active top/bottom letterbox bar height as a fraction of screen height (e.g. 0.12 for 12%),
    // or 0.0 when SceneDirector or its letterbox bars are off.
    [[nodiscard]] inline double LetterboxFraction(const Config& a_config)
    {
        if (!a_config.enabled || !a_config.letterbox || a_config.heightThousandths <= 0) {
            return 0.0;
        }
        const int clamped = std::clamp(a_config.heightThousandths, 0, kMaxHeightThousandths);
        return static_cast<double>(clamped) / 1000.0;
    }
}
