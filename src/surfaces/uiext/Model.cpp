#include "surfaces/uiext/Model.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <random>


namespace Lodestar::UiExt
{
    namespace
    {
        constexpr std::string_view kSeparator = ";;";

        constexpr std::string_view kSquadCommands[]{ "StopWaiting", "StartWaiting", "Teleport", "Inventory" };

        // As JavaScript's String.split(a_separator) does: an empty text is one empty piece.
        std::vector<std::string_view> Split(std::string_view a_text, char a_separator)
        {
            std::vector<std::string_view> pieces;
            for (std::size_t start = 0;;) {
                const auto end = a_text.find(a_separator, start);
                pieces.push_back(a_text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
                if (end == std::string_view::npos) {
                    return pieces;
                }
                start = end + 1;
            }
        }

        // The movie's clean(): one trailing comma dropped.
        std::string_view Cleaned(std::string_view a_text)
        {
            return !a_text.empty() && a_text.back() == ',' ? a_text.substr(0, a_text.size() - 1) : a_text;
        }

        // JavaScript's parseInt for what Papyrus writes: the whole number at the start, 0 when there is none.
        int Leading(std::string_view a_text)
        {
            int value = 0;
            std::from_chars(a_text.data(), a_text.data() + a_text.size(), value);
            return value;
        }

        int Whole(double a_number)
        {
            return std::isfinite(a_number) ? static_cast<int>(static_cast<std::int64_t>(a_number)) : 0;
        }

        // Papyrus writes its ints in full ("-1", "12"). Anything else is 0.
        int Number(std::string_view a_text)
        {
            int value = 0;
            const auto [end, error] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), value);
            return error == std::errc{} && end == a_text.data() + a_text.size() ? value : 0;
        }

        // The movie dropped one space from the end of each wheel value.
        std::string Trimmed(std::string a_text)
        {
            if (!a_text.empty() && a_text.back() == ' ') {
                a_text.pop_back();
            }
            return a_text;
        }

        std::string Shown(const std::string& a_text, const Translate& a_translate)
        {
            return a_text.starts_with('$') && a_translate ? a_translate(a_text) : a_text;
        }

        std::string ShownOr(const std::string& a_key, std::string_view a_fallback, const Translate& a_translate)
        {
            const std::string text = Shown(a_key, a_translate);
            return text.empty() || text == a_key ? std::string{ a_fallback } : text;
        }

        std::string StringField(const Json& a_obj, const char* a_key)
        {
            const auto it = a_obj.find(a_key);
            return it != a_obj.end() && it->is_string() ? it->get<std::string>() : std::string{};
        }

