#include "surfaces/mcm/Memory.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>

namespace Lodestar::Mcm::Memory
{
    namespace
    {
        bool Remembers(Type a_type)
        {
            switch (a_type) {
            case Type::kText:
            case Type::kToggle:
            case Type::kSlider:
            case Type::kMenu:
            case Type::kColor:
            case Type::kKeyMap:
            case Type::kInput:
                return true;
            default:
                return false;
            }
        }

        bool SameMod(const ModMemory& a_mod, std::string_view a_name, std::string_view a_file)
        {
            return a_mod.name == a_name && (a_mod.file.empty() || a_file.empty() || a_mod.file == a_file);
        }

        std::string StringOf(const Json& a_json, const char* a_key)
        {
            const auto it = a_json.find(a_key);
            return it != a_json.end() && it->is_string() ? it->get<std::string>() : std::string{};
        }

        bool StartsWithCI(std::string_view a_text, std::string_view a_prefix)
        {
            return a_text.size() >= a_prefix.size() && SameCI(a_text.substr(0, a_prefix.size()), a_prefix);
        }

        bool ContainsCI(const std::vector<std::string>& a_list, std::string_view a_value)
        {
            if (a_value.empty()) {
                return false;
            }
            return std::ranges::any_of(a_list, [&](const std::string& item) { return SameCI(item, a_value); });
        }

        bool AddUniqueCI(std::vector<std::string>& a_list, std::string_view a_value)
        {
            const auto trimmed = Trim(a_value);
            if (trimmed.empty() || ContainsCI(a_list, trimmed)) {
                return false;
            }
            a_list.emplace_back(trimmed);
            return true;
        }

        bool EraseCI(std::vector<std::string>& a_list, std::string_view a_value)
        {
            if (a_value.empty()) {
                return false;
            }
            return std::erase_if(a_list, [&](const std::string& item) { return SameCI(item, a_value); }) > 0;
        }

        void ParseIni(std::string_view a_ini, std::vector<std::string>& a_exclude, std::vector<std::string>* a_include)
        {
            a_exclude.clear();
            if (a_include) {
                a_include->clear();
            }
            // Strip UTF-8 BOM if present.
            if (a_ini.size() >= 3 && static_cast<unsigned char>(a_ini[0]) == 0xEF && static_cast<unsigned char>(a_ini[1]) == 0xBB &&
                static_cast<unsigned char>(a_ini[2]) == 0xBF) {
                a_ini.remove_prefix(3);
            }
            enum class Section
            {
                kExclude,
                kInclude,
                kOther,
            };
            Section     section = Section::kExclude;
            std::size_t pos = 0;
            while (pos < a_ini.size()) {
                const auto nl = a_ini.find('\n', pos);
                auto       line = nl == std::string_view::npos ? a_ini.substr(pos) : a_ini.substr(pos, nl - pos);
                pos = nl == std::string_view::npos ? a_ini.size() : nl + 1;
                line = Trim(line);
                if (line.empty() || line.front() == ';' || line.front() == '#') {
                    continue;
                }
                if (line.front() == '[' && line.back() == ']') {
                    const auto heading = Trim(line.substr(1, line.size() - 2));
                    if (SameCI(heading, "Exclude") || SameCI(heading, "Exclusions")) {
                        section = Section::kExclude;
                    } else if (SameCI(heading, "Include") || SameCI(heading, "Inclusions")) {
                        section = Section::kInclude;
                    } else {
                        section = Section::kOther;
                    }
                    continue;
                }
                if (section == Section::kExclude) {
                    AddUniqueCI(a_exclude, line);
                } else if (section == Section::kInclude && a_include) {
                    AddUniqueCI(*a_include, line);
                }
            }
        }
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

