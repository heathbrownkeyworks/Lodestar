#pragma once

#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// MCM string translation (SkyUI Translator.as + Scaleform htmlText rules), kept free of game headers so the
// unit tests verify it directly.
//
// In Skyrim / SkyUI:
//   - Mods frequently wrap translation keys in Flash HTML tags (e.g. NFF's "<font color='#A2A4F4'>$FF_Sandbox</font>").
//     Scaleform translates text runs between tags while leaving tag attributes (such as face='$EverywhereBoldFont')
//     untouched.
//   - Mods also use SkyUI's nested placeholder syntax (e.g. "$FF_FavoritesTitle{3}" -> "$FF_FavoritesTitle{}" ->
//     "Favorites ({})" -> "Favorites (3)", or "$Outer{$Inner}").
//   - Translation files under Interface/Translations/*.txt store literal two-character "\n" escapes for line breaks.
namespace Lodestar::Mcm
{
    namespace Detail
    {
        inline constexpr int kMaxTranslateDepth = 2;

        [[nodiscard]] inline bool IsTagStart(std::string_view a_text, std::size_t a_pos)
        {
            if (a_pos + 2 >= a_text.size() || a_text[a_pos] != '<') {
                return false;
            }
            const unsigned char next = static_cast<unsigned char>(a_text[a_pos + 1]);
            return next == '/' || std::isalpha(next) != 0;
        }

        // Finds the closing '>' of an HTML tag starting at a_pos, matching Flash HTML and @lodestar/ui/markup
        // ("<[^>]*>"): mods sometimes ship stray quotes inside tags (e.g. Atlas Map Markers' "<font color='#FF0000''>").
        [[nodiscard]] inline std::size_t FindTagEnd(std::string_view a_text, std::size_t a_pos)
        {
            return a_text.find('>', a_pos + 1);
        }

        [[nodiscard]] inline bool IsKeyChar(char a_ch)
        {
            const unsigned char ch = static_cast<unsigned char>(a_ch);
            return std::isalnum(ch) != 0 || a_ch == '_';
        }

        // Turns literal two-character "\n" escapes from Skyrim translation files into real newlines.
        [[nodiscard]] inline std::string UnescapeNewlines(std::string_view a_text)
        {
            if (a_text.find("\\n") == std::string_view::npos) {
                return std::string{ a_text };
            }
            std::string out;
            out.reserve(a_text.size());
            for (std::size_t i = 0; i < a_text.size(); ++i) {
                if (a_text[i] == '\\' && i + 1 < a_text.size() && a_text[i + 1] == 'n') {
                    out.push_back('\n');
                    ++i;
                } else {
                    out.push_back(a_text[i]);
                }
            }
            return out;
        }

        template <class Lookup>
        [[nodiscard]] std::string TranslateMarkup(std::string_view a_text, const Lookup& a_lookup, int a_depth);

        template <class Lookup>
        [[nodiscard]] std::optional<std::string> LookupOne(std::string_view a_key, const Lookup& a_lookup, int a_depth)
        {
            auto found = a_lookup(a_key);
            if (!found || found->empty()) {
                return std::nullopt;
            }
            std::string value = UnescapeNewlines(*found);
            if (a_depth < kMaxTranslateDepth && value.find('$') != std::string::npos) {
                return TranslateMarkup(value, a_lookup, a_depth + 1);
            }
            return value;
        }

        // SkyUI Translator.translateNested: extracts {sub} placeholders, looks up the "$Key{}" template,
        // and interleaves the translated substrings back in place of each "{}".
        template <class Lookup>
        [[nodiscard]] std::optional<std::string> TranslateNestedRun(std::string_view a_run, const Lookup& a_lookup, int a_depth)
        {
            if (!a_run.starts_with('$') || a_run.find('{') == std::string_view::npos) {
                return std::nullopt;
            }
            std::string              key;
            std::vector<std::string> subs;
            key.reserve(a_run.size());
            std::size_t pos = 0;
            while (pos < a_run.size()) {
                const auto open = a_run.find('{', pos);
                if (open == std::string_view::npos) {
                    key.append(a_run.substr(pos));
                    break;
                }
                int         depth = 1;
                std::size_t close = open + 1;
                while (close < a_run.size() && depth > 0) {
                    if (a_run[close] == '{') {
                        ++depth;
                    } else if (a_run[close] == '}') {
                        --depth;
                    }
                    if (depth > 0) {
                        ++close;
                    }
                }
                if (depth != 0) {
                    key.append(a_run.substr(pos));
                    break;
                }
                key.append(a_run.substr(pos, open - pos));
                key.append("{}");
                const auto sub = a_run.substr(open + 1, close - open - 1);
                subs.push_back(a_depth < kMaxTranslateDepth ? TranslateMarkup(sub, a_lookup, a_depth + 1) : std::string{ sub });
                pos = close + 1;
            }
            if (subs.empty()) {
                return std::nullopt;
            }
            const auto base = LookupOne(key, a_lookup, a_depth);
            if (!base) {
                return std::nullopt;
            }
            std::string out;
            out.reserve(base->size() + a_run.size());
            std::size_t at = 0;
            for (const auto& sub : subs) {
                const auto slot = base->find("{}", at);
                if (slot == std::string::npos) {
                    break;
                }
                out.append(*base, at, slot - at);
                out.append(sub);
                at = slot + 2;
            }
            out.append(*base, at);
            return out;
        }

