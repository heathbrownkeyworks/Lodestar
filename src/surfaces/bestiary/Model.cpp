#include "surfaces/bestiary/Model.h"

#include <algorithm>
#include <cctype>
#include <charconv>

namespace Lodestar::Bestiary
{
    namespace
    {
        std::string Lower(std::string_view a_text)
        {
            std::string text{ a_text };
            for (auto& c : text) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return text;
        }

        std::string Upper(std::string_view a_text)
        {
            std::string text{ a_text };
            for (auto& c : text) {
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            }
            return text;
        }

        std::string_view Trim(std::string_view a_text)
        {
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.front()))) {
                a_text.remove_prefix(1);
            }
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.back()))) {
                a_text.remove_suffix(1);
            }
            return a_text;
        }

        std::vector<std::string_view> Split(std::string_view a_text, char a_by)
        {
            std::vector<std::string_view> parts;
            std::size_t                   from = 0;
            while (true) {
                const auto at = a_text.find(a_by, from);
                parts.push_back(a_text.substr(from, at == std::string_view::npos ? std::string_view::npos : at - from));
                if (at == std::string_view::npos) {
                    return parts;
                }
                from = at + 1;
            }
        }

        // A whole number as the movie reads one with parseInt: 0 when there is none.
        int Number(std::string_view a_text)
        {
            a_text = Trim(a_text);
            int value = 0;
            std::from_chars(a_text.data(), a_text.data() + a_text.size(), value);
            return value;
        }

        std::string Words(const OrderedJson& a_value)
        {
            return a_value.is_string() ? a_value.get<std::string>() : std::string{};
        }

        // A member of an object, or null.
        const OrderedJson& Member(const std::optional<OrderedJson>& a_object, const char* a_name)
        {
            static const OrderedJson kNull;
            if (!a_object || !a_object->is_object()) {
                return kNull;
            }
            const auto found = a_object->find(a_name);
            return found != a_object->end() ? *found : kNull;
        }

        // A resistance or weakness list for the resistance mod in use: [{ type, immune }], or null when the file
        // has none for it.
        Json Traits(const OrderedJson& a_side, std::string_view a_mod)
        {
            if (!a_side.is_object()) {
                return nullptr;
            }
            const auto found = a_side.find(std::string{ a_mod });
            if (found == a_side.end() || !found->is_array()) {
                return nullptr;
            }
            Json traits = Json::array();
            for (const auto& item : *found) {
                std::string type = Words(item);
                if (type.empty()) {
                    continue;
                }
                const bool immune = type.starts_with("immune_");
                traits.push_back({ { "type", immune ? type.substr(7) : type }, { "immune", immune } });
            }
            return traits;
        }

        // The loot list: [{ name, icon }], or null when the file is missing or has none.
        Json Loot(const OrderedJson& a_loot)
        {
            if (!a_loot.is_array()) {
                return nullptr;
            }
            Json loot = Json::array();
            for (const auto& item : a_loot) {
                if (!item.is_array() || item.empty()) {
                    continue;
                }
                std::string name = Words(item[0]);
                if (name.empty()) {
                    continue;
                }
                loot.push_back({ { "name", std::move(name) }, { "icon", item.size() > 1 ? Words(item[1]) : std::string{} } });
            }
            return loot;
        }
    }

    std::optional<OrderedJson> ParseLoose(std::string_view a_text)
    {
        if (a_text.starts_with("\xEF\xBB\xBF")) {
            a_text.remove_prefix(3);
        }
        // Takes out each comma that has only white space between it and a closing bracket, outside strings.
        std::string text;
        text.reserve(a_text.size());
        bool inString = false;
        for (std::size_t i = 0; i < a_text.size(); ++i) {
            const char c = a_text[i];
            if (inString) {
                text += c;
                if (c == '\\' && i + 1 < a_text.size()) {
                    text += a_text[++i];
                } else if (c == '"') {
                    inString = false;
                }
                continue;
            }
            if (c == '"') {
                inString = true;
            } else if (c == ',') {
                std::size_t next = i + 1;
                while (next < a_text.size() && std::isspace(static_cast<unsigned char>(a_text[next]))) {
                    ++next;
                }
                if (next < a_text.size() && (a_text[next] == '}' || a_text[next] == ']')) {
                    continue;
                }
            }
            text += c;
        }
        auto parsed = OrderedJson::parse(text, nullptr, false);
        if (parsed.is_discarded()) {
            return std::nullopt;
        }
        return parsed;
    }

    List ParseList(std::string_view a_text)
    {
        List list;
        if (Trim(a_text).empty()) {
            return list;
        }
        for (const auto part : Split(a_text, '&')) {
            const auto colon = part.find(':');
            if (colon == std::string_view::npos) {
                continue;
            }
            const std::string category = Lower(part.substr(0, colon));
            for (const auto entry : Split(part.substr(colon + 1), ',')) {
                const auto under = entry.find('_');
                if (under == std::string_view::npos) {
                    continue;
                }
                ListedCreature creature{ category, Lower(entry.substr(0, under)), {} };
                for (const auto text : Split(entry.substr(under + 1), '@')) {
                    const auto fields = Split(text, '#');
                    if (fields[0].empty()) {
                        continue;
                    }
                    Listed variant{ std::string{ fields[0] } };
                    variant.kills = fields.size() > 1 ? Number(fields[1]) : 0;
                    variant.summons = fields.size() > 2 ? Number(fields[2]) : 0;
                    variant.transforms = fields.size() > 3 ? Number(fields[3]) : 0;
                    if (fields.size() > 4) {
                        list.marks = true;
                        variant.unread = Trim(fields[4]) == "1";
                    }
                    creature.variants.push_back(std::move(variant));
                }
                if (!creature.variants.empty()) {
                    list.creatures.push_back(std::move(creature));
                }
            }
        }
        return list;
    }

    Json LastOf(std::string_view a_text)
    {
        const auto parts = Split(a_text, ',');
        if (parts.size() < 3 || Trim(parts[0]).empty() || Trim(parts[2]).empty()) {
            return nullptr;
        }
        return { { "category", Lower(Trim(parts[0])) }, { "creature", Lower(Trim(parts[2])) }, { "variant", parts.size() > 3 ? Number(parts[3]) : 0 } };
    }

    Json Book(const List& a_list, std::string_view a_resistance, std::string_view a_lastEntry, std::string_view a_hotkey, const ReadFile& a_read)
    {
        const auto read = [&](const std::string& a_path) -> std::optional<OrderedJson> {
            const auto text = a_read(Lower(a_path));
            return text ? ParseLoose(*text) : std::nullopt;
        };
        const std::string mod = a_resistance.empty() ? std::string{ "vanilla" } : std::string{ a_resistance };

        Json       categories = Json::array();
        const auto named = Member(read("categories.json"), "categories");
        if (named.is_object()) {
            for (const auto& [id, name] : named.items()) {
                const std::string words = Words(name);
                categories.push_back({ { "id", Lower(id) }, { "name", words.empty() ? id : words } });
            }
        }
        // A category the list names that categories.json does not: last, by its folder's name.
        for (const auto& creature : a_list.creatures) {
            const bool known = std::ranges::any_of(categories, [&](const Json& a_category) { return a_category["id"] == creature.category; });
            if (!known) {
                categories.push_back({ { "id", creature.category }, { "name", creature.category } });
            }
        }

        Json creatures = Json::array();
        for (const auto& creature : a_list.creatures) {
            const std::string folder = creature.category + "/" + creature.creature;
            Json              variants = Json::array();
            for (const auto& listed : creature.variants) {
                const std::string stem = folder + "/" + Lower(listed.id);
                const auto        entry = read(stem + ".json");
                const auto        resist = read(stem + "_resist.json");
                variants.push_back({
                    { "id", listed.id },
                    { "name", Words(Member(entry, "name")) },
                    { "description", Words(Member(entry, "description")) },
                    { "kills", listed.kills },
                    { "summons", listed.summons },
                    { "transforms", listed.transforms },
                    { "unread", listed.unread },
                    { "loot", Loot(Member(read(stem + "_loot.json"), "loot")) },
                    { "resist", Traits(Member(resist, "resistance"), mod) },
                    { "weak", Traits(Member(resist, "weakness"), mod) },
                    // Whether the game has the picture is found out when the page asks for it.
                    { "picture", stem },
                });
            }
            // The creature's own variant first (named as its folder: BEAR in bear), then by name.
            const std::string base = Upper(creature.creature);
            std::stable_sort(variants.begin(), variants.end(), [&](const Json& a_one, const Json& a_two) {
                const bool oneBase = a_one["id"] == base;
                const bool twoBase = a_two["id"] == base;
                if (oneBase != twoBase) {
                    return oneBase;
                }
                const auto name = [](const Json& a_variant) {
                    const auto& words = a_variant["name"].get_ref<const std::string&>();
                    return words.empty() ? a_variant["id"].get<std::string>() : words;
                };
                return name(a_one) < name(a_two);
            });
            creatures.push_back({ { "id", creature.creature },
                { "category", creature.category },
                { "name", Words(Member(read(folder + "/" + creature.creature + ".json"), "name")) },
                { "variants", std::move(variants) } });
        }

        return { { "marks", a_list.marks },
            { "hotkey", a_hotkey },
            { "categories", std::move(categories) },
            { "creatures", std::move(creatures) },
            { "last", LastOf(a_lastEntry) } };
    }

    std::optional<Answer> ParseAnswer(std::string_view a_message)
    {
        const auto bar = a_message.find('|');
        if (bar == std::string_view::npos) {
            return std::nullopt;
        }
        const auto kind = a_message.substr(0, bar);
        std::string value{ a_message.substr(bar + 1) };
        if (kind == "picture") {
            // A path under Interface\creatures only: none that climbs out of it, names a drive or starts at a root.
            if (value.empty() || value.find("..") != std::string::npos || value.find(':') != std::string::npos || value.starts_with('/') ||
                value.starts_with('\\')) {
                return std::nullopt;
            }
            return Answer{ Answer::Kind::kPicture, std::move(value) };
        }
        if (kind == "read") {
            return value.empty() ? std::nullopt : std::optional<Answer>{ Answer{ Answer::Kind::kRead, std::move(value) } };
        }
        if (kind == "close") {
            return Answer{ Answer::Kind::kClose, std::move(value) };
        }
        return std::nullopt;
    }

    std::uint32_t HotkeyOf(std::string_view a_ini)
    {
        bool general = false;
        for (auto line : Split(a_ini, '\n')) {
            line = Trim(line);
            if (line.empty() || line.starts_with(';') || line.starts_with('#')) {
                continue;
            }
            if (line.starts_with('[')) {
                general = Lower(line) == "[general]";
                continue;
            }
            const auto equals = line.find('=');
            if (!general || equals == std::string_view::npos || Lower(Trim(line.substr(0, equals))) != "ikeycode") {
                continue;
            }
            const auto value = Number(line.substr(equals + 1));
            return value > 0 ? static_cast<std::uint32_t>(value) : 37u;
        }
        return 37u;
    }

    std::string FormatEntryNotice(std::string_view a_header, std::string_view a_label)
    {
        constexpr std::string_view kDefaultHeader = "Bestiary Entry Added";
        constexpr std::string_view kSmallWords[]{
            "a", "an", "and", "at", "by", "for", "in", "of", "on", "or", "the", "to", "with"
        };

        const std::string_view header = Trim(a_header).empty() ? kDefaultHeader : Trim(a_header);
        const std::string_view raw = Trim(a_label);
        if (raw.empty()) {
            return std::string{ header };
        }

        bool hasUpper = false;
        bool hasLower = false;
        for (const unsigned char c : raw) {
            if (c < 0x80) {
                if (std::isupper(c)) {
                    hasUpper = true;
                } else if (std::islower(c)) {
                    hasLower = true;
                }
            }
        }

        // Preserve author-authored mixed case (e.g. "DacOda"); title-case all-caps or all-lowercase names,
        // matching web/packages/bestiary/src/lore.js's named().
        std::string name;
        if (hasUpper && hasLower) {
            name.assign(raw);
        } else {
            name.reserve(raw.size());
            std::size_t i = 0;
            bool        firstWord = true;
            while (i < raw.size()) {
                const unsigned char c = static_cast<unsigned char>(raw[i]);
                if ((c < 0x80 && std::isspace(c)) || raw[i] == '-') {
                    name.push_back(raw[i]);
                    ++i;
                    continue;
                }
                const std::size_t start = i;
                while (i < raw.size()) {
                    const unsigned char ch = static_cast<unsigned char>(raw[i]);
                    if ((ch < 0x80 && std::isspace(ch)) || raw[i] == '-') {
                        break;
                    }
                    ++i;
                }
                std::string word{ raw.substr(start, i - start) };
                for (char& ch : word) {
                    const unsigned char uc = static_cast<unsigned char>(ch);
                    if (uc < 0x80) {
                        ch = static_cast<char>(std::tolower(uc));
                    }
                }
                const bool isSmall = !firstWord && std::ranges::find(kSmallWords, word) != std::end(kSmallWords);
                if (!isSmall && !word.empty() && static_cast<unsigned char>(word[0]) < 0x80) {
                    word[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(word[0])));
                }
                name += word;
                firstWord = false;
            }
        }

        std::string out;
        out.reserve(header.size() + 2 + name.size());
        out += header;
        out += ": ";
        out += name;
        return out;
    }
}
