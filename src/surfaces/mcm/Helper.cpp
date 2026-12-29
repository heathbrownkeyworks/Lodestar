#include "surfaces/mcm/Helper.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <format>

namespace Lodestar::Mcm::Helper
{
    namespace
    {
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

        std::string Lower(std::string_view a_text)
        {
            std::string text{ a_text };
            for (auto& c : text) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return text;
        }

        std::string StringOf(const Json& a_json, const char* a_key)
        {
            const auto it = a_json.find(a_key);
            return it != a_json.end() && it->is_string() ? it->get<std::string>() : std::string{};
        }
    }

    // ---- Settings ----

    std::string Settings::Key(std::string_view a_id)
    {
        return Lower(Trim(a_id));
    }

    void Settings::Parse(std::string_view a_ini, std::map<std::string, std::string>& a_into, std::map<std::string, std::string>* a_names)
    {
        if (a_ini.starts_with("\xEF\xBB\xBF")) {
            a_ini.remove_prefix(3);
        }
        std::string section;
        while (!a_ini.empty()) {
            const auto end = a_ini.find('\n');
            auto       line = Trim(a_ini.substr(0, end));
            a_ini = end == std::string_view::npos ? std::string_view{} : a_ini.substr(end + 1);
            if (line.empty() || line.front() == ';' || line.front() == '#') {
                continue;
            }
            if (line.front() == '[') {
                const auto close = line.find(']');
                section = std::string{ Trim(line.substr(1, close == std::string_view::npos ? line.size() - 1 : close - 1)) };
                continue;
            }
            const auto equals = line.find('=');
            if (equals == std::string_view::npos || section.empty()) {
                continue;
            }
            auto value = Trim(line.substr(equals + 1));
            std::string parsedValue;
            if (!value.empty() && value.front() == '"') {
                std::size_t close = std::string_view::npos;
                for (std::size_t i = 1; i < value.size(); ++i) {
                    if (value[i] == '\\' && i + 1 < value.size() && (value[i + 1] == '\\' || value[i + 1] == '"')) {
                        ++i;
                        continue;
                    }
                    if (value[i] == '"') {
                        close = i;
                        break;
                    }
                }
                if (close != std::string_view::npos) {
                    const auto trailing = Trim(value.substr(close + 1));
                    if (trailing.empty() || trailing.front() == ';') {
                        const auto inner = value.substr(1, close - 1);
                        parsedValue.reserve(inner.size());
                        for (std::size_t i = 0; i < inner.size(); ++i) {
                            if (inner[i] == '\\' && i + 1 < inner.size() && (inner[i + 1] == '\\' || inner[i + 1] == '"')) {
                                parsedValue.push_back(inner[++i]);
                            } else {
                                parsedValue.push_back(inner[i]);
                            }
                        }
                    } else {
                        parsedValue = std::string{ value };
                    }
                } else {
                    parsedValue = std::string{ value };
                }
            } else {
                // A comment after the value, as the game's own files allow.
                if (const auto comment = value.find(';'); comment != std::string_view::npos) {
                    value = Trim(value.substr(0, comment));
                }
                parsedValue = std::string{ value };
            }
            const auto id = std::format("{}:{}", Trim(line.substr(0, equals)), section);
            a_into[Key(id)] = std::move(parsedValue);
            if (a_names) {
                (*a_names)[Key(id)] = id;
            }
        }
    }

    void Settings::LoadDefaults(std::string_view a_ini)
    {
        Parse(a_ini, _defaults, &_names);
    }

    void Settings::LoadUser(std::string_view a_ini)
    {
        Parse(a_ini, _user, &_names);
    }

    std::optional<std::string> Settings::Get(std::string_view a_id) const
    {
        const auto key = Key(a_id);
        if (const auto it = _user.find(key); it != _user.end()) {
            return it->second;
        }
        return Default(a_id);
    }

    std::optional<std::string> Settings::Default(std::string_view a_id) const
    {
        const auto it = _defaults.find(Key(a_id));
        return it != _defaults.end() ? std::optional{ it->second } : std::nullopt;
    }

