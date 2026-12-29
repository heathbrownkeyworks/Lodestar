#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

// Pure path helpers for RaceMenu's sculpt head importer (no RE/ or SKSE/ headers).
namespace Lodestar::RaceMenu::SculptRules::Import
{
    inline constexpr std::string_view kDefaultFolder = "Data\\SKSE\\Plugins\\CharGen";

    [[nodiscard]] inline std::string NormalizeSeparators(std::string_view a_path)
    {
        std::string out{ a_path };
        std::replace(out.begin(), out.end(), '/', '\\');
        while (!out.empty() && (out.back() == ' ' || out.back() == '\t')) {
            out.pop_back();
        }
        while (!out.empty() && (out.front() == ' ' || out.front() == '\t')) {
            out.erase(out.begin());
        }
        // Collapse trailing backslash except on drive roots like "C:\".
        while (out.size() > 3 && out.back() == '\\') {
            out.pop_back();
        }
        if (out.size() == 2 && std::isalpha(static_cast<unsigned char>(out[0])) && out[1] == ':') {
            out.push_back('\\');
        }
        return out;
    }

    [[nodiscard]] inline std::string ParentFolder(std::string_view a_path)
    {
        const auto norm = NormalizeSeparators(a_path);
        if (norm.empty()) {
            return {};
        }
        // Drive root ("C:\") has no parent.
        if (norm.size() == 3 && std::isalpha(static_cast<unsigned char>(norm[0])) && norm[1] == ':' && norm[2] == '\\') {
            return {};
        }
        const auto slash = norm.find_last_of('\\');
        if (slash == std::string::npos || slash == 0) {
            return {};
        }
        if (slash == 2 && std::isalpha(static_cast<unsigned char>(norm[0])) && norm[1] == ':') {
            return norm.substr(0, 3);
        }
        return norm.substr(0, slash);
    }

    [[nodiscard]] inline std::string ToLowerAscii(std::string_view a_text)
    {
        std::string out{ a_text };
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return out;
    }

    [[nodiscard]] inline bool IsSameFolder(std::string_view a_left, std::string_view a_right)
    {
        return ToLowerAscii(NormalizeSeparators(a_left)) == ToLowerAscii(NormalizeSeparators(a_right));
    }

    // Converts "<gameRoot>\Data\..." to "Data\..." for skee64's ImportHead when under the game's Data folder.
    [[nodiscard]] inline std::string ToSkeePath(std::string_view a_path, std::string_view a_gameRoot)
    {
        const auto norm = NormalizeSeparators(a_path);
        if (a_gameRoot.empty()) {
            return norm;
        }
        auto dataPrefix = NormalizeSeparators(a_gameRoot);
        if (!dataPrefix.empty() && dataPrefix.back() != '\\') {
            dataPrefix.push_back('\\');
        }
        dataPrefix += "Data\\";
        const auto lowerNorm = ToLowerAscii(norm);
        const auto lowerPrefix = ToLowerAscii(dataPrefix);
        if (lowerNorm.starts_with(lowerPrefix)) {
            return "Data\\" + norm.substr(dataPrefix.size());
        }
        return norm;
    }
}
