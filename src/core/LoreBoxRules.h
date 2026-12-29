#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Pure, game-header-free LoreBox translation parser and HTML cleaner (tested in tests/LoreBoxTests.cpp).
// Reads Skyrim Interface/Translations/*_<lang>.txt files (UTF-16 LE/BE or UTF-8) for $LoreBox_* entries
// and converts Scaleform HTML fragments (<p>, <br>, entities, <img>) into clean multi-paragraph text.
namespace Lodestar::LoreBoxRules
{
    [[nodiscard]] inline std::string LowerAscii(std::string_view a_text)
    {
        std::string out;
        out.reserve(a_text.size());
        for (const unsigned char ch : a_text) {
            out.push_back(static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch));
        }
        return out;
    }

    [[nodiscard]] inline bool StartsWithCI(std::string_view a_text, std::string_view a_prefix)
    {
        if (a_text.size() < a_prefix.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a_prefix.size(); ++i) {
            const unsigned char a = static_cast<unsigned char>(a_text[i]);
            const unsigned char b = static_cast<unsigned char>(a_prefix[i]);
            const char          la = static_cast<char>(a >= 'A' && a <= 'Z' ? a - 'A' + 'a' : a);
            const char          lb = static_cast<char>(b >= 'A' && b <= 'Z' ? b - 'A' + 'a' : b);
            if (la != lb) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] inline bool EndsWithCI(std::string_view a_text, std::string_view a_suffix)
    {
        if (a_text.size() < a_suffix.size()) {
            return false;
        }
        return StartsWithCI(a_text.substr(a_text.size() - a_suffix.size()), a_suffix);
    }

    namespace detail
    {
        inline void AppendUtf8(std::string& a_out, std::uint32_t a_cp)
        {
            if (a_cp <= 0x7Fu) {
                a_out.push_back(static_cast<char>(a_cp));
            } else if (a_cp <= 0x7FFu) {
                a_out.push_back(static_cast<char>(0xC0u | (a_cp >> 6)));
                a_out.push_back(static_cast<char>(0x80u | (a_cp & 0x3Fu)));
            } else if (a_cp <= 0xFFFFu) {
                a_out.push_back(static_cast<char>(0xE0u | (a_cp >> 12)));
                a_out.push_back(static_cast<char>(0x80u | ((a_cp >> 6) & 0x3Fu)));
                a_out.push_back(static_cast<char>(0x80u | (a_cp & 0x3Fu)));
            } else if (a_cp <= 0x10FFFFu) {
                a_out.push_back(static_cast<char>(0xF0u | (a_cp >> 18)));
                a_out.push_back(static_cast<char>(0x80u | ((a_cp >> 12) & 0x3Fu)));
                a_out.push_back(static_cast<char>(0x80u | ((a_cp >> 6) & 0x3Fu)));
                a_out.push_back(static_cast<char>(0x80u | (a_cp & 0x3Fu)));
            }
        }

        inline std::string DecodeUtf16(std::span<const std::uint8_t> a_bytes, bool a_bigEndian)
        {
            std::string out;
            out.reserve(a_bytes.size() / 2);
            const std::size_t count = a_bytes.size() / 2;
            for (std::size_t i = 0; i < count; ++i) {
                const std::uint16_t u1 = a_bigEndian
                                             ? static_cast<std::uint16_t>((a_bytes[i * 2] << 8) | a_bytes[i * 2 + 1])
                                             : static_cast<std::uint16_t>(a_bytes[i * 2] | (a_bytes[i * 2 + 1] << 8));
                if (u1 >= 0xD800u && u1 <= 0xDBFFu && i + 1 < count) {
                    const std::uint16_t u2 = a_bigEndian
                                                 ? static_cast<std::uint16_t>((a_bytes[(i + 1) * 2] << 8) | a_bytes[(i + 1) * 2 + 1])
                                                 : static_cast<std::uint16_t>(a_bytes[(i + 1) * 2] | (a_bytes[(i + 1) * 2 + 1] << 8));
                    if (u2 >= 0xDC00u && u2 <= 0xDFFFu) {
                        const std::uint32_t cp = 0x10000u + ((static_cast<std::uint32_t>(u1 - 0xD800u) << 10) | (u2 - 0xDC00u));
                        AppendUtf8(out, cp);
                        ++i;
                        continue;
                    }
                }
                AppendUtf8(out, u1);
            }
            return out;
        }
    }

    // Decodes a Skyrim translation file (UTF-16 LE BOM, UTF-16 BE BOM, UTF-8 BOM, BOM-less UTF-16 LE, or UTF-8) to UTF-8.
    [[nodiscard]] inline std::string DecodeTranslationFile(std::span<const std::uint8_t> a_bytes)
    {
        if (a_bytes.size() >= 2 && a_bytes[0] == 0xFF && a_bytes[1] == 0xFE) {
            return detail::DecodeUtf16(a_bytes.subspan(2), false);
        }
        if (a_bytes.size() >= 2 && a_bytes[0] == 0xFE && a_bytes[1] == 0xFF) {
            return detail::DecodeUtf16(a_bytes.subspan(2), true);
        }
        if (a_bytes.size() >= 3 && a_bytes[0] == 0xEF && a_bytes[1] == 0xBB && a_bytes[2] == 0xBF) {
            return std::string(reinterpret_cast<const char*>(a_bytes.data() + 3), a_bytes.size() - 3);
        }
        // Heuristic for BOM-less UTF-16 LE (alternating ASCII + NUL bytes).
        if (a_bytes.size() >= 4 && a_bytes[0] != 0 && a_bytes[1] == 0 && a_bytes[3] == 0) {
            return detail::DecodeUtf16(a_bytes, false);
        }
        return std::string(reinterpret_cast<const char*>(a_bytes.data()), a_bytes.size());
    }

    // Strips Scaleform HTML markup (<p>, <br>, <font>, <img>, etc.) and decodes HTML entities into clean paragraphs.
    [[nodiscard]] inline std::string CleanLoreHtml(std::string_view a_raw)
    {
        std::string plain;
        plain.reserve(a_raw.size());

        for (std::size_t i = 0; i < a_raw.size();) {
            if (a_raw[i] == '<') {
                const auto close = a_raw.find('>', i + 1);
                if (close == std::string_view::npos) {
                    plain.push_back(a_raw[i++]);
                    continue;
                }
                const auto tag = a_raw.substr(i + 1, close - i - 1);
                if (StartsWithCI(tag, "br") || StartsWithCI(tag, "/p") || StartsWithCI(tag, "/div")) {
                    plain.push_back('\n');
                }
                i = close + 1;
                continue;
            }
            if (a_raw[i] == '&') {
                const auto semi = a_raw.find(';', i + 1);
                if (semi != std::string_view::npos && semi - i <= 8) {
                    const auto ent = a_raw.substr(i, semi - i + 1);
                    if (ent == "&amp;") {
                        plain.push_back('&');
                        i = semi + 1;
                        continue;
                    }
                    if (ent == "&lt;") {
                        plain.push_back('<');
                        i = semi + 1;
                        continue;
                    }
                    if (ent == "&gt;") {
                        plain.push_back('>');
                        i = semi + 1;
                        continue;
                    }
                    if (ent == "&quot;") {
                        plain.push_back('"');
                        i = semi + 1;
                        continue;
                    }
                    if (ent == "&apos;" || ent == "&#39;") {
                        plain.push_back('\'');
                        i = semi + 1;
                        continue;
                    }
                    if (ent == "&nbsp;") {
                        plain.push_back(' ');
                        i = semi + 1;
                        continue;
                    }
                }
            }
            // Literal "\n" escape sequences used in some Skyrim translation files.
            if (a_raw[i] == '\\' && i + 1 < a_raw.size() && a_raw[i + 1] == 'n') {
                plain.push_back('\n');
                i += 2;
                continue;
            }
            plain.push_back(a_raw[i++]);
        }

        // Normalize lines: collapse horizontal whitespace per line, trim, and drop empty lines.
        std::string result;
        result.reserve(plain.size());
        std::size_t pos = 0;
        while (pos < plain.size()) {
            const auto nl = plain.find('\n', pos);
            const auto line = nl == std::string::npos ? std::string_view{ plain }.substr(pos) : std::string_view{ plain }.substr(pos, nl - pos);
            pos = nl == std::string::npos ? plain.size() : nl + 1;

            std::string cleaned;
            bool        inSpace = true;
            for (const unsigned char ch : line) {
                if (ch == '\r' || ch == '\t' || ch == ' ') {
                    if (!inSpace) {
                        cleaned.push_back(' ');
                        inSpace = true;
                    }
                } else {
                    cleaned.push_back(static_cast<char>(ch));
                    inSpace = false;
                }
            }
            if (!cleaned.empty() && cleaned.back() == ' ') {
                cleaned.pop_back();
            }
            if (!cleaned.empty()) {
                if (!result.empty()) {
                    result.push_back('\n');
                }
                result += cleaned;
            }
        }
        return result;
    }

    // Parses a decoded UTF-8 translation file for $LoreBox_* entries (first definition wins, matching Skyrim's
    // BSScaleformTranslator). Keys are stored lowercased without the leading '$' (e.g. "lorebox_daedricarmor").
    inline std::size_t ParseTranslations(std::string_view a_utf8, std::unordered_map<std::string, std::string>& a_out)
    {
        std::size_t added = 0;
        std::size_t pos = 0;
        while (pos < a_utf8.size()) {
            const auto nl = a_utf8.find('\n', pos);
            auto       line = nl == std::string_view::npos ? a_utf8.substr(pos) : a_utf8.substr(pos, nl - pos);
            pos = nl == std::string_view::npos ? a_utf8.size() : nl + 1;

            if (!line.empty() && line.back() == '\r') {
                line.remove_suffix(1);
            }
            // Strip leading spaces/BOM leftovers.
            while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
                line.remove_prefix(1);
            }
            if (!line.starts_with("$LoreBox_")) {
                continue;
            }
            // Key ends at the first whitespace delimiter (tab or space).
            const std::size_t sep = line.find_first_of("\t ");
            if (sep == std::string_view::npos || sep <= 9) {
                continue;
            }
            const auto key = LowerAscii(line.substr(1, sep - 1));  // drop leading '$'
            auto       val = line.substr(sep + 1);
            while (!val.empty() && (val.front() == '\t' || val.front() == ' ')) {
                val.remove_prefix(1);
            }
            auto cleaned = CleanLoreHtml(val);
            if (cleaned.empty()) {
                continue;
            }
            if (a_out.try_emplace(key, std::move(cleaned)).second) {
                ++added;
            }
        }
        return added;
    }

    // Deduplicates and joins one or more lore snippets with paragraph newlines.
    [[nodiscard]] inline std::string JoinLore(const std::vector<std::string>& a_entries)
    {
        std::string out;
        for (std::size_t i = 0; i < a_entries.size(); ++i) {
            if (a_entries[i].empty()) {
                continue;
            }
            bool dup = false;
            for (std::size_t j = 0; j < i; ++j) {
                if (a_entries[j] == a_entries[i]) {
                    dup = true;
                    break;
                }
            }
            if (dup) {
                continue;
            }
            if (!out.empty()) {
                out.push_back('\n');
            }
            out += a_entries[i];
        }
        return out;
    }
}