    bool Settings::Set(std::string_view a_id, std::string a_value)
    {
        const auto key = Key(a_id);
        if (Get(a_id) == a_value) {
            return false;
        }
        _names.try_emplace(key, std::string{ Trim(a_id) });
        _user[key] = std::move(a_value);
        return true;
    }

    std::string Settings::UserIni() const
    {
        // By section, in the order the names sort in, each line as the files spell it.
        std::map<std::string, std::vector<std::pair<std::string, std::string>>> sections;
        for (const auto& [key, value] : _user) {
            const auto& id = _names.contains(key) ? _names.at(key) : key;
            const auto  colon = id.rfind(':');
            if (colon == std::string::npos) {
                continue;
            }
            sections[id.substr(colon + 1)].emplace_back(id.substr(0, colon), value);
        }
        std::string out;
        for (const auto& [section, lines] : sections) {
            out += std::format("[{}]\n", section);
            for (const auto& [name, value] : lines) {
                std::string clean;
                clean.reserve(value.size());
                for (const char c : value) {
                    if (c != '\r' && c != '\n') {
                        clean.push_back(c);
                    }
                }
                const bool quote = clean.find(';') != std::string::npos ||
                                   (clean.size() >= 2 && clean.front() == '"' && clean.back() == '"') ||
                                   (!clean.empty() && (std::isspace(static_cast<unsigned char>(clean.front())) != 0 ||
                                                          std::isspace(static_cast<unsigned char>(clean.back())) != 0));
                if (quote) {
                    std::string escaped;
                    escaped.reserve(clean.size());
                    for (const char c : clean) {
                        if (c == '\\' || c == '"') {
                            escaped.push_back('\\');
                        }
                        escaped.push_back(c);
                    }
                    out += std::format("{} = \"{}\"\n", name, escaped);
                } else {
                    out += std::format("{} = {}\n", name, clean);
                }
            }
            out += '\n';
        }
        return out;
    }

    bool Settings::AsBool(std::string_view a_value)
    {
        const auto text = Lower(Trim(a_value));
        return !(text.empty() || text == "0" || text == "false" || text == "0.0");
    }

