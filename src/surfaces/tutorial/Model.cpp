#include "surfaces/tutorial/Model.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <utility>

namespace Lodestar::Tutorial::Model
{
    namespace
    {
        std::string_view Trim(std::string_view a_text)
        {
            const auto first = a_text.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos) {
                return {};
            }
            const auto last = a_text.find_last_not_of(" \t\r\n");
            return a_text.substr(first, last - first + 1);
        }

        std::string NormalizeNewlines(std::string_view a_text)
        {
            std::string out;
            out.reserve(a_text.size());
            for (std::size_t i = 0; i < a_text.size(); ++i) {
                if (a_text[i] == '\r') {
                    if (i + 1 < a_text.size() && a_text[i + 1] == '\n') {
                        ++i;
                    }
                    out.push_back('\n');
                } else {
                    out.push_back(a_text[i]);
                }
            }
            return out;
        }

        bool IEquals(std::string_view a_a, std::string_view a_b)
        {
            if (a_a.size() != a_b.size()) {
                return false;
            }
            for (std::size_t i = 0; i < a_a.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(a_a[i])) !=
                    std::tolower(static_cast<unsigned char>(a_b[i]))) {
                    return false;
                }
            }
            return true;
        }

        bool IStartsWith(std::string_view a_text, std::string_view a_prefix)
        {
            return a_text.size() >= a_prefix.size() && IEquals(a_text.substr(0, a_prefix.size()), a_prefix);
        }

        bool IEndsWith(std::string_view a_text, std::string_view a_suffix)
        {
            return a_text.size() >= a_suffix.size() &&
                   IEquals(a_text.substr(a_text.size() - a_suffix.size()), a_suffix);
        }

        std::string DecodeEntities(std::string_view a_text)
        {
            std::string out;
            out.reserve(a_text.size());
            for (std::size_t i = 0; i < a_text.size(); ++i) {
                if (a_text[i] == '&') {
                    const auto semi = a_text.find(';', i + 1);
                    if (semi != std::string_view::npos && semi - i <= 8) {
                        const auto ent = a_text.substr(i + 1, semi - i - 1);
                        if (ent == "amp") {
                            out.push_back('&');
                            i = semi;
                            continue;
                        }
                        if (ent == "lt") {
                            out.push_back('<');
                            i = semi;
                            continue;
                        }
                        if (ent == "gt") {
                            out.push_back('>');
                            i = semi;
                            continue;
                        }
                        if (ent == "quot") {
                            out.push_back('"');
                            i = semi;
                            continue;
                        }
                        if (ent == "apos" || ent == "#39") {
                            out.push_back('\'');
                            i = semi;
                            continue;
                        }
                        if (ent == "nbsp") {
                            out.push_back(' ');
                            i = semi;
                            continue;
                        }
                        if (ent.size() >= 2 && ent[0] == '#') {
                            int        code = 0;
                            const bool hex = ent.size() >= 3 && (ent[1] == 'x' || ent[1] == 'X');
                            const auto digits = ent.substr(hex ? 2 : 1);
                            const auto [ptr, ec] = std::from_chars(
                                digits.data(), digits.data() + digits.size(), code, hex ? 16 : 10);
                            if (ec == std::errc{} && ptr == digits.data() + digits.size() && code >= 32 && code < 127) {
                                out.push_back(static_cast<char>(code));
                                i = semi;
                                continue;
                            }
                        }
                    }
                }
                out.push_back(a_text[i]);
            }
            return out;
        }

        // Extracts src='...' or src="..." from an <img> tag's inner text.
        std::string ExtractImgSrc(std::string_view a_tag)
        {
            for (std::size_t i = 0; i + 4 < a_tag.size(); ++i) {
                if (IEquals(a_tag.substr(i, 3), "src")) {
                    std::size_t at = i + 3;
                    while (at < a_tag.size() && (a_tag[at] == ' ' || a_tag[at] == '\t')) {
                        ++at;
                    }
                    if (at >= a_tag.size() || a_tag[at] != '=') {
                        continue;
                    }
                    ++at;
                    while (at < a_tag.size() && (a_tag[at] == ' ' || a_tag[at] == '\t')) {
                        ++at;
                    }
                    if (at >= a_tag.size()) {
                        return {};
                    }
                    const char quote = a_tag[at];
                    if (quote == '\'' || quote == '"') {
                        const auto end = a_tag.find(quote, at + 1);
                        if (end != std::string_view::npos) {
                            return std::string{ a_tag.substr(at + 1, end - at - 1) };
                        }
                    } else {
                        const auto end = a_tag.find_first_of(" \t/>", at);
                        return std::string{ a_tag.substr(at, end == std::string_view::npos ? end : end - at) };
                    }
                }
            }
            return {};
        }

        void FlushHtmlLine(Core::Json& a_lines, Core::Json& a_pieces, std::string& a_plain)
        {
            if (!a_plain.empty()) {
                a_pieces.push_back(DecodeEntities(a_plain));
                a_plain.clear();
            }
            // Drop whitespace-only lines.
            bool hasContent = false;
            for (const auto& piece : a_pieces) {
                if (piece.is_object()) {
                    hasContent = true;
                    break;
                }
                if (piece.is_string() && !Trim(piece.get_ref<const std::string&>()).empty()) {
                    hasContent = true;
                    break;
                }
            }
            if (hasContent) {
                a_lines.push_back(std::move(a_pieces));
            }
            a_pieces = Core::Json::array();
        }

        Core::Json ParseHtmlLines(std::string_view a_html)
        {
            const std::string norm = NormalizeNewlines(a_html);
            Core::Json        lines = Core::Json::array();
            Core::Json        pieces = Core::Json::array();
            std::string       plain;

            std::size_t i = 0;
            while (i < norm.size()) {
                if (norm[i] == '\n') {
                    FlushHtmlLine(lines, pieces, plain);
                    ++i;
                    continue;
                }
                if (norm[i] == '<') {
                    const auto close = norm.find('>', i + 1);
                    if (close == std::string::npos) {
                        plain.push_back(norm[i]);
                        ++i;
                        continue;
                    }
                    const std::string_view tag = Trim(std::string_view{ norm }.substr(i + 1, close - i - 1));
                    if (IStartsWith(tag, "img")) {
                        const std::string src = ExtractImgSrc(tag);
                        const std::string cleaned = CleanButtonName(src);
                        if (!cleaned.empty()) {
                            if (!plain.empty()) {
                                pieces.push_back(DecodeEntities(plain));
                                plain.clear();
                            }
                            pieces.push_back({ { "key", cleaned } });
                        }
                    } else if (IStartsWith(tag, "br") || IEquals(tag, "/p") || IStartsWith(tag, "/p ")) {
                        FlushHtmlLine(lines, pieces, plain);
                    }
                    i = close + 1;
                    continue;
                }
                plain.push_back(norm[i]);
                ++i;
            }
            FlushHtmlLine(lines, pieces, plain);
            return lines;
        }
    }

    std::string CleanButtonName(std::string_view a_raw)
    {
        a_raw = Trim(a_raw);
        if (IStartsWith(a_raw, "img://")) {
            a_raw.remove_prefix(6);
        }
        if (const auto slash = a_raw.find_last_of("/\\"); slash != std::string_view::npos) {
            a_raw.remove_prefix(slash + 1);
        }
        if (IEndsWith(a_raw, ".dds")) {
            a_raw.remove_suffix(4);
        }
        if (IEndsWith(a_raw, ".png")) {
            a_raw.remove_suffix(4);
        }
        a_raw = Trim(a_raw);
        if (a_raw.empty() || IEquals(a_raw, "UnknownKey")) {
            return {};
        }

        // Untarnished UI / Dear Diary encode Xbox buttons as "_A", "_RB", "_LTRT", etc.
        if (a_raw.size() >= 2 && a_raw[0] == '_') {
            return "360_" + std::string{ a_raw.substr(1) };
        }

        static constexpr std::array<std::pair<std::string_view, std::string_view>, 28> kMap{ {
            { "Mouse1", "LMB" },
            { "Mouse2", "RMB" },
            { "Mouse3", "MMB" },
            { "Mouse4", "M4" },
            { "Mouse5", "M5" },
            { "Mouse6", "M6" },
            { "Mouse7", "M7" },
            { "Mouse8", "M8" },
            { "M1M2", "LMB / RMB" },
            { "Wheel", "Scroll" },
            { "MouseMove", "Mouse" },
            { "L-Shift", "Shift" },
            { "R-Shift", "Shift" },
            { "L-Ctrl", "Ctrl" },
            { "R-Ctrl", "Ctrl" },
            { "L-Alt", "Alt" },
            { "R-Alt", "Alt" },
            { "Bracketleft", "[" },
            { "Bracketright", "]" },
            { "Quotesingle", "'" },
            { "Backslash", "\\" },
            { "Slash", "/" },
            { "Period", "." },
            { "Comma", "," },
            { "Semicolon", ";" },
            { "Hyphen", "-" },
            { "Equal", "=" },
            { "Tilde", "~" },
        } };
        for (const auto& [from, to] : kMap) {
            if (IEquals(a_raw, from)) {
                return std::string{ to };
            }
        }
        return std::string{ a_raw };
    }

    std::string FriendlyAction(std::string_view a_event)
    {
        a_event = Trim(a_event);
        if (a_event.empty()) {
            return {};
        }
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 14> kAliases{ {
            { "Left Attack/Block", "Attack / Block" },
            { "Right Attack/Block", "Attack / Block" },
            { "Tween Menu", "Character Menu" },
            { "Toggle POV", "Camera View" },
            { "Quick Inventory", "Inventory" },
            { "Quick Magic", "Magic" },
            { "Quick Map", "Map" },
            { "Quick Stats", "Skills" },
            { "Strafe Left", "Move Left" },
            { "Strafe Right", "Move Right" },
            { "Toggle Always Run", "Always Run" },
            { "Auto-Move", "Auto-Move" },
            { "Quicksave", "Quicksave" },
            { "Quickload", "Quickload" },
        } };
        for (const auto& [from, to] : kAliases) {
            if (IEquals(a_event, from)) {
                return std::string{ to };
            }
        }
        return std::string{ a_event };
    }

    Core::Json ParseLines(std::string_view a_rawText, std::string_view a_htmlText, const ButtonResolver& a_resolve)
    {
        // If HTML already contains embedded <img src='img://...'> button art AND raw text no longer has [Control]
        // tokens (because ApplyButtonArt ran before capture), parse the HTML directly so no keycaps are lost.
        const bool rawHasBracket = a_rawText.find('[') != std::string_view::npos && a_rawText.find(']') != std::string_view::npos;
        const bool htmlHasImg = a_htmlText.find("<img") != std::string_view::npos || a_htmlText.find("<IMG") != std::string_view::npos;
        if (!rawHasBracket && htmlHasImg) {
            if (auto htmlLines = ParseHtmlLines(a_htmlText); !htmlLines.empty()) {
                return htmlLines;
            }
        }

        const std::string normalized = NormalizeNewlines(a_rawText);
        std::string_view  remaining = normalized;
        Core::Json        lines = Core::Json::array();

        while (!remaining.empty()) {
            const auto nl = remaining.find('\n');
            auto       line = remaining.substr(0, nl);
            remaining = nl == std::string_view::npos ? std::string_view{} : remaining.substr(nl + 1);
            if (Trim(line).empty()) {
                continue;
            }
            Core::Json  pieces = Core::Json::array();
            std::string plain;
            for (;;) {
                const auto open = line.find('[');
                const auto close = open == std::string_view::npos ? std::string_view::npos : line.find(']', open + 1);
                if (close == std::string_view::npos) {
                    break;
                }
                plain += line.substr(0, open);
                const std::string_view token = Trim(line.substr(open + 1, close - open - 1));
                std::string            resolved;
                if (!token.empty() && a_resolve) {
                    resolved = CleanButtonName(a_resolve(token));
                }
                if (resolved.empty()) {
                    plain += line.substr(open, close - open + 1);
                } else {
                    if (!plain.empty()) {
                        pieces.push_back(std::exchange(plain, {}));
                    }
                    pieces.push_back({ { "key", std::move(resolved) }, { "action", FriendlyAction(token) } });
                }
                line.remove_prefix(close + 1);
            }
            plain += line;
            if (!plain.empty()) {
                pieces.push_back(std::move(plain));
            }
            lines.push_back(std::move(pieces));
        }

        if (lines.empty() && !a_htmlText.empty()) {
            return ParseHtmlLines(a_htmlText);
        }
        return lines;
    }

    Core::Json BuildState(std::string_view a_title, std::string_view a_rawText, std::string_view a_htmlText,
        std::string_view a_button, std::uint32_t a_serial, const ButtonResolver& a_resolve)
    {
        const auto title = Trim(a_title);
        const auto button = Trim(a_button);
        Core::Json lines = ParseLines(a_rawText, a_htmlText, a_resolve);
        return {
            { "title", title.empty() ? std::string{ "Tutorial" } : std::string{ title } },
            { "lines", std::move(lines) },
            { "button", button.empty() ? std::string{ "OK" } : std::string{ button } },
            { "serial", a_serial },
        };
    }
}
