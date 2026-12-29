#include "surfaces/book/Model.h"

#include <algorithm>
#include <cctype>

namespace Lodestar::Book::Model
{
    namespace
    {
        // Skyrim.esm ITMNoteUp (0x000C7A54) — assigned to notes, letters, bounties, and recipes.
        constexpr std::uint32_t kNotePickupSoundFormID = 0x000C7A54u;

        std::string ToLowerAscii(std::string_view a_in)
        {
            std::string out;
            out.reserve(a_in.size());
            for (const unsigned char ch : a_in) {
                out.push_back(static_cast<char>(std::tolower(ch)));
            }
            return out;
        }

        bool ContainsAny(std::string_view a_haystack, std::initializer_list<std::string_view> a_needles)
        {
            for (const auto needle : a_needles) {
                if (!needle.empty() && a_haystack.find(needle) != std::string_view::npos) {
                    return true;
                }
            }
            return false;
        }

        bool IsAsciiAlphaNum(char a_ch)
        {
            const auto u = static_cast<unsigned char>(a_ch);
            return std::isalnum(u) != 0;
        }

        bool ContainsWholeWord(std::string_view a_haystackLower, std::string_view a_wordLower)
        {
            if (a_wordLower.empty() || a_haystackLower.size() < a_wordLower.size()) {
                return false;
            }
            std::size_t pos = 0;
            while ((pos = a_haystackLower.find(a_wordLower, pos)) != std::string_view::npos) {
                const bool leftOk = (pos == 0) || !IsAsciiAlphaNum(a_haystackLower[pos - 1]);
                const std::size_t end = pos + a_wordLower.size();
                const bool rightOk = (end == a_haystackLower.size()) || !IsAsciiAlphaNum(a_haystackLower[end]);
                if (leftOk && rightOk) {
                    return true;
                }
                pos += 1;
            }
            return false;
        }

        bool ContainsAnyWord(std::string_view a_haystackLower, std::initializer_list<std::string_view> a_words)
        {
            for (const auto w : a_words) {
                if (ContainsWholeWord(a_haystackLower, w)) {
                    return true;
                }
            }
            return false;
        }

        bool ModelIndicatesNote(std::string_view a_modelPath)
        {
            if (a_modelPath.empty()) {
                return false;
            }
            const auto lower = ToLowerAscii(a_modelPath);
            if (ContainsAny(lower, { "notebook", "elderscroll" })) {
                return false;
            }
            return ContainsAny(lower, {
                "note",
                "letter",
                "parchment",
                "tornpage",
                "rollofpaper",
                "bounty",
                "missive",
                "writ",
                "scroll",
            });
        }

        bool ModelIndicatesJournal(std::string_view a_modelPath)
        {
            if (a_modelPath.empty()) {
                return false;
            }
            const auto lower = ToLowerAscii(a_modelPath);
            return ContainsAny(lower, {
                "journal",
                "diary",
                "ledger",
                "logbook",
                "notebook",
            });
        }
    }

    Kind ClassifyBook(const ClassifyInput& a_input)
    {
        // 1. Authoritative engine & asset signals for loose letters, notes, bounties, and recipes.
        if (a_input.menuIsNote || a_input.isNoteScroll) {
            return Kind::Note;
        }
        if (a_input.pickupSoundFormID == kNotePickupSoundFormID) {
            return Kind::Note;
        }
        if (ModelIndicatesNote(a_input.worldModel) || ModelIndicatesNote(a_input.inventoryModel)) {
            return Kind::Note;
        }

        // 2. Authoritative asset signals for bound personal journals, diaries, and field ledgers.
        if (ModelIndicatesJournal(a_input.worldModel) || ModelIndicatesJournal(a_input.inventoryModel)) {
            return Kind::Journal;
        }

        // 3. Title fallbacks for modded letters/notes or journals that reuse a generic book mesh.
        if (!a_input.teachesSpell && !a_input.title.empty()) {
            const auto titleLower = ToLowerAscii(a_input.title);
            if (!a_input.teachesSkill && ContainsAnyWord(titleLower, {
                    "letter",
                    "bounty",
                    "warrant",
                    "writ",
                    "notice",
                    "note",
                    "pamphlet",
                })) {
                return Kind::Note;
            }
            if (ContainsAnyWord(titleLower, {
                    "journal",
                    "diary",
                    "logbook",
                    "notebook",
                    "ledger",
                })) {
                return Kind::Journal;
            }
        }

        return Kind::Book;
    }

    std::string_view KindName(Kind a_kind)
    {
        switch (a_kind) {
        case Kind::Journal: return "journal";
        case Kind::Note:    return "note";
        case Kind::Book:
        default:            return "book";
        }
    }

    std::string NormalizeTextSize(std::string_view a_size)
    {
        if (a_size == "sm" || a_size == "md" || a_size == "lg") {
            return std::string{ a_size };
        }
        return "md";
    }

    std::string NormalizePaperTone(std::string_view a_tone)
    {
        if (a_tone == "night") {
            return "night";
        }
        return "warm";
    }

    std::string_view SkillName(std::int32_t a_actorValue)
    {
        switch (a_actorValue) {
        case 6:  return "One-Handed";
        case 7:  return "Two-Handed";
        case 8:  return "Archery";
        case 9:  return "Block";
        case 10: return "Smithing";
        case 11: return "Heavy Armor";
        case 12: return "Light Armor";
        case 13: return "Pickpocket";
        case 14: return "Lockpicking";
        case 15: return "Sneak";
        case 16: return "Alchemy";
        case 17: return "Speech";
        case 18: return "Alteration";
        case 19: return "Conjuration";
        case 20: return "Destruction";
        case 21: return "Illusion";
        case 22: return "Restoration";
        case 23: return "Enchanting";
        default: return {};
        }
    }