    int Settings::AsInt(std::string_view a_value)
    {
        const auto text = Trim(a_value);
        if (text.starts_with("0x") || text.starts_with("0X")) {
            std::uint32_t hex = 0;
            const auto    digits = text.substr(2);
            const auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), hex, 16);
            if (ec == std::errc{} && ptr == digits.data() + digits.size()) {
                return static_cast<int>(hex);
            }
        }
        int        value = 0;
        const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (ec != std::errc{} || ptr != text.data() + text.size()) {
            const float f = AsFloat(text);
            if (!std::isfinite(f)) {
                return 0;
            }
            const double d = static_cast<double>(f);
            if (d < -2147483648.0 || d >= 2147483648.0) {
                return 0;
            }
            return static_cast<int>(d);
        }
        return value;
    }

    float Settings::AsFloat(std::string_view a_value)
    {
        const auto text = Trim(a_value);
        if (text.starts_with("0x") || text.starts_with("0X")) {
            std::uint32_t hex = 0;
            const auto    digits = text.substr(2);
            const auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), hex, 16);
            if (ec == std::errc{} && ptr == digits.data() + digits.size()) {
                return static_cast<float>(hex);
            }
        }
        float      value = 0.0f;
        const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        return (ec == std::errc{} && ptr == text.data() + text.size() && std::isfinite(value)) ? value : 0.0f;
    }

    std::string Settings::FromFloat(float a_value)
    {
        auto text = std::format("{:.6f}", a_value);
        text.erase(text.find_last_not_of('0') + 1);
        if (text.ends_with('.')) {
            text.pop_back();
        }
        return text == "-0" ? "0" : text;
    }

    // ---- Conditions ----

    bool Holds(const Json& a_condition, const std::function<bool(int)>& a_group)
    {
        if (a_condition.is_number_integer()) {
            return a_group(a_condition.get<int>());
        }
        if (a_condition.is_array()) {
            return std::ranges::all_of(a_condition, [&](const Json& a_part) { return Holds(a_part, a_group); });
        }
        if (a_condition.is_object()) {
            bool ok = true;
            if (const auto all = a_condition.find("AND"); all != a_condition.end()) {
                ok = ok && (all->is_array() ? std::ranges::all_of(*all, [&](const Json& a_part) { return Holds(a_part, a_group); }) : Holds(*all, a_group));
            }
            if (const auto any = a_condition.find("OR"); any != a_condition.end()) {
                ok = ok && (any->is_array() ? std::ranges::any_of(*any, [&](const Json& a_part) { return Holds(a_part, a_group); }) : Holds(*any, a_group));
            }
            if (const auto not_ = a_condition.find("NOT"); not_ != a_condition.end()) {
                ok = ok && !Holds(*not_, a_group);
            }
            return ok;
        }
        return true;
    }

    // ---- Pages ----

    const Json* PageOf(const Json& a_config, std::string_view a_name)
    {
        const auto sameName = [](std::string_view a_left, std::string_view a_right) {
            if (a_left.empty() || a_right.empty()) {
                return a_left.empty() && a_right.empty();
            }
            return Lower(Trim(a_left)) == Lower(Trim(a_right));
        };
        if (const auto pages = a_config.find("pages"); pages != a_config.end() && pages->is_array() && !pages->empty()) {
            for (const auto& page : *pages) {
                if (sameName(StringOf(page, "pageDisplayName"), a_name)) {
                    return &page;
                }
            }
            // Opening page (""): fall back to root config so root-level customContent (splash logos) and
            // opening-page content are still built when "pages" has no entry with an empty pageDisplayName.
            return a_name.empty() ? &a_config : nullptr;
        }
        // A menu with no pages: its content is its opening page.
        return a_name.empty() ? &a_config : nullptr;
    }

    void EachControl(const Json& a_config, const std::function<void(const Json&)>& a_do)
    {
        const auto each = [&](const Json& a_holder) {
            if (const auto content = a_holder.find("content"); content != a_holder.end() && content->is_array()) {
                for (const auto& control : *content) {
                    a_do(control);
                }
            }
        };
        each(a_config);
        if (const auto pages = a_config.find("pages"); pages != a_config.end() && pages->is_array()) {
            for (const auto& page : *pages) {
                each(page);
            }
        }
    }

    std::string IdOf(const Json& a_control)
    {
        return StringOf(a_control, "id");
    }

    std::string PluginStem(std::string_view a_filename)
    {
        auto name = Trim(a_filename);
        if (const auto slash = name.find_last_of("/\\"); slash != std::string_view::npos) {
            name.remove_prefix(slash + 1);
        }
        if (name.size() > 4) {
            const auto ext = Lower(name.substr(name.size() - 4));
            if (ext == ".esp" || ext == ".esm" || ext == ".esl") {
                name.remove_suffix(4);
            }
        }
        return std::string{ Trim(name) };
    }

    std::string DisplayNameOf(const Json& a_config, std::string_view a_fallback)
    {
        if (const auto display = StringOf(a_config, "displayName"); !display.empty()) {
            return display;
        }
        if (const auto mod = StringOf(a_config, "modName"); !mod.empty()) {
            return mod;
        }
        return std::string{ a_fallback };
    }

    float FloatOf(const Json& a_json, const char* a_key, float a_default)
    {
        if (!a_json.is_object()) {
            return a_default;
        }
        const auto it = a_json.find(a_key);
        if (it == a_json.end()) {
            return a_default;
        }
        if (it->is_number()) {
            const float value = it->get<float>();
            return std::isfinite(value) ? value : a_default;
        }
        if (it->is_string()) {
            const auto text = Trim(it->get_ref<const std::string&>());
            float      value = a_default;
            const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (ec == std::errc{} && ptr == text.data() + text.size() && std::isfinite(value)) {
                return value;
            }
        }
        return a_default;
    }

    std::vector<std::string> OptionsOf(const Json& a_control, const std::map<std::string, std::vector<std::string>>& a_menus)
    {
        if (const auto id = IdOf(a_control); !id.empty()) {
            const auto lowered = Lower(id);
            if (const auto set = a_menus.find(lowered); set != a_menus.end()) {
                return set->second;
            }
            if (const auto set = a_menus.find(id); set != a_menus.end()) {
                return set->second;
            }
            for (const auto& [key, opts] : a_menus) {
                if (Lower(key) == lowered) {
                    return opts;
                }
            }
        }
        std::vector<std::string> options;
        const auto               values = a_control.find("valueOptions");
        if (values != a_control.end() && values->is_object()) {
            if (const auto list = values->find("options"); list != values->end() && list->is_array()) {
                for (const auto& option : *list) {
                    options.push_back(option.is_string() ? option.get<std::string>() : option.dump(-1, ' ', false, Json::error_handler_t::replace));
                }
            }
        }
        return options;
    }

    std::map<int, const Json*> Build(Page& a_page, const Json&, const Json& a_pageJson, const ValueOf& a_value,
        const std::function<bool(int)>& a_group, const std::map<std::string, std::vector<std::string>>& a_menus)
    {
        std::map<int, const Json*> placed;
        const auto                 fill = StringOf(a_pageJson, "cursorFillMode");
        a_page.SetCursorFillMode(Lower(fill) == "toptobottom" ? kTopToBottom : kLeftToRight);
        if (const auto content = a_pageJson.find("customContent"); content != a_pageJson.end() && content->is_object()) {
            a_page.LoadContent(StringOf(*content, "source"), FloatOf(*content, "x", 0.0f), FloatOf(*content, "y", 0.0f));
        }
        const auto list = a_pageJson.find("content");
        if (list == a_pageJson.end() || !list->is_array()) {
            return placed;
        }
        for (const auto& control : *list) {
            const auto type = Lower(StringOf(control, "type"));
            if (type == "hiddentoggle" || type == "image") {
                continue;
            }
            int flags = Flag::kNone;
            if (const auto condition = control.find("groupCondition"); condition != control.end() && !Holds(*condition, a_group)) {
                const auto behaviour = Lower(StringOf(control, "groupBehavior"));
                if (behaviour == "skip") {
                    continue;
                }
                flags = behaviour == "hide" ? Flag::kHidden : Flag::kDisabled;
            }
            if (const auto position = control.find("position"); position != control.end() && position->is_number_integer()) {
                a_page.SetCursorPosition(position->get<int>());
            }
            const auto text = StringOf(control, "text");
            const auto rawValue = a_value(control);
            const auto shown = rawValue.value_or(Shown{});
            int        id = -1;
            if (type == "header") {
                id = a_page.Add(Type::kHeader, text, "", 0.0f, flags, "");
            } else if (type == "empty") {
                id = a_page.Add(Type::kEmpty, "", "", 0.0f, flags, "");
            } else if (type == "text") {
                id = a_page.Add(Type::kText, text, shown.text, 0.0f, flags, "");
            } else if (type == "toggle") {
                id = a_page.Add(Type::kToggle, text, "", shown.number != 0.0f ? 1.0f : 0.0f, flags, "");
            } else if (type == "slider") {
                const auto values = control.find("valueOptions");
                const auto format = values != control.end() && values->contains("formatString") ? StringOf(*values, "formatString") : std::string{ "{0}" };
                id = a_page.Add(Type::kSlider, text, format, shown.number, flags, "");
            } else if (type == "enum" || type == "stepper") {
                const auto options = OptionsOf(control, a_menus);
                const auto at = static_cast<int>(shown.number);
                id = a_page.Add(Type::kMenu, text, at >= 0 && at < static_cast<int>(options.size()) ? options[at] : std::string{}, shown.number, flags, "");
            } else if (type == "menu") {
                id = a_page.Add(Type::kMenu, text, shown.text, 0.0f, flags, "");
            } else if (type == "color") {
                id = a_page.Add(Type::kColor, text, "", shown.number, flags, "");
            } else if (type == "keymap") {
                id = a_page.Add(Type::kKeyMap, text, "", rawValue ? shown.number : -1.0f, flags | Flag::kWithUnmap, "");
            } else if (type == "input") {
                id = a_page.Add(Type::kInput, text, shown.text, 0.0f, flags, "");
            }
            if (id >= 0) {
                placed[id % 256] = &control;
            }
        }
        return placed;
    }
}