        template <class Lookup>
        [[nodiscard]] std::string TranslateRun(std::string_view a_run, const Lookup& a_lookup, int a_depth)
        {
            if (a_run.find('$') == std::string_view::npos) {
                return std::string{ a_run };
            }
            // 1. SkyUI nested syntax ("$Key{sub}").
            if (auto nested = TranslateNestedRun(a_run, a_lookup, a_depth)) {
                return *nested;
            }
            // 2. Whole run is a single key (supports keys containing spaces or punctuation).
            if (a_run.starts_with('$')) {
                if (auto exact = LookupOne(a_run, a_lookup, a_depth)) {
                    return *exact;
                }
            }
            // 3. Embedded $KEY tokens inside surrounding text or whitespace.
            std::string out;
            out.reserve(a_run.size());
            std::size_t pos = 0;
            while (pos < a_run.size()) {
                const auto dollar = a_run.find('$', pos);
                if (dollar == std::string_view::npos) {
                    out.append(a_run.substr(pos));
                    break;
                }
                out.append(a_run.substr(pos, dollar - pos));
                // Check for embedded SkyUI nested syntax ("$Key{...}") starting at dollar.
                {
                    std::size_t scan = dollar + 1;
                    while (scan < a_run.size() && IsKeyChar(a_run[scan])) {
                        ++scan;
                    }
                    if (scan > dollar + 1 && scan < a_run.size() && a_run[scan] == '{') {
                        int         depth = 0;
                        std::size_t endNested = scan;
                        while (endNested < a_run.size()) {
                            if (a_run[endNested] == '{') {
                                ++depth;
                                ++endNested;
                            } else if (a_run[endNested] == '}') {
                                --depth;
                                ++endNested;
                                if (depth == 0) {
                                    if (endNested < a_run.size() && a_run[endNested] == '{') {
                                        continue;
                                    }
                                    break;
                                }
                            } else {
                                ++endNested;
                            }
                        }
                        if (depth == 0) {
                            if (auto nested = TranslateNestedRun(a_run.substr(dollar, endNested - dollar), a_lookup, a_depth)) {
                                out.append(*nested);
                                pos = endNested;
                                continue;
                            }
                        }
                    }
                }
                // Try the full non-whitespace run first so keys containing punctuation (e.g. "$ATLAS_Towns&Settlements",
                // "$ATLAS_WARNING!", "$ATLAS_To/FromSkyrim") resolve even when surrounded by spaces or prose; fall back
                // to [A-Za-z0-9_] so trailing prose punctuation like "$FF_Stealth." stays intact.
                std::size_t wordEnd = dollar + 1;
                while (wordEnd < a_run.size() && std::isspace(static_cast<unsigned char>(a_run[wordEnd])) == 0 && a_run[wordEnd] != '<') {
                    ++wordEnd;
                }
                const auto word = a_run.substr(dollar, wordEnd - dollar);
                if (word.size() > 1) {
                    if (auto found = LookupOne(word, a_lookup, a_depth)) {
                        out.append(*found);
                        pos = wordEnd;
                        continue;
                    }
                }
                std::size_t end = dollar + 1;
                while (end < a_run.size() && IsKeyChar(a_run[end])) {
                    ++end;
                }
                const auto token = a_run.substr(dollar, end - dollar);
                if (token.size() > 1 && end != wordEnd) {
                    if (auto found = LookupOne(token, a_lookup, a_depth)) {
                        out.append(*found);
                        pos = end;
                        continue;
                    }
                }
                out.append(token);
                pos = end;
            }
            return out;
        }

        template <class Lookup>
        [[nodiscard]] std::string TranslateMarkup(std::string_view a_text, const Lookup& a_lookup, int a_depth)
        {
            if (a_text.find('$') == std::string_view::npos) {
                return std::string{ a_text };
            }
            std::string out;
            out.reserve(a_text.size());
            std::size_t pos = 0;
            while (pos < a_text.size()) {
                const auto lt = a_text.find('<', pos);
                if (lt == std::string_view::npos) {
                    out.append(TranslateRun(a_text.substr(pos), a_lookup, a_depth));
                    break;
                }
                if (!IsTagStart(a_text, lt)) {
                    // Literal '<' (e.g. "a < $Max"): advance past '<' as plain text.
                    const auto next = a_text.find('<', lt + 1);
                    const auto chunkEnd = next == std::string_view::npos ? a_text.size() : next;
                    out.append(TranslateRun(a_text.substr(pos, chunkEnd - pos), a_lookup, a_depth));
                    pos = chunkEnd;
                    continue;
                }
                const auto gt = FindTagEnd(a_text, lt);
                if (gt == std::string_view::npos) {
                    out.append(TranslateRun(a_text.substr(pos), a_lookup, a_depth));
                    break;
                }
                if (lt > pos) {
                    out.append(TranslateRun(a_text.substr(pos, lt - pos), a_lookup, a_depth));
                }
                // Keep the HTML tag (and its attributes, e.g. face='$EverywhereBoldFont') verbatim.
                out.append(a_text.substr(lt, gt - lt + 1));
                pos = gt + 1;
            }
            return out;
        }
    }

    // Translates a Skyrim/SkyUI MCM string using a_lookup(std::string_view) -> std::optional<std::string>.
    template <class Lookup>
    [[nodiscard]] std::string TranslateText(std::string_view a_text, const Lookup& a_lookup)
    {
        return Detail::TranslateMarkup(a_text, a_lookup, 0);
    }
}
