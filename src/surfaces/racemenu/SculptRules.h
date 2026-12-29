#pragma once

#include <algorithm>
#include <cctype>
#include <format>
#include <string>
#include <string_view>

namespace Lodestar::RaceMenu::SculptRules
{
    [[nodiscard]] inline bool EndsWithExt(std::string_view a_text, std::string_view a_ext)
    {
        if (a_text.size() <= a_ext.size()) {
            return false;
        }
        const auto tail = a_text.substr(a_text.size() - a_ext.size());
        return std::equal(tail.begin(), tail.end(), a_ext.begin(), [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        });
    }

    [[nodiscard]] inline bool EndsWithNif(std::string_view a_text)
    {
        return EndsWithExt(a_text, ".nif");
    }

    // What the player typed as a sculpt file name (without .nif/.dds): trimmed, and empty when Windows would refuse it.
    [[nodiscard]] inline std::string CleanSculptName(std::string_view a_name)
    {
        std::string name{ a_name };
        const auto  space = [](unsigned char c) { return std::isspace(c) != 0; };
        while (!name.empty() && space(static_cast<unsigned char>(name.back()))) {
            name.pop_back();
        }
        while (!name.empty() && space(static_cast<unsigned char>(name.front()))) {
            name.erase(name.begin());
        }
        if (EndsWithExt(name, ".nif") || EndsWithExt(name, ".dds")) {
            name.resize(name.size() - 4);
            while (!name.empty() && space(static_cast<unsigned char>(name.back()))) {
                name.pop_back();
            }
        } else if (name.size() == 4 &&
                   (std::equal(name.begin(), name.end(), std::string_view{ ".nif" }.begin(),
                        [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == b; }) ||
                    std::equal(name.begin(), name.end(), std::string_view{ ".dds" }.begin(),
                        [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == b; }))) {
            return {};
        }
        if (name.empty() || name.back() == '.') {
            return {};
        }
        for (const unsigned char c : name) {
            if (c < 0x20 || std::string_view{ "\\/:*?\"<>|" }.find(static_cast<char>(c)) != std::string_view::npos) {
                return {};
            }
        }
        std::string upper;
        for (const unsigned char c : name.substr(0, name.find('.'))) {
            upper.push_back(static_cast<char>(std::toupper(c)));
        }
        static constexpr std::string_view kReserved[]{ "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6",
            "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
        if (std::ranges::any_of(kReserved, [&](std::string_view a_reserved) { return a_reserved == upper; })) {
            return {};
        }
        return name;
    }

    // The film's default name: Head_M-D-YYYY_h-m-s, unpadded (VertexEditor.onExportHeadClicked).
    [[nodiscard]] inline std::string DefaultSculptName(int a_month, int a_day, int a_year, int a_hour, int a_min, int a_sec)
    {
        return std::format("Head_{}-{}-{}_{}-{}-{}", a_month, a_day, a_year, a_hour, a_min, a_sec);
    }

    // Whether skee's wireframe picture should be shown: requires a known rect and not hidden for live-face preview.
    [[nodiscard]] inline bool ShouldDisplaySculptViewport(bool a_hasView, bool a_hidden)
    {
        return a_hasView && !a_hidden;
    }
}