    bool SameCI(std::string_view a_left, std::string_view a_right)
    {
        if (a_left.size() != a_right.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a_left.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(a_left[i])) != std::tolower(static_cast<unsigned char>(a_right[i]))) {
                return false;
            }
        }
        return true;
    }

    std::string_view NormalizePage(std::string_view a_page)
    {
        return Trim(a_page);
    }

    bool SamePage(std::string_view a_left, std::string_view a_right)
    {
        if (a_left.empty() || a_right.empty()) {
            return a_left.empty() && a_right.empty();
        }
        return SameCI(NormalizePage(a_left), NormalizePage(a_right));
    }

    std::string StripMarkup(std::string_view a_text)
    {
        std::string out;
        out.reserve(a_text.size());
        std::size_t i = 0;
        while (i < a_text.size()) {
            if (a_text[i] == '<') {
                const auto close = a_text.find('>', i + 1);
                if (close != std::string_view::npos) {
                    const auto inner = Trim(a_text.substr(i + 1, close - i - 1));
                    const bool isBreak = SameCI(inner, "br") || SameCI(inner, "br/") ||
                                         (inner.size() > 2 && SameCI(inner.substr(0, 2), "br") &&
                                             (std::isspace(static_cast<unsigned char>(inner[2])) || inner[2] == '/'));
                    if (isBreak) {
                        out.push_back(' ');
                    }
                    i = close + 1;
                    continue;
                }
            }
            out.push_back(a_text[i]);
            ++i;
        }
        return std::string{ Trim(out) };
    }

    std::string NormalizeLabel(std::string_view a_text)
    {
        const auto  stripped = StripMarkup(a_text);
        std::string out;
        out.reserve(stripped.size());
        bool inSpace = false;
        for (const unsigned char c : stripped) {
            if (std::isspace(c)) {
                if (!inSpace && !out.empty()) {
                    out.push_back(' ');
                    inSpace = true;
                }
            } else {
                out.push_back(static_cast<char>(std::tolower(c)));
                inSpace = false;
            }
        }
        if (!out.empty() && out.back() == ' ') {
            out.pop_back();
        }
        if (out.size() >= 4 && out.back() == ')') {
            const auto open = out.rfind(" (");
            if (open != std::string::npos && open + 2 < out.size() - 1) {
                bool allDigits = true;
                for (std::size_t i = open + 2; i < out.size() - 1; ++i) {
                    if (!std::isdigit(static_cast<unsigned char>(out[i]))) {
                        allDigits = false;
                        break;
                    }
                }
                if (allDigits) {
                    out.erase(open);
                    return std::string{ Trim(out) };
                }
            }
        }
        return out;
    }

    bool StringsMatch(std::string_view a_left, std::string_view a_right, const TranslateFn& a_translate)
    {
        if (a_left == a_right) {
            return true;
        }
        if (a_left.empty() || a_right.empty()) {
            return false;
        }
        if (SameCI(Trim(a_left), Trim(a_right))) {
            return true;
        }
        if (a_translate) {
            const auto tl = a_translate(a_left);
            const auto tr = a_translate(a_right);
            if (!tl.empty() && !tr.empty() && SameCI(Trim(tl), Trim(tr))) {
                return true;
            }
        }
        return false;
    }

    std::string SectionOf(const Page& a_page, int a_place)
    {
        if (a_place < 0 || a_place >= kPlaces) {
            return {};
        }
        // Pass 1: same column backward.
        for (int i = a_place - 2; i >= 0; i -= 2) {
            const auto* option = a_page.At(i);
            if (option && option->added && option->type == Type::kHeader && !Trim(StripMarkup(option->text)).empty()) {
                return option->text;
            }
        }
        // Pass 2: full-row left-column header fallback for right-column items.
        if ((a_place % 2) == 1) {
            for (int i = a_place - 1; i >= 0; i -= 2) {
                const auto* left = a_page.At(i);
                if (left && left->added && left->type == Type::kHeader && !Trim(StripMarkup(left->text)).empty()) {
                    const auto* right = a_page.At(i + 1);
                    if (!right || !right->added || right->type == Type::kEmpty) {
                        return left->text;
                    }
                }
            }
        }
        return {};
    }

    std::string_view OutcomeKey(Outcome a_outcome)
    {
        switch (a_outcome) {
        case Outcome::kRestored:
            return "restored";
        case Outcome::kUnavailable:
            return "unavailable";
        case Outcome::kFailed:
            return "failed";
        default:
            return "";
        }
    }

    Outcome ClassifyFailure(std::string_view a_why)
    {
        if (StartsWithCI(a_why, "the mod has no page") || SameCI(a_why, "the option is not on its page") ||
            SameCI(a_why, "the option is disabled") || SameCI(a_why, "the option is hidden") ||
            SameCI(a_why, "the menu does not have that choice")) {
            return Outcome::kUnavailable;
        }
        if (SameCI(a_why, "the mod did not take the value") || SameCI(a_why, "the mod did not answer") ||
            SameCI(a_why, "the mod's script could not be called") || SameCI(a_why, "it has no value to put back")) {
            return Outcome::kFailed;
        }
        return Outcome::kFailed;
    }

    bool CanRemember(const Option& a_option)
    {
        return a_option.added && Remembers(a_option.type) && (a_option.flags & (Flag::kDisabled | Flag::kHidden)) == 0 &&
               (!Trim(a_option.state).empty() || !Trim(StripMarkup(a_option.text)).empty());
    }

    bool Setting::SameOptionIgnoringPage(const Setting& a_other) const
    {
        if (type != a_other.type) {
            return false;
        }
        if (!state.empty() || !a_other.state.empty()) {
            return SameCI(state, a_other.state);
        }
        if (label != a_other.label || nth != a_other.nth) {
            return false;
        }
        // Backward-compatibility rule: only compare section when BOTH settings carry one,
        // so legacy v1 entries (section == "") match and upgrade in place instead of duplicating.
        if (!section.empty() && !a_other.section.empty()) {
            return SameCI(Trim(StripMarkup(section)), Trim(StripMarkup(a_other.section)));
        }
        return true;
    }

    bool Setting::SameOption(const Setting& a_other) const
    {
        return SamePage(page, a_other.page) && SameOptionIgnoringPage(a_other);
    }

    void Profile::Remember(std::string_view a_name, std::string_view a_file, Setting a_setting)
    {
        auto mod = std::ranges::find_if(_mods, [&](const ModMemory& m) { return SameMod(m, a_name, a_file); });
        if (mod == _mods.end()) {
            mod = _mods.insert(_mods.end(), ModMemory{ std::string{ a_name }, std::string{ a_file }, {} });
        } else if (mod->file.empty()) {
            mod->file = a_file;
        }
        for (auto& setting : mod->settings) {
            if (setting.SameOption(a_setting)) {
                setting = std::move(a_setting);
                return;
            }
        }
        mod->settings.push_back(std::move(a_setting));
    }

    bool Profile::UpdateIfPresent(std::string_view a_name, std::string_view a_file, const Setting& a_updated)
    {
        const auto mod = std::ranges::find_if(_mods, [&](const ModMemory& m) { return SameMod(m, a_name, a_file); });
        if (mod == _mods.end()) {
            return false;
        }
        for (auto& setting : mod->settings) {
            if (setting.SameOption(a_updated)) {
                setting = a_updated;
                return true;
            }
        }
        return false;
    }

    bool Profile::Forget(std::string_view a_name, std::string_view a_file)
    {
        return std::erase_if(_mods, [&](const ModMemory& m) { return SameMod(m, a_name, a_file); }) > 0;
    }

    bool Profile::ForgetSetting(std::string_view a_name, std::string_view a_file, std::size_t a_index)
    {
        const auto mod = std::ranges::find_if(_mods, [&](const ModMemory& m) { return SameMod(m, a_name, a_file); });
        if (mod == _mods.end() || a_index >= mod->settings.size()) {
            return false;
        }
        mod->settings.erase(mod->settings.begin() + static_cast<std::ptrdiff_t>(a_index));
        if (mod->settings.empty()) {
            _mods.erase(mod);
        }
        return true;
    }

    std::size_t Profile::ForgetMatching(std::string_view a_name, std::string_view a_file,
        const std::function<bool(const Setting&)>& a_pred)
    {
        if (!a_pred) {
            return 0;
        }
        const auto mod = std::ranges::find_if(_mods, [&](const ModMemory& m) { return SameMod(m, a_name, a_file); });
        if (mod == _mods.end()) {
            return 0;
        }
        const auto removed = std::erase_if(mod->settings, a_pred);
        if (mod->settings.empty()) {
            _mods.erase(mod);
        }
        return removed;
    }

    std::size_t Profile::ForgetAllMatching(const std::function<bool(const ModMemory&, const Setting&)>& a_pred)
    {
        if (!a_pred) {
            return 0;
        }
        std::size_t removed = 0;
        for (auto& mod : _mods) {
            removed += std::erase_if(mod.settings, [&](const Setting& s) { return a_pred(mod, s); });
        }
        std::erase_if(_mods, [](const ModMemory& m) { return m.settings.empty(); });
        return removed;
    }

    const ModMemory* Profile::Of(std::string_view a_name, std::string_view a_file) const
    {
        const auto it = std::ranges::find_if(_mods, [&](const ModMemory& m) { return SameMod(m, a_name, a_file); });
        return it != _mods.end() ? &*it : nullptr;
    }

    std::size_t Profile::Count() const
    {
        std::size_t count = 0;
        for (const auto& mod : _mods) {
            count += mod.settings.size();
        }
        return count;
    }

    Json Profile::ToJson() const
    {
        Json mods = Json::array();
        for (const auto& mod : _mods) {
            if (mod.settings.empty()) {
                continue;
            }
            Json settings = Json::array();
            for (const auto& s : mod.settings) {
                Json obj{ { "page", s.page }, { "state", s.state }, { "label", s.label }, { "nth", s.nth },
                    { "type", TypeKey(s.type) }, { "number", s.number }, { "text", s.text } };
                if (!s.section.empty()) {
                    obj["section"] = s.section;
                }
                settings.push_back(std::move(obj));
            }
            mods.push_back({ { "name", mod.name }, { "file", mod.file }, { "settings", std::move(settings) } });
        }
        return { { "version", 1 }, { "mods", std::move(mods) } };
    }

    Profile Profile::FromJson(const Json& a_json)
    {
        Profile    profile;
        const auto mods = a_json.is_object() ? a_json.find("mods") : a_json.end();
        if (!a_json.is_object() || mods == a_json.end() || !mods->is_array()) {
            return profile;
        }
        for (const auto& mod : *mods) {
            if (!mod.is_object()) {
                continue;
            }
            ModMemory  memory{ StringOf(mod, "name"), StringOf(mod, "file"), {} };
            const auto settings = mod.find("settings");
            if (memory.name.empty() || settings == mod.end() || !settings->is_array()) {
                continue;
            }
            for (const auto& s : *settings) {
                if (!s.is_object()) {
                    continue;
                }
                Setting setting;
                setting.page = StringOf(s, "page");
                setting.section = StringOf(s, "section");
                setting.state = StringOf(s, "state");
                setting.label = StringOf(s, "label");
                setting.text = StringOf(s, "text");
                setting.type = TypeOfKey(StringOf(s, "type"));
                if (const auto nth = s.find("nth"); nth != s.end() && nth->is_number_integer()) {
                    setting.nth = (std::max)(0, nth->get<int>());
                }
                if (const auto number = s.find("number"); number != s.end() && number->is_number()) {
                    setting.number = number->get<float>();
                }
                if (Remembers(setting.type)) {
                    memory.settings.push_back(std::move(setting));
                }
            }
            if (!memory.settings.empty()) {
                profile._mods.push_back(std::move(memory));
            }
        }
        return profile;
    }

    std::uint32_t MaskColorInt(std::int32_t a_value)
    {
        return static_cast<std::uint32_t>(a_value) & 0xFFFFFFu;
    }

    std::uint32_t MaskColor(float a_value)
    {
        if (!std::isfinite(a_value)) {
            return 0u;
        }
        const double rounded = static_cast<double>(a_value);
        if (rounded < static_cast<double>((std::numeric_limits<std::int64_t>::min)()) ||
            rounded >= std::ldexp(1.0, 63)) {
            return 0u;
        }
        return static_cast<std::uint32_t>(static_cast<std::uint64_t>(static_cast<std::int64_t>(std::llround(rounded)))) & 0xFFFFFFu;
    }

    std::optional<std::int32_t> SafeRoundInt32(float a_value)
    {
        if (!std::isfinite(a_value)) {
            return std::nullopt;
        }
        const double rounded = std::round(static_cast<double>(a_value));
        if (rounded < -2147483648.0 || rounded >= 2147483648.0) {
            return std::nullopt;
        }
        return static_cast<std::int32_t>(rounded);
    }

    float NormalizeSliderValue(float a_value, float a_min, float a_max, float a_interval)
    {
        if (!std::isfinite(a_value)) {
            return std::isfinite(a_min) ? a_min : 0.0f;
        }
        if (std::isfinite(a_min) && std::isfinite(a_max) && a_max > a_min) {
            float v = std::clamp(a_value, a_min, a_max);
            if (std::isfinite(a_interval) && a_interval > 0.0f) {
                v = std::clamp(a_min + std::round((v - a_min) / a_interval) * a_interval, a_min, a_max);
            }
            return v == 0.0f ? 0.0f : v;
        }
        return a_value;
    }

    bool SliderValuesMatch(float a_left, float a_right, float a_interval)
    {
        if (!std::isfinite(a_left) || !std::isfinite(a_right)) {
            return false;
        }
        const float scale = (std::max)({ 1.0f, std::fabs(a_left), std::fabs(a_right) });
        const float baseTol = 1e-5f * scale;
        const float ulpFloor = 2.0f * std::numeric_limits<float>::epsilon() * scale;
        float       tol = baseTol;
        if (std::isfinite(a_interval) && a_interval > 0.0f) {
            tol = (std::max)(ulpFloor, (std::min)(baseTol, a_interval * 0.49f));
        }
        return std::fabs(a_left - a_right) <= tol;
    }

    int ResolveMenuIndex(const std::vector<std::string>& a_options, const Setting& a_setting, const TranslateFn& a_translate)
    {
        const int count = static_cast<int>(a_options.size());
        const int saved = SafeRoundInt32(a_setting.number).value_or(-1);
        if (!a_setting.text.empty()) {
            if (0 <= saved && saved < count && StringsMatch(a_options[static_cast<std::size_t>(saved)], a_setting.text, a_translate)) {
                return saved;
            }
            for (int i = 0; i < count; ++i) {
                if (StringsMatch(a_options[static_cast<std::size_t>(i)], a_setting.text, a_translate)) {
                    return i;
                }
            }
            return -1;
        }
        return (0 <= saved && saved < count) ? saved : -1;
    }

    bool BackfillMenuText(Setting& a_setting, int a_index, std::string_view a_optionText, std::string_view a_shownText)
    {
        if (a_setting.type != Type::kMenu) {
            return false;
        }
        bool dirty = false;
        if (a_setting.text.empty()) {
            const auto chosen = !a_optionText.empty() ? a_optionText : a_shownText;
            if (!chosen.empty()) {
                a_setting.text = std::string{ chosen };
                dirty = true;
            }
        }
        if (a_index >= 0 && (!std::isfinite(a_setting.number) || std::fabs(a_setting.number - static_cast<float>(a_index)) > 0.5f)) {
            a_setting.number = static_cast<float>(a_index);
            dirty = true;
        }
        return dirty;
    }

    std::optional<Setting> SettingAt(const Page& a_page, int a_place)
    {
        const auto* option = a_page.At(a_place);
        if (!option || !CanRemember(*option)) {
            return std::nullopt;
        }
        Setting setting;
        setting.page = a_page.Name();
        setting.section = SectionOf(a_page, a_place);
        setting.state = option->state;
        setting.label = option->text;
        setting.type = option->type;
        setting.number = option->type == Type::kColor ? static_cast<float>(MaskColor(option->numValue)) : option->numValue;
        setting.text = option->type == Type::kSlider ? std::string{} : option->strValue;  // a slider's is its format
        if (setting.state.empty()) {
            for (int i = 0; i < a_place; ++i) {
                const auto* other = a_page.At(i);
                if (other && other->added && other->state.empty() && other->type == option->type && other->text == option->text) {
                    ++setting.nth;
                }
            }
        }
        return setting;
    }

    int Find(const Page& a_page, const Setting& a_setting, bool a_checkPage)
    {
        if (a_checkPage && !SamePage(a_page.Name(), a_setting.page)) {
            return -1;
        }
        const auto targetSection = a_setting.section.empty() ? std::string{} : std::string{ Trim(StripMarkup(a_setting.section)) };
        const auto matchesSection = [&](int a_place) {
            if (targetSection.empty()) {
                return true;
            }
            const auto sec = SectionOf(a_page, a_place);
            return SameCI(Trim(StripMarkup(sec)), targetSection);
        };

        // Tier 1: exact/CI state match.
        if (!a_setting.state.empty()) {
            for (int i = 0; i < kPlaces; ++i) {
                const auto* option = a_page.At(i);
                if (option && option->added && option->type == a_setting.type && SameCI(option->state, a_setting.state)) {
                    return i;
                }
            }
            // Tier 2: state-loss unique fallback.
            std::vector<int> matches;
            for (int i = 0; i < kPlaces; ++i) {
                const auto* option = a_page.At(i);
                if (option && option->added && option->type == a_setting.type && option->text == a_setting.label &&
                    matchesSection(i)) {
                    matches.push_back(i);
                }
            }
            if (matches.size() == 1) {
                return matches[0];
            }
        } else {
            // Tier 3: exact label + type, section-scoped / stateless-preferred, then nth.
            std::vector<int> stateless;
            std::vector<int> stated;
            std::vector<int> all;
            for (int i = 0; i < kPlaces; ++i) {
                const auto* option = a_page.At(i);
                if (!option || !option->added || option->type != a_setting.type || option->text != a_setting.label) {
                    continue;
                }
                all.push_back(i);
                if (option->state.empty()) {
                    stateless.push_back(i);
                } else {
                    stated.push_back(i);
                }
            }

            if (!targetSection.empty()) {
                std::vector<int> inSection;
                for (const int idx : stateless) {
                    if (matchesSection(idx)) {
                        inSection.push_back(idx);
                    }
                }
                if (inSection.size() == 1) {
                    return inSection[0];
                }
                if (inSection.size() > 1 && a_setting.nth >= 0 && static_cast<std::size_t>(a_setting.nth) < stateless.size() &&
                    matchesSection(stateless[static_cast<std::size_t>(a_setting.nth)])) {
                    return stateless[static_cast<std::size_t>(a_setting.nth)];
                }
            } else {
                if (a_setting.nth >= 0 && static_cast<std::size_t>(a_setting.nth) < stateless.size()) {
                    return stateless[static_cast<std::size_t>(a_setting.nth)];
                }
                if (a_setting.nth >= 0 && static_cast<std::size_t>(a_setting.nth) < all.size()) {
                    return all[static_cast<std::size_t>(a_setting.nth)];
                }
            }

            // Stateless -> stated migration fallback.
            if (stateless.empty()) {
                std::vector<int> candidates;
                for (const int idx : stated) {
                    if (matchesSection(idx)) {
                        candidates.push_back(idx);
                    }
                }
                if (candidates.size() == 1) {
                    return candidates[0];
                }
                if (targetSection.empty() && a_setting.nth >= 0 && static_cast<std::size_t>(a_setting.nth) < candidates.size()) {
                    return candidates[static_cast<std::size_t>(a_setting.nth)];
                }
            }
        }

        // Tier 4: safe normalized label fallback, uniqueness-gated.
        const auto normTarget = NormalizeLabel(a_setting.label);
        if (normTarget.empty()) {
            return -1;
        }
        std::vector<int> matches;
        for (int i = 0; i < kPlaces; ++i) {
            const auto* option = a_page.At(i);
            if (option && option->added && option->type == a_setting.type && NormalizeLabel(option->text) == normTarget &&
                matchesSection(i)) {
                matches.push_back(i);
            }
        }
        return matches.size() == 1 ? matches[0] : -1;
    }

    bool AsRemembered(const Option& a_option, const Setting& a_setting, const TranslateFn& a_translate, float a_sliderInterval)
    {
        switch (a_setting.type) {
        case Type::kToggle:
            return (a_option.numValue != 0.0f) == (a_setting.number != 0.0f);
        case Type::kSlider:
            return SliderValuesMatch(a_option.numValue, a_setting.number, a_sliderInterval);
        case Type::kColor:
            return std::isfinite(a_option.numValue) && std::isfinite(a_setting.number) &&
                   MaskColor(a_option.numValue) == MaskColor(a_setting.number);
        case Type::kKeyMap:
            {
                const auto optKey = SafeRoundInt32(a_option.numValue);
                const auto setKey = SafeRoundInt32(a_setting.number);
                return optKey && setKey && *optKey == *setKey;
            }
        case Type::kMenu:
            if (a_setting.text.empty()) {
                return false;
            }
            return StringsMatch(a_option.strValue, a_setting.text, a_translate);
        case Type::kText:
            return StringsMatch(a_option.strValue, a_setting.text, a_translate);
        case Type::kInput:
            return a_option.strValue == a_setting.text;
        default:
            return true;
        }
    }

    bool AsRemembered(const Option& a_option, const Setting& a_setting)
    {
        return AsRemembered(a_option, a_setting, {}, 0.0f);
    }

    bool ValidProfileName(std::string_view a_name)
    {
        if (a_name.empty() || a_name.size() > 40) {
            return false;
        }
        bool something = false;
        for (const unsigned char c : a_name) {
            if (c < 0x20 || std::string_view{ "<>:\"/\\|?*" }.find(static_cast<char>(c)) != std::string_view::npos) {
                return false;
            }
            something = something || (c != '.' && c != ' ');
        }
        if (!something || a_name.back() == '.' || a_name.back() == ' ') {
            return false;
        }
        // Not memory.json, which names the active profile, nor a name Windows keeps for a device.
        std::string upper;
        for (const char c : a_name) {
            upper += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        static constexpr std::string_view kReserved[] = { "MEMORY", "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5",
            "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
        return std::ranges::find(kReserved, std::string_view{ upper }) == std::end(kReserved);
    }

    AutoRestore AutoRestoreOf(std::string_view a_key)
    {
        if (SameCI(a_key, "newgame")) {
            return AutoRestore::kNewGame;
        }
        if (SameCI(a_key, "manual")) {
            return AutoRestore::kManual;
        }
        return AutoRestore::kBoth;
    }

    std::string_view AutoRestoreKey(AutoRestore a_mode)
    {
        switch (a_mode) {
        case AutoRestore::kNewGame:
            return "newgame";
        case AutoRestore::kManual:
            return "manual";
        default:
            return "both";
        }
    }

    void Exclusions::LoadDefaults(std::string_view a_ini)
    {
        ParseIni(a_ini, _defaultExclude, nullptr);
    }

    void Exclusions::LoadUser(std::string_view a_ini)
    {
        ParseIni(a_ini, _userExclude, &_userInclude);
    }

    ExclusionKind Exclusions::KindOf(std::string_view a_name, std::string_view a_file) const
    {
        const auto name = Trim(a_name);
        const auto file = Trim(a_file);
        if (ContainsCI(_userInclude, file) || ContainsCI(_userInclude, name)) {
            return ExclusionKind::kNone;
        }
        if (ContainsCI(_userExclude, file) || ContainsCI(_userExclude, name)) {
            return ExclusionKind::kUser;
        }
        if (ContainsCI(_defaultExclude, file) || ContainsCI(_defaultExclude, name)) {
            return ExclusionKind::kDefault;
        }
        return ExclusionKind::kNone;
    }

    bool Exclusions::Exclude(std::string_view a_name, std::string_view a_file)
    {
        const auto name = Trim(a_name);
        const auto file = Trim(a_file);
        const auto canonical = !file.empty() ? file : name;
        if (canonical.empty()) {
            return false;
        }
        bool changed = EraseCI(_userInclude, file);
        changed = EraseCI(_userInclude, name) || changed;
        if (!ContainsCI(_defaultExclude, file) && !ContainsCI(_defaultExclude, name)) {
            changed = AddUniqueCI(_userExclude, canonical) || changed;
        }
        return changed;
    }

    bool Exclusions::Include(std::string_view a_name, std::string_view a_file)
    {
        const auto name = Trim(a_name);
        const auto file = Trim(a_file);
        bool       changed = EraseCI(_userExclude, file);
        changed = EraseCI(_userExclude, name) || changed;
        if (ContainsCI(_defaultExclude, file)) {
            changed = AddUniqueCI(_userInclude, file) || changed;
        }
        if (ContainsCI(_defaultExclude, name)) {
            changed = AddUniqueCI(_userInclude, name) || changed;
        }
        return changed;
    }

    std::string Exclusions::FormatUserIni() const
    {
        std::string out =
            "; Lodestar MCM Memory — User Exclusions\n"
            "; Mods listed under [Exclude] are skipped by MCM Memory (never recorded or restored).\n"
            "; Match by plugin filename (e.g. SomeMod.esp) or MCM display name (case-insensitive).\n"
            "; List a mod under [Include] to re-enable it even if it appears in default-exclusions.ini.\n"
            "\n"
            "[Exclude]\n";
        for (const auto& entry : _userExclude) {
            out += entry;
            out += '\n';
        }
        if (!_userInclude.empty()) {
            out += "\n[Include]\n";
            for (const auto& entry : _userInclude) {
                out += entry;
                out += '\n';
            }
        }
        return out;
    }

    std::string_view TypeKey(Type a_type)
    {
        switch (a_type) {
        case Type::kText:
            return "text";
        case Type::kToggle:
            return "toggle";
        case Type::kSlider:
            return "slider";
        case Type::kMenu:
            return "menu";
        case Type::kColor:
            return "color";
        case Type::kKeyMap:
            return "keymap";
        case Type::kInput:
            return "input";
        default:
            return "";
        }
    }

    Type TypeOfKey(std::string_view a_key)
    {
        for (const auto type : { Type::kText, Type::kToggle, Type::kSlider, Type::kMenu, Type::kColor, Type::kKeyMap, Type::kInput }) {
            if (TypeKey(type) == a_key) {
                return type;
            }
        }
        return Type::kEmpty;
    }
}