    std::string SanitizeBookText(std::string_view a_raw)
    {
        std::string out;
        out.reserve(a_raw.size());
        for (std::size_t i = 0; i < a_raw.size(); ++i) {
            const char c = a_raw[i];
            if (c == '\0') {
                continue;
            }
            if (c == '\r') {
                if (i + 1 < a_raw.size() && a_raw[i + 1] == '\n') {
                    ++i;
                }
                out.push_back('\n');
                continue;
            }
            out.push_back(c);
        }
        return out;
    }

    namespace
    {
        bool IsAsciiSpace(char a_ch)
        {
            return std::isspace(static_cast<unsigned char>(a_ch)) != 0;
        }

        bool StartsWithCaseInsensitive(std::string_view a_text, std::string_view a_prefix)
        {
            if (a_text.size() < a_prefix.size()) {
                return false;
            }
            for (std::size_t i = 0; i < a_prefix.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(a_text[i])) !=
                    std::tolower(static_cast<unsigned char>(a_prefix[i]))) {
                    return false;
                }
            }
            return true;
        }

        bool IsDropCapImage(std::string_view a_lowerBackslashPath)
        {
            if (const auto pos = a_lowerBackslashPath.find("illuminated_letters\\"); pos != std::string_view::npos) {
                const auto file = a_lowerBackslashPath.substr(pos + std::string_view{ "illuminated_letters\\" }.size());
                if (file.size() >= 8 && std::isalpha(static_cast<unsigned char>(file[0])) != 0 &&
                    file.substr(1, 7) == "_letter") {
                    return true;
                }
            }
            if (const auto pos = a_lowerBackslashPath.find("fancy_font\\"); pos != std::string_view::npos) {
                const auto file = a_lowerBackslashPath.substr(pos + std::string_view{ "fancy_font\\" }.size());
                if (file.size() >= 2 && std::isalpha(static_cast<unsigned char>(file[0])) != 0 && file[1] == '_') {
                    return true;
                }
            }
            return false;
        }
    }

    std::string NormalizeBookImagePath(std::string_view a_src)
    {
        while (!a_src.empty() && IsAsciiSpace(a_src.front())) {
            a_src.remove_prefix(1);
        }
        while (!a_src.empty() && IsAsciiSpace(a_src.back())) {
            a_src.remove_suffix(1);
        }
        if (StartsWithCaseInsensitive(a_src, "img://")) {
            a_src.remove_prefix(6);
        }
        std::string out;
        out.reserve(a_src.size());
        for (const char ch : a_src) {
            if (ch == '\0') {
                continue;
            }
            if (ch == '/') {
                out.push_back('\\');
            } else {
                out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
            }
        }
        while (!out.empty() && out.front() == '\\') {
            out.erase(out.begin());
        }
        if (out.empty() || out.find("..") != std::string::npos || out.find(':') != std::string::npos) {
            return {};
        }
        if (IsDropCapImage(out)) {
            return {};
        }
        return out;
    }

    std::vector<std::string> ExtractBookImages(std::string_view a_raw)
    {
        std::vector<std::string> out;
        std::size_t              pos = 0;
        while (pos < a_raw.size()) {
            const auto lt = a_raw.find('<', pos);
            if (lt == std::string_view::npos) {
                break;
            }
            const auto gt = a_raw.find('>', lt + 1);
            if (gt == std::string_view::npos) {
                break;
            }
            pos = gt + 1;

            const auto tag = a_raw.substr(lt + 1, gt - lt - 1);
            if (tag.size() < 4 || !StartsWithCaseInsensitive(tag, "img") || !IsAsciiSpace(tag[3])) {
                continue;
            }
            const auto attrs = tag.substr(4);
            std::size_t apos = 0;
            while (apos < attrs.size()) {
                while (apos < attrs.size() && IsAsciiSpace(attrs[apos])) {
                    ++apos;
                }
                if (apos >= attrs.size()) {
                    break;
                }
                const auto nameStart = apos;
                while (apos < attrs.size() && !IsAsciiSpace(attrs[apos]) && attrs[apos] != '=') {
                    ++apos;
                }
                const auto name = attrs.substr(nameStart, apos - nameStart);
                while (apos < attrs.size() && IsAsciiSpace(attrs[apos])) {
                    ++apos;
                }
                if (apos >= attrs.size() || attrs[apos] != '=') {
                    continue;
                }
                ++apos;
                while (apos < attrs.size() && IsAsciiSpace(attrs[apos])) {
                    ++apos;
                }
                if (apos >= attrs.size()) {
                    break;
                }

                std::string_view value;
                const char       q = attrs[apos];
                if (q == '\'' || q == '"') {
                    ++apos;
                    const auto valStart = apos;
                    auto       close = attrs.find(q, valStart);
                    if (close == std::string_view::npos) {
                        const char alt = (q == '\'') ? '"' : '\'';
                        close = attrs.find(alt, valStart);
                    }
                    if (close == std::string_view::npos) {
                        value = attrs.substr(valStart);
                        apos = attrs.size();
                    } else {
                        value = attrs.substr(valStart, close - valStart);
                        apos = close + 1;
                    }
                } else {
                    const auto valStart = apos;
                    while (apos < attrs.size() && !IsAsciiSpace(attrs[apos])) {
                        ++apos;
                    }
                    value = attrs.substr(valStart, apos - valStart);
                }

                if (name.size() == 3 && StartsWithCaseInsensitive(name, "src")) {
                    std::string norm = NormalizeBookImagePath(value);
                    if (!norm.empty() && std::ranges::find(out, norm) == out.end()) {
                        out.push_back(std::move(norm));
                    }
                }
            }
        }
        return out;
    }
}