        std::optional<std::uint32_t> ParseAltStartId(const Json& a_value)
        {
            if (a_value.is_number_integer() || a_value.is_number_unsigned()) {
                const auto v = a_value.get<std::int64_t>();
                return v >= 0 && v <= 0x00FFFFFF ? std::optional<std::uint32_t>{ static_cast<std::uint32_t>(v) } : std::nullopt;
            }
            if (!a_value.is_string()) {
                return std::nullopt;
            }
            std::string_view text = a_value.get_ref<const std::string&>();
            while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
                text.remove_prefix(1);
            }
            while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
                text.remove_suffix(1);
            }
            if (text.empty()) {
                return std::nullopt;
            }
            int base = 10;
            if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
                text.remove_prefix(2);
                base = 16;
            }
            std::uint32_t value = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, base);
            if (error != std::errc{} || end != text.data() + text.size() || value > 0x00FFFFFFu) {
                return std::nullopt;
            }
            return value;
        }

        std::size_t PickRandomIndex(std::size_t a_count)
        {
            if (a_count <= 1) {
                return 0;
            }
            thread_local std::mt19937 rng{ std::random_device{}() };
            std::uniform_int_distribution<std::size_t> dist{ 0, a_count - 1 };
            return dist(rng);
        }

        // An unsigned number from a_text up to the next "|", or the end. Moves a_text past it and the "|".
        std::optional<std::uint32_t> TakeSerial(std::string_view& a_text)
        {
            const auto    bar = a_text.find('|');
            const auto    field = a_text.substr(0, bar);
            std::uint32_t value = 0;
            const auto [end, error] = std::from_chars(field.data(), field.data() + field.size(), value);
            if (field.empty() || error != std::errc{} || end != field.data() + field.size()) {
                return std::nullopt;
            }
            a_text = bar == std::string_view::npos ? std::string_view{} : a_text.substr(bar + 1);
            return value;
        }

        std::optional<int> WholePlace(std::string_view a_text)
        {
            int value = 0;
            const auto [end, error] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), value);
            if (a_text.empty() || error != std::errc{} || end != a_text.data() + a_text.size()) {
                return std::nullopt;
            }
            return value;
        }

        ModEvent Event(std::string a_name, std::string a_text = {}, float a_number = 0.0f, std::uint32_t a_form = 0)
        {
            return { std::move(a_name), std::move(a_text), a_number, a_form };
        }

        bool InRange(int a_place, std::size_t a_size)
        {
            return a_place >= 0 && static_cast<std::size_t>(a_place) < a_size;
        }
    }

    std::uint32_t FormIdOf(double a_number)
    {
        // Through 64 bits: a negative id wraps into the form ids above 0x7FFFFFFF.
        return std::isfinite(a_number) ? static_cast<std::uint32_t>(static_cast<std::int64_t>(a_number)) : 0;
    }

    std::uint32_t FormIdOf(std::string_view a_decimal)
    {
        std::int64_t value = 0;
        const auto [end, error] = std::from_chars(a_decimal.data(), a_decimal.data() + a_decimal.size(), value);
        return error == std::errc{} && end == a_decimal.data() + a_decimal.size() ? static_cast<std::uint32_t>(value) : 0;
    }

    bool IsSquadCommand(std::string_view a_command)
    {
        return std::ranges::find(kSquadCommands, a_command) != std::end(kSquadCommands);
    }

    Kind KindOfFile(std::string_view a_url)
    {
        const auto slash = a_url.find_last_of("/\\");
        std::string name{ slash == std::string_view::npos ? a_url : a_url.substr(slash + 1) };
        std::ranges::transform(name, name.begin(), [](unsigned char a_char) { return static_cast<char>(std::tolower(a_char)); });
        if (name.ends_with(".swf")) {
            name.resize(name.size() - 4);
        }
        if (name == "listmenu") {
            return Kind::kList;
        }
        if (name == "textentrymenu") {
            return Kind::kText;
        }
        if (name == "wheelmenu") {
            return Kind::kWheel;
        }
        for (const auto& [stem, kind] : { std::pair{ std::string_view{ "uilib_1_listmenu" }, Kind::kUiLibList },
                 std::pair{ std::string_view{ "uilib_1_textinputmenu" }, Kind::kUiLibText },
                 std::pair{ std::string_view{ "mfc_menu" }, Kind::kSquad },
                 std::pair{ std::string_view{ "quickitemmenu" }, Kind::kItems },
                 std::pair{ std::string_view{ "b612_traitsmenut" }, Kind::kTraits },
                 std::pair{ std::string_view{ "homeowner" }, Kind::kHomeowner },
                 std::pair{ std::string_view{ "homeownerpapers" }, Kind::kMortgage },
                 std::pair{ std::string_view{ "alternateperspectivemenu" }, Kind::kAltStart } }) {
            if (name == stem) {
                return kind;
            }
        }
        return Kind::kNone;
    }

    std::string_view NameOf(Kind a_kind)
    {
        switch (a_kind) {
        case Kind::kList:
        case Kind::kUiLibList:
            return "list";
        case Kind::kText:
        case Kind::kUiLibText:
            return "text";
        case Kind::kWheel:
            return "wheel";
        case Kind::kSquad:
            return "squad";
        case Kind::kItems:
            return "items";
        case Kind::kTraits:
            return "traits";
        case Kind::kHomeowner:
            return "homeowner";
        case Kind::kMortgage:
            return "mortgage";
        case Kind::kAltStart:
            return "altstart";
        default:
            return "";
        }
    }

    std::optional<Entry> ParseEntry(std::string_view a_line)
    {
        std::vector<std::string_view> fields;
        for (std::size_t start = 0;;) {
            const auto end = a_line.find(kSeparator, start);
            fields.push_back(a_line.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
            if (end == std::string_view::npos) {
                break;
            }
            start = end + kSeparator.size();
        }
        if (fields[0].empty()) {
            return std::nullopt;
        }
        fields.resize(std::max<std::size_t>(fields.size(), 4));
        Entry entry;
        entry.text = fields[0];
        entry.parent = Number(fields[1]);
        entry.idText = fields[2];
        entry.id = Number(fields[2]);
        entry.callback = Number(fields[3]);
        return entry;
    }

    void Menu::Reset(Kind a_kind)
    {
        *this = Menu{};
        _kind = a_kind;
        if (a_kind == Kind::kAltStart) {
            ResetAltStart();
        }
    }

    void Menu::AddEntries(const std::vector<std::string>& a_lines)
    {
        for (const auto& line : a_lines) {
            if (auto entry = ParseEntry(line)) {
                _entries.push_back(std::move(*entry));
            }
        }
    }

    bool Menu::HasChildren(std::size_t a_place) const
    {
        if (a_place >= _entries.size()) {
            return false;
        }
        const int id = _entries[a_place].id;
        return std::ranges::any_of(_entries, [id](const Entry& a_entry) { return a_entry.parent == id; });
    }

    void Menu::SetWheelStrings(Strings a_which, const std::vector<std::string>& a_values)
    {
        for (std::size_t i = 0; i < a_values.size() && i < kPlaces; ++i) {
            auto& option = _options[i];
            auto& field = a_which == Strings::kText ? option.text : a_which == Strings::kLabel ? option.label : option.icon;
            field = Trimmed(a_values[i]);
        }
    }

    void Menu::SetWheelColors(bool a_icon, const std::vector<int>& a_values)
    {
        for (std::size_t i = 0; i < a_values.size() && i < kPlaces; ++i) {
            (a_icon ? _options[i].iconColor : _options[i].textColor) = a_values[i];
        }
    }

    void Menu::SetWheelEnabled(const std::vector<double>& a_values)
    {
        for (std::size_t i = 0; i < a_values.size() && i < kPlaces; ++i) {
            _options[i].enabled = !(a_values[i] < 1.0);
        }
    }

    bool Menu::Enabled(int a_place) const
    {
        return a_place >= 0 && static_cast<std::size_t>(a_place) < kPlaces && _options[a_place].enabled;
    }

    void Menu::SetUiLibOptions(const std::vector<std::string>& a_options)
    {
        _entries.clear();
        for (const auto& option : a_options) {
            std::string lower = option;
            std::ranges::transform(lower, lower.begin(), [](unsigned char a_char) { return static_cast<char>(std::tolower(a_char)); });
            if (lower.empty() || lower == "none") {
                break;
            }
            const int place = static_cast<int>(_entries.size());
            _entries.push_back({ option, -1, place, std::to_string(place), -1 });
        }
    }

    void Menu::SetUiLibParams(std::string a_title, int a_start, int a_default)
    {
        _title = std::move(a_title);
        _start = a_start;
        _default = a_default;
    }

    void Menu::SetUiLibText(std::string a_title, std::string a_text)
    {
        _title = std::move(a_title);
        _text = std::move(a_text);
    }

    void Menu::SetFollowers(std::string_view a_all, std::string_view a_off)
    {
        _followers.clear();
        // The movie shows nothing for an empty first string, whatever the second says.
        if (a_all.empty()) {
            return;
        }
        const auto all = Split(Cleaned(a_all), ',');
        for (std::size_t i = 0; i + 1 < all.size(); i += 2) {
            if (!all[i].empty() && !all[i + 1].empty()) {
                _followers.push_back({ std::string{ all[i] }, std::string{ all[i + 1] }, true });
            }
        }
        if (a_off.empty()) {
            return;
        }
        const auto off = Split(Cleaned(a_off), ',');
        for (std::size_t i = 0; i + 1 < off.size(); i += 2) {
            for (auto& follower : _followers) {
                if (follower.id == off[i + 1]) {
                    follower.enabled = false;
                }
            }
        }
    }

    void Menu::AddItem(std::string a_text, double a_id, std::string a_mod, double a_equip)
    {
        _items.push_back({ std::move(a_text), std::move(a_mod), Whole(a_id), std::clamp(Whole(a_equip), 0, 4) });
    }

    void Menu::AddTrait(std::string a_title, std::string a_description, std::string a_image)
    {
        _traits.push_back({ std::move(a_title), std::move(a_description), std::move(a_image) });
    }

    void Menu::SetTraitLimits(int a_min, int a_max, bool a_setMin, bool a_setMax)
    {
        if (a_setMin) {
            _min = a_min;
        }
        if (a_setMax) {
            _max = a_max;
        }
    }

    bool Menu::HasImage(std::string_view a_image) const
    {
        return !a_image.empty() && std::ranges::any_of(_traits, [&](const Trait& a_trait) { return a_trait.image == a_image; });
    }

    void Menu::SetHouses(std::string_view a_data)
    {
        _houses.clear();
        const auto pieces = Split(a_data, '|');
        for (std::size_t i = 1; i < pieces.size(); ++i) {
            const auto numbers = Split(pieces[i], ',');
            _houses.push_back({ Leading(numbers[0]), numbers.size() > 1 ? Leading(numbers[1]) : 0 });
        }
    }

    void Menu::SetPapers(const std::vector<double>& a_values)
    {
        for (std::size_t i = 0; i < _papers.size(); ++i) {
            _papers[i] = i < a_values.size() ? Whole(a_values[i]) : 0;
        }
        _payKey = a_values.size() > 5 ? Whole(a_values[5]) : 0;
    }

    void Menu::ResetAltStart()
    {
        _startCategories.clear();
        _startCategories.push_back({ "$AltPersp_None", "$AltPersp_NoneDescr", "", 0, true, false, {} });
        _startCategories.push_back({ "$AltPersp_Random", "$AltPersp_RandomDescr", "", 0, false, true, {} });
    }

    void Menu::AddAltStartJson(std::string_view a_json, const ModLoaded& a_isLoaded)
    {
        const auto parsed = Json::parse(a_json.begin(), a_json.end(), nullptr, false);
        if (!parsed.is_array()) {
            return;
        }
        auto loaded = [&](std::string_view a_mod) {
            return !a_mod.empty() && (!a_isLoaded || a_isLoaded(a_mod));
        };
        for (const auto& item : parsed) {
            if (!item.is_object()) {
                continue;
            }
            const std::string mod = StringField(item, "mod");
            const std::string text = StringField(item, "text");
            const std::string description = StringField(item, "description");
            if (text.empty()) {
                continue;
            }
            const auto subsIt = item.find("suboptions");
            if (subsIt != item.end() && subsIt->is_array() && !subsIt->empty()) {
                StartCategory cat;
                cat.text = text;
                cat.description = description;
                cat.mod = mod;
                std::size_t concreteCount = 0;
                for (const auto& sub : *subsIt) {
                    if (!sub.is_object()) {
                        continue;
                    }
                    const std::string subText = StringField(sub, "text");
                    const auto        idIt = sub.find("id");
                    if (subText.empty() || idIt == sub.end()) {
                        continue;
                    }
                    const auto parsedId = ParseAltStartId(*idIt);
                    if (!parsedId) {
                        continue;
                    }
                    std::string subMod = StringField(sub, "mod");
                    if (subMod.empty()) {
                        subMod = mod;
                    }
                    std::string subDesc = StringField(sub, "description");
                    if (subDesc.empty()) {
                        subDesc = description;
                    }
                    if (*parsedId == 0u) {
                        cat.suboptions.push_back({ subText, subDesc, subMod, 0u, true });
                    } else if (loaded(subMod)) {
                        cat.suboptions.push_back({ subText, subDesc, subMod, *parsedId, false });
                        ++concreteCount;
                    }
                }
                if (concreteCount > 0) {
                    _startCategories.push_back(std::move(cat));
                }
                continue;
            }
            const auto idIt = item.find("id");
            if (idIt == item.end()) {
                continue;
            }
            const auto parsedId = ParseAltStartId(*idIt);
            if (!parsedId || *parsedId == 0u || !loaded(mod)) {
                continue;
            }
            _startCategories.push_back({ text, description, mod, *parsedId, false, false, {} });
        }
    }

    void Menu::Apply(const Answer& a_answer)
    {
        if (a_answer.type == Answer::Type::kSquadToggle && InRange(a_answer.place, _followers.size())) {
            _followers[static_cast<std::size_t>(a_answer.place)].enabled = a_answer.accepted;
        } else if (a_answer.type == Answer::Type::kSquadHide && InRange(a_answer.place, _followers.size())) {
            _followers.erase(_followers.begin() + a_answer.place);
        }
    }

    Json Menu::State(std::uint32_t a_serial, const Translate& a_translate) const
    {
        Json state{ { "serial", a_serial } };
        if (_kind == Kind::kNone) {
            return state;
        }
        state["kind"] = NameOf(_kind);
        switch (_kind) {
        case Kind::kList:
        case Kind::kUiLibList:
            {
                Json entries = Json::array();
                for (const auto& entry : _entries) {
                    entries.push_back({ { "id", entry.id },
                        { "parent", entry.parent },
                        { "callback", entry.callback },
                        { "text", Shown(entry.text, a_translate) } });
                }
                state["entries"] = std::move(entries);
                state["sort"] = _sort;
                if (_kind == Kind::kUiLibList) {
                    state["title"] = Shown(_title, a_translate);
                    state["start"] = _start;
                    state["default"] = _default;
                }
                break;
            }
        case Kind::kText:
        case Kind::kUiLibText:
            state["text"] = _kind == Kind::kUiLibText ? Shown(_text, a_translate) : _text;
            if (_kind == Kind::kUiLibText) {
                state["title"] = Shown(_title, a_translate);
                state["empty"] = true;
            }
            break;
        case Kind::kSquad:
            {
                Json followers = Json::array();
                for (const auto& follower : _followers) {
                    followers.push_back({ { "name", follower.name }, { "enabled", follower.enabled } });
                }
                state["followers"] = std::move(followers);
                break;
            }
        case Kind::kItems:
            {
                Json items = Json::array();
                for (const auto& item : _items) {
                    items.push_back({ { "text", Shown(item.text, a_translate) }, { "equip", item.equip } });
                }
                state["items"] = std::move(items);
                break;
            }
        case Kind::kTraits:
            {
                Json traits = Json::array();
                for (const auto& trait : _traits) {
                    traits.push_back({ { "title", Shown(trait.title, a_translate) },
                        { "description", Shown(trait.description, a_translate) },
                        { "image", trait.image } });
                }
                state["traits"] = std::move(traits);
                state["min"] = _min;
                state["max"] = _max;
                break;
            }
        case Kind::kHomeowner:
            {
                // The movie wrote each house's name and text from keys it made itself.
                Json houses = Json::array();
                for (std::size_t i = 0; i < _houses.size(); ++i) {
                    const std::string key = "$BIGTRAIT_HOME" + std::to_string(i + 1);
                    houses.push_back({ { "title", Shown(key, a_translate) },
                        { "text", Shown(key + "_DESC", a_translate) },
                        { "price", _houses[i].price },
                        { "weekly", _houses[i].weekly } });
                }
                state["houses"] = std::move(houses);
                break;
            }
        case Kind::kMortgage:
            state["installments"] = _papers[0];
            state["installmentAmount"] = _papers[1];
            state["totalDebt"] = _papers[2];
            state["amountPaid"] = _papers[3];
            state["remaining"] = _papers[4];
            state["canPay"] = CanPay();
            break;
        case Kind::kAltStart:
            {
                state["title"] = ShownOr("$AltPersp_SelectMenu", "Choose your fate", a_translate);
                state["noSubOptions"] = ShownOr("$AltPersp_NoSubOptions", "No additional options available.", a_translate);
                Json categories = Json::array();
                for (const auto& cat : _startCategories) {
                    Json subs = Json::array();
                    for (const auto& sub : cat.suboptions) {
                        subs.push_back({
                            { "text", sub.isRandom ? ShownOr(sub.text, "Random", a_translate) : Shown(sub.text, a_translate) },
                            { "description", Shown(sub.description, a_translate) },
                            { "isRandom", sub.isRandom },
                        });
                    }
                    const std::string catText = cat.isNone     ? ShownOr(cat.text, "None", a_translate)
                                                : cat.isRandom ? ShownOr(cat.text, "Random", a_translate)
                                                               : Shown(cat.text, a_translate);
                    const std::string catDesc =
                        cat.isNone     ? ShownOr(cat.description, "Begin your journey in the Resting Pilgrim (Helgen's Inn).", a_translate)
                        : cat.isRandom ? ShownOr(cat.description, "Randomly select an available starting quest.", a_translate)
                                       : Shown(cat.description, a_translate);
                    categories.push_back({
                        { "text", catText },
                        { "description", catDesc },
                        { "isNone", cat.isNone },
                        { "isRandom", cat.isRandom },
                        { "suboptions", std::move(subs) },
                    });
                }
                state["categories"] = std::move(categories);
                break;
            }
        case Kind::kWheel:
            {
                Json options = Json::array();
                for (const auto& option : _options) {
                    options.push_back({ { "text", Shown(option.text, a_translate) },
                        { "label", Shown(option.label, a_translate) },
                        { "icon", option.icon },
                        { "iconColor", option.iconColor },
                        { "textColor", option.textColor },
                        { "enabled", option.enabled } });
                }
                state["options"] = std::move(options);
                state["selected"] = _selected;
                state["form"] = _form;
                break;
            }
        default:
            break;
        }
        return state;
    }

    std::optional<Answer> ParseAnswer(std::string_view a_message)
    {
        Answer           answer;
        std::string_view rest;
        bool             known = false;
        for (const auto& [prefix, type] : { std::pair{ std::string_view{ "list|" }, Answer::Type::kList },
                 std::pair{ std::string_view{ "text|" }, Answer::Type::kText },
                 std::pair{ std::string_view{ "wheelfocus|" }, Answer::Type::kWheelFocus },
                 std::pair{ std::string_view{ "wheel|" }, Answer::Type::kWheel },
                 std::pair{ std::string_view{ "squad|" }, Answer::Type::kSquadClose },
                 std::pair{ std::string_view{ "items|" }, Answer::Type::kItem },
                 std::pair{ std::string_view{ "traits|" }, Answer::Type::kTraits },
                 std::pair{ std::string_view{ "homeowner|" }, Answer::Type::kHomeowner },
                 std::pair{ std::string_view{ "mortgage|" }, Answer::Type::kMortgageClose },
                 std::pair{ std::string_view{ "altstart|" }, Answer::Type::kAltStart } }) {
            if (a_message.starts_with(prefix)) {
                answer.type = type;
                rest = a_message.substr(prefix.size());
                known = true;
                break;
            }
        }
        if (!known) {
            return std::nullopt;
        }
        const bool hasBar = rest.find('|') != std::string_view::npos;
        const auto serial = TakeSerial(rest);
        if (!serial || !hasBar) {
            return std::nullopt;
        }
        answer.serial = *serial;
        if (answer.type == Answer::Type::kSquadClose) {
            // "command|<c>", "toggle|<place>|<on>", "hide|<place>" or "close".
            const auto parts = Split(rest, '|');
            if (parts[0] == "close" && parts.size() == 1) {
                return answer;
            }
            if (parts[0] == "command" && parts.size() == 2 && !parts[1].empty()) {
                answer.type = Answer::Type::kSquadCommand;
                answer.text = parts[1];
                return answer;
            }
            const auto place = parts.size() > 1 ? WholePlace(parts[1]) : std::nullopt;
            if (parts[0] == "toggle" && parts.size() == 3 && place && (parts[2] == "0" || parts[2] == "1")) {
                answer.type = Answer::Type::kSquadToggle;
                answer.place = *place;
                answer.accepted = parts[2] == "1";
                return answer;
            }
            if (parts[0] == "hide" && parts.size() == 2 && place) {
                answer.type = Answer::Type::kSquadHide;
                answer.place = *place;
                return answer;
            }
            return std::nullopt;
        }
        if (answer.type == Answer::Type::kMortgageClose) {
            if (rest == "pay") {
                answer.type = Answer::Type::kMortgagePay;
            } else if (rest != "close") {
                return std::nullopt;
            }
            return answer;
        }
        if (answer.type == Answer::Type::kHomeowner) {
            const auto parts = Split(rest, '|');
            const auto house = parts.size() == 2 ? WholePlace(parts[1]) : std::nullopt;
            if (!house || (parts[0] != "visit" && parts[0] != "purchase")) {
                return std::nullopt;
            }
            answer.text = parts[0];
            answer.place = *house;
            return answer;
        }
        if (answer.type == Answer::Type::kTraits) {
            // The chosen indexes, in the order chosen: "4,17", or nothing.
            answer.text = rest;
            return answer;
        }
        if (answer.type == Answer::Type::kAltStart) {
            // "<category>" or "<category>|<sub>", or "-1" when cancelled.
            const auto parts = Split(rest, '|');
            if (parts.empty() || parts.size() > 2) {
                return std::nullopt;
            }
            const auto place = WholePlace(parts[0]);
            if (!place) {
                return std::nullopt;
            }
            answer.place = *place;
            if (parts.size() == 2) {
                const auto sub = WholePlace(parts[1]);
                if (!sub) {
                    return std::nullopt;
                }
                answer.sub = *sub;
            }
            return answer;
        }
        if (answer.type == Answer::Type::kText) {
            // "<accepted>|<text>", and the text may hold "|".
            const auto bar = rest.find('|');
            if (bar == std::string_view::npos || (rest.substr(0, bar) != "0" && rest.substr(0, bar) != "1")) {
                return std::nullopt;
            }
            answer.accepted = rest[0] == '1';
            answer.text = rest.substr(bar + 1);
            return answer;
        }
        const auto place = WholePlace(rest);
        if (!place) {
            return std::nullopt;
        }
        answer.place = *place;
        return answer;
    }

    std::optional<Reply> ReplyTo(const Menu& a_menu, const Answer& a_answer)
    {
        Reply reply;
        switch (a_answer.type) {
        case Answer::Type::kList:
            {
                if (!IsList(a_menu.GetKind())) {
                    return std::nullopt;
                }
                if (a_menu.GetKind() == Kind::kUiLibList) {
                    // One event: the entry chosen, or the one that was active as the menu opened.
                    const auto place = a_answer.place == -1 ? a_menu.Start() : a_answer.place;
                    if (a_answer.place != -1 && !InRange(a_answer.place, a_menu.Entries().size())) {
                        return std::nullopt;
                    }
                    reply.events = { Event("UILIB_1_listMenuClose", "", static_cast<float>(place)) };
                    reply.sound = a_answer.place == -1 ? nullptr : "UIMenuOK";
                    reply.close = true;
                    return reply;
                }
                if (a_answer.place == -1) {
                    reply.events = { Event("UIListMenu_SelectItemText", "", -1.0f), Event("UIListMenu_SelectItem", "-1", -1.0f) };
                } else {
                    const auto& entries = a_menu.Entries();
                    if (a_answer.place < 0 || static_cast<std::size_t>(a_answer.place) >= entries.size() ||
                        a_menu.HasChildren(static_cast<std::size_t>(a_answer.place))) {
                        return std::nullopt;
                    }
                    const auto& entry = entries[static_cast<std::size_t>(a_answer.place)];
                    const auto  callback = static_cast<float>(entry.callback);
                    reply.events = { Event("UIListMenu_SelectItemText", entry.text, callback),
                        Event("UIListMenu_SelectItem", entry.idText, callback) };
                    reply.sound = "UIMenuOK";
                }
                reply.events.push_back(Event("UIListMenu_CloseMenu"));
                reply.close = true;
                return reply;
            }
        case Answer::Type::kText:
            {
                if (!IsText(a_menu.GetKind())) {
                    return std::nullopt;
                }
                if (a_menu.GetKind() == Kind::kUiLibText) {
                    // The movie sent the text as typed also when cancelled, and took an empty text.
                    reply.events = { Event("UILIB_1_textInputClose", a_answer.text, a_answer.accepted ? 0.0f : 1.0f) };
                    reply.sound = a_answer.accepted ? "UIMenuOK" : nullptr;
                    reply.textInputOff = true;
                    reply.close = true;
                    return reply;
                }
                if (a_answer.accepted && a_answer.text.empty()) {
                    return std::nullopt;
                }
                reply.events ={ Event("UITextEntryMenu_TextChanged", a_answer.accepted ? a_answer.text : std::string{}),
                    Event("UITextEntryMenu_CloseMenu") };
                reply.sound = a_answer.accepted ? "UIMenuOK" : nullptr;
                reply.textInputOff = true;
                reply.close = true;
                return reply;
            }
        case Answer::Type::kWheelFocus:
            {
                if (a_menu.GetKind() != Kind::kWheel || !a_menu.Enabled(a_answer.place)) {
                    return std::nullopt;
                }
                reply.events = { Event("UIWheelMenu_SetOption", "", static_cast<float>(a_answer.place)) };
                reply.sound = "UIMenuFocus";
                return reply;
            }
        case Answer::Type::kWheel:
            {
                if (a_menu.GetKind() != Kind::kWheel || (a_answer.place != -1 && !a_menu.Enabled(a_answer.place))) {
                    return std::nullopt;
                }
                reply.events = { Event("UIWheelMenu_CloseMenu"), Event("UIWheelMenu_ChooseOption", "", static_cast<float>(a_answer.place)) };
                reply.sound = a_answer.place == -1 ? nullptr : "UIMenuOK";
                reply.close = true;
                return reply;
            }
        case Answer::Type::kSquadCommand:
            {
                // The movie sent the command and then closed itself, which sent CloseMenuNoChoice.
                if (a_menu.GetKind() != Kind::kSquad || !IsSquadCommand(a_answer.text)) {
                    return std::nullopt;
                }
                reply.events = { Event("QuickFollowerMenu", a_answer.text), Event("QuickFollowerMenu", "CloseMenuNoChoice") };
                reply.sound = "UISkillsFocus";
                reply.close = true;
                return reply;
            }
        case Answer::Type::kSquadToggle:
        case Answer::Type::kSquadHide:
            {
                if (a_menu.GetKind() != Kind::kSquad || !InRange(a_answer.place, a_menu.Followers().size())) {
                    return std::nullopt;
                }
                const auto form = FormIdOf(a_menu.Followers()[static_cast<std::size_t>(a_answer.place)].id);
                if (a_answer.type == Answer::Type::kSquadHide) {
                    reply.events = { Event("QuickFollowerMenu_Delete", "follower to remove", 1.0f, form) };
                } else {
                    reply.events = { a_answer.accepted ? Event("QuickFollowerMenu_Toggle", "false to true", 1.0f, form)
                                                       : Event("QuickFollowerMenu_Toggle", "true to false", 0.0f, form) };
                }
                return reply;
            }
        case Answer::Type::kSquadClose:
            {
                if (a_menu.GetKind() != Kind::kSquad) {
                    return std::nullopt;
                }
                reply.events = { Event("QuickFollowerMenu", "CloseMenuNoChoice") };
                reply.close = true;
                return reply;
            }
        case Answer::Type::kItem:
            {
                if (a_menu.GetKind() != Kind::kItems) {
                    return std::nullopt;
                }
                if (a_answer.place == -1) {
                    reply.events = { Event("QuickItemMenu_CloseMenu") };
                } else {
                    if (!InRange(a_answer.place, a_menu.Items().size())) {
                        return std::nullopt;
                    }
                    const auto& item = a_menu.Items()[static_cast<std::size_t>(a_answer.place)];
                    reply.events = { Event("QuickItemMenu_SelectItem", item.mod, static_cast<float>(item.id), a_menu.Sender()),
                        Event("QuickItemMenu_CloseMenu") };
                    reply.sound = "UIMenuOK";
                }
                reply.close = true;
                return reply;
            }
        case Answer::Type::kTraits:
            {
                if (a_menu.GetKind() != Kind::kTraits) {
                    return std::nullopt;
                }
                // The indexes in the order chosen: each there, none twice, as many as the mod's limits allow.
                std::vector<int> chosen;
                if (!a_answer.text.empty()) {
                    for (const auto piece : Split(a_answer.text, ',')) {
                        const auto place = WholePlace(piece);
                        if (!place || !InRange(*place, a_menu.Traits().size()) || std::ranges::find(chosen, *place) != chosen.end()) {
                            return std::nullopt;
                        }
                        chosen.push_back(*place);
                    }
                }
                const int count = static_cast<int>(chosen.size());
                if (count < a_menu.Min() || count > std::max<int>(a_menu.Max(), 0)) {
                    return std::nullopt;
                }
                std::string list;
                for (const int place : chosen) {
                    list += (list.empty() ? "" : ",") + std::to_string(place);
                }
                reply.events = { Event("b612_TraitsMenu_Close", list) };
                reply.close = true;
                return reply;
            }
        case Answer::Type::kHomeowner:
            {
                if (a_menu.GetKind() != Kind::kHomeowner || a_answer.place < 1 || static_cast<std::size_t>(a_answer.place) > a_menu.Houses().size()) {
                    return std::nullopt;
                }
                reply.events = { Event(a_answer.text == "visit" ? "Traits_VisitHouse" : "Traits_PurchaseHouse", std::to_string(a_answer.place)) };
                reply.close = true;
                return reply;
            }
        case Answer::Type::kMortgagePay:
            {
                // The script pays and sends the figures again, or opens a message box: the papers stay.
                if (a_menu.GetKind() != Kind::kMortgage || !a_menu.CanPay()) {
                    return std::nullopt;
                }
                reply.events = { Event("Traits_MortgagePapersPay") };
                return reply;
            }
        case Answer::Type::kMortgageClose:
            {
                if (a_menu.GetKind() != Kind::kMortgage) {
                    return std::nullopt;
                }
                reply.events = { Event("Traits_MortgagePapersClose") };
                reply.close = true;
                return reply;
            }
        case Answer::Type::kAltStart:
            {
                if (a_menu.GetKind() != Kind::kAltStart) {
                    return std::nullopt;
                }
                if (a_answer.place == -1) {
                    reply.close = true;
                    return reply;
                }
                const auto& categories = a_menu.StartCategories();
                if (!InRange(a_answer.place, categories.size())) {
                    return std::nullopt;
                }
                const auto& cat = categories[static_cast<std::size_t>(a_answer.place)];
                if (cat.isNone) {
                    reply.events = { Event("AP_MessengerMenuSelect", "", -1.0f) };
                    reply.sound = "UIMenuOK";
                    reply.close = true;
                    return reply;
                }
                if (cat.isRandom) {
                    std::vector<std::pair<std::string_view, std::uint32_t>> pool;
                    for (const auto& entry : categories) {
                        if (entry.isNone || entry.isRandom) {
                            continue;
                        }
                        if (!entry.suboptions.empty()) {
                            for (const auto& sub : entry.suboptions) {
                                if (!sub.isRandom && sub.id != 0u && !sub.mod.empty()) {
                                    pool.emplace_back(sub.mod, sub.id);
                                }
                            }
                        } else if (entry.id != 0u && !entry.mod.empty()) {
                            pool.emplace_back(entry.mod, entry.id);
                        }
                    }
                    if (pool.empty()) {
                        reply.events = { Event("AP_MessengerMenuSelect", "", -1.0f) };
                    } else {
                        const auto& [mod, id] = pool[PickRandomIndex(pool.size())];
                        reply.events = { Event("AP_MessengerMenuSelect", std::string{ mod }, static_cast<float>(id)) };
                    }
                    reply.sound = "UIMenuOK";
                    reply.close = true;
                    return reply;
                }
                if (cat.suboptions.empty()) {
                    if (a_answer.sub != -1 || cat.id == 0u || cat.mod.empty()) {
                        return std::nullopt;
                    }
                    reply.events = { Event("AP_MessengerMenuSelect", cat.mod, static_cast<float>(cat.id)) };
                    reply.sound = "UIMenuOK";
                    reply.close = true;
                    return reply;
                }
                if (!InRange(a_answer.sub, cat.suboptions.size())) {
                    return std::nullopt;
                }
                const auto& sub = cat.suboptions[static_cast<std::size_t>(a_answer.sub)];
                if (sub.isRandom) {
                    std::vector<const StartOption*> pool;
                    for (const auto& other : cat.suboptions) {
                        if (!other.isRandom && other.id != 0u && !other.mod.empty()) {
                            pool.push_back(&other);
                        }
                    }
                    if (pool.empty()) {
                        return std::nullopt;
                    }
                    const auto* picked = pool[PickRandomIndex(pool.size())];
                    reply.events = { Event("AP_MessengerMenuSelect", picked->mod, static_cast<float>(picked->id)) };
                } else {
                    if (sub.id == 0u || sub.mod.empty()) {
                        return std::nullopt;
                    }
                    reply.events = { Event("AP_MessengerMenuSelect", sub.mod, static_cast<float>(sub.id)) };
                }
                reply.sound = "UIMenuOK";
                reply.close = true;
                return reply;
            }
        }
        return std::nullopt;
    }

    std::optional<std::string> ParsePicture(std::string_view a_message)
    {
        constexpr std::string_view kPrefix = "picture|";
        if (!a_message.starts_with(kPrefix) || a_message.size() == kPrefix.size()) {
            return std::nullopt;
        }
        return std::string{ a_message.substr(kPrefix.size()) };
    }
}
