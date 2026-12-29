#include "surfaces/racemenu/Model.h"

#include "surfaces/racemenu/Film.h"
#include "surfaces/racemenu/PresetRules.h"
#include "surfaces/racemenu/RaceSelectionRules.h"

namespace Lodestar::RaceMenu::Model
{
    namespace
    {
        // The film's entry types (RaceMenuDefines.ENTRY_TYPE_*).
        constexpr int kRace = 1;
        constexpr int kSlider = 2;
        constexpr int kWarPaint = 3;
        constexpr int kFacePaint = 7;

        // The film's own categories, by flag (RaceMenuDefines.CATEGORY_*), as the page's tab ids. ALL is the
        // film's own pseudo category of BODY through EXPRESSIONS.
        struct Known
        {
            std::uint32_t flag;
            const char*   id;
            const char*   kind;
            const char*   area;
        };
        constexpr Known kKnown[]{
            { 2044, "all", "all", nullptr },
            { 2, "race", "race", nullptr },
            { 4, "body", "controls", nullptr },
            { 8, "head", "controls", nullptr },
            { 16, "face", "controls", nullptr },
            { 32, "eyes", "controls", nullptr },
            { 64, "brow", "controls", nullptr },
            { 128, "mouth", "controls", nullptr },
            { 256, "hair", "controls", nullptr },
            { 512, "extra", "controls", nullptr },
            { 1024, "expressions", "controls", nullptr },
            { 8192, "colors", "controls", nullptr },
            { 16384, "makeup", "paint", "warpaint" },
            { 32768, "bodypaint", "paint", "body" },
            { 65536, "handpaint", "paint", "hand" },
            { 131072, "feetpaint", "paint", "feet" },
            { 262144, "facepaint", "paint", "face" },
        };

        const Known* KnownOf(std::uint32_t a_flag)
        {
            for (const auto& known : kKnown) {
                if (known.flag == a_flag) {
                    return &known;
                }
            }
            return nullptr;
        }

        RE::GFxValue Entries(const char* a_list)
        {
            const auto list = Film::Get(std::string{ Film::kPanels } + "." + a_list);
            auto       entries = Film::Member(list, "_entryList");
            return entries.IsArray() ? entries : Film::Member(list, "entryList");
        }

        // An entry's text keys of mod categories: an array, or one text split on '|'.
        std::vector<std::string> TextFilters(const RE::GFxValue& a_entry)
        {
            std::vector<std::string> keys;
            const auto               filters = Film::Member(a_entry, "textFilters");
            if (filters.IsArray()) {
                for (const auto& one : Film::Elements(filters)) {
                    if (one.IsString() && *one.GetString()) {
                        keys.emplace_back(one.GetString());
                    }
                }
            } else if (filters.IsString()) {
                std::string_view rest{ filters.GetString() };
                while (!rest.empty()) {
                    const auto bar = rest.find('|');
                    if (const auto key = rest.substr(0, bar); !key.empty()) {
                        keys.emplace_back(key);
                    }
                    rest = bar == std::string_view::npos ? std::string_view{} : rest.substr(bar + 1);
                }
            }
            return keys;
        }

        // A texture path as the catalogs and the layers may each write it: lower case, '\', no leading
        // "textures\".
        std::string PathKey(std::string a_path)
        {
            std::ranges::transform(a_path, a_path.begin(), [](unsigned char c) { return c == '/' ? '\\' : static_cast<char>(std::tolower(c)); });
            if (a_path.starts_with("data\\")) {
                a_path.erase(0, 5);
            }
            if (a_path.starts_with("textures\\")) {
                a_path.erase(0, 9);
            }
            return a_path;
        }

        std::string FileName(const std::string& a_path)
        {
            const auto slash = a_path.find_last_of("\\/");
            auto       name = slash == std::string::npos ? a_path : a_path.substr(slash + 1);
            if (const auto dot = name.rfind('.'); dot != std::string::npos) {
                name.erase(dot);
            }
            return name;
        }

        // A head part's name as skee hands it: it may hold the EditorID in markup ("Hair <font ...>[HairMale01]</font>").
        std::string Plain(std::string a_text)
        {
            std::string out;
            bool        inTag = false;
            for (const char c : a_text) {
                if (c == '<') {
                    inTag = true;
                } else if (c == '>') {
                    inTag = false;
                } else if (!inTag) {
                    out.push_back(c);
                }
            }
            while (!out.empty() && out.back() == ' ') {
                out.pop_back();
            }
            return out;
        }

        // The ten playable races' painted icons, by the race's EditorID.
        const char* RaceArt(const RE::TESRace* a_race)
        {
            static constexpr std::pair<std::string_view, const char*> kArts[]{ { "NordRace", "race-nord" }, { "ImperialRace", "race-imperial" },
                { "BretonRace", "race-breton" }, { "RedguardRace", "race-redguard" }, { "HighElfRace", "race-high-elf" },
                { "WoodElfRace", "race-wood-elf" }, { "DarkElfRace", "race-dark-elf" }, { "OrcRace", "race-orc" },
                { "KhajiitRace", "race-khajiit" }, { "ArgonianRace", "race-argonian" } };
            const std::string_view id = a_race ? a_race->GetFormEditorID() : "";
            for (const auto& [name, art] : kArts) {
                if (id == name || (id.starts_with(name.substr(0, name.size() - 4)) && id.ends_with("Vampire"))) {
                    return art;
                }
            }
            return nullptr;
        }

        // The race the film's raceID names: the engine's list of playable races in the menu, as the film was
        // given it. Matched by name, which is what the film shows.
        const RE::TESRace* RaceNamed(const std::string& a_name)
        {
            if (auto* data = RE::TESDataHandler::GetSingleton()) {
                for (const auto* race : data->GetFormArray<RE::TESRace>()) {
                    if (race && race->GetPlayable() && a_name == race->GetName()) {
                        return race;
                    }
                }
            }
            return nullptr;
        }

        // The page's kind of a slider entry (contract, "Controls").
        std::string KindOf(RE::GFxValue& a_entry, const std::string& a_callback, double a_interval, double a_sliderId)
        {
            if (a_callback == "ChangeSex") {
                return "sex";
            }
            if (const auto colored = Film::Call(a_entry, "hasColor"); colored.IsBool() && colored.GetBool()) {
                return "tint";
            }
            if (a_callback == "ChangeTintingMask" || a_callback == "ChangeMaskColor" || a_callback == "ChangeHairColorPreset") {
                return "tint";
            }
            if (a_callback == "ChangeHeadPart") {
                return "part";
            }
            const auto extra = Film::Member(a_entry, "extraData");
            if (extra.IsObject()) {
                const auto type = Film::Number(extra, "type", -1);
                const auto parts = Film::Number(extra, "parts", 0);
                if (type == 0 || parts > 0 || (type == 2 && Film::Number(extra, "subType", -1) == 2)) {
                    return "part";
                }
            }
            (void)a_sliderId;
            return a_interval >= 1.0 ? "steps" : "slider";
        }

        std::string Source(const RE::GFxValue& a_entry, double a_sliderId)
        {
            if (a_sliderId >= 1000) {
                return "mod";
            }
            const auto text = Film::Text(a_entry, "text");
            const auto callback = Film::Text(a_entry, "callbackName");
            return text.starts_with('$') || (callback == "ChangeDoubleMorph" && a_sliderId >= 18 + 512) ? "skee" : "game";
        }

        std::string PartDisplayName(const RE::GFxValue& a_part, std::string* a_editorIdOut = nullptr)
        {
            const auto  raw = Film::Text(a_part, "name");
            auto        name = Plain(raw);
            std::string editorId;
            // "Name [EditorID]": the EditorID in brackets after the name.
            if (const auto open = name.rfind('['); open != std::string::npos && name.ends_with(']')) {
                editorId = name.substr(open + 1, name.size() - open - 2);
                name = name.substr(0, open);
                while (!name.empty() && name.back() == ' ') {
                    name.pop_back();
                }
            }
            if (name.empty()) {
                name = editorId;
            }
            if (a_editorIdOut) {
                *a_editorIdOut = std::move(editorId);
            }
            return name;
        }

        // Reads ONLY the single headpart name at a_index without materializing the entire parts array.
        std::optional<std::string> PartNameAt(RE::GFxValue& a_entry, const Control& a_control, std::size_t a_index)
        {
            if (a_control.skeePart) {
                if (a_index == 0) {
                    return std::string{ "The race's own" };
                }
                --a_index;
            }
            const std::array<RE::GFxValue, 1> id{ RE::GFxValue{ a_control.sliderId } };
            auto                              data = Film::Call(a_entry, "GetSliderPartData", id);
            auto                              list = Film::Member(data, "parts");
            if (!list.IsArray()) {
                data = Film::CharGen("GetSliderPartData", id);
                list = Film::Member(data, "parts");
            }
            if (!list.IsArray() || a_index >= list.GetArraySize()) {
                return std::nullopt;
            }
            RE::GFxValue part;
            if (!list.GetElement(static_cast<std::uint32_t>(a_index), &part)) {
                return std::nullopt;
            }
            return PartDisplayName(part);
        }
    }

    const char* AreaOf(int a_listType)
    {
        static constexpr const char* kAreas[]{ "warpaint", "body", "hand", "feet", "face" };
        return a_listType >= 0 && a_listType < 5 ? kAreas[a_listType] : "warpaint";
    }

    int ListTypeOf(std::string_view a_area)
    {
        for (int i = 0; i < 5; ++i) {
            if (a_area == AreaOf(i)) {
                return i;
            }
        }
        return -1;
    }

    Core::Json Catalog(std::string_view a_area)
    {
        Core::Json items = Core::Json::array();
        const auto lists = Film::Get(std::string{ Film::kPanels } + ".makeupList");
        RE::GFxValue list;
        const auto   at = ListTypeOf(a_area);
        if (at < 0 || !lists.IsArray() || !lists.GetElement(static_cast<std::uint32_t>(at), &list)) {
            return items;
        }
        for (const auto& item : Film::Elements(list)) {
            const auto texture = Film::Text(item, "texture");
            auto       name = Film::Translated(Film::Text(item, "text"));
            if (name.empty()) {
                name = FileName(texture);
            }
            items.push_back({ { "name", std::move(name) }, { "texture", texture } });
        }
        return items;
    }

    Core::Json Parts(const Control& a_control)
    {
        Core::Json items = Core::Json::array();
        const auto entries = Entries("itemList");
        RE::GFxValue entry;
        if (entries.IsArray()) {
            entries.GetElement(a_control.entry, &entry);
        }
        // Asked with the sliderID, the one argument it takes: without it skee asserts. The entry carries skee's
        // function (the film puts CharGen.GetSliderPartData on it); asked of CharGen itself when that gives nothing.
        const std::array<RE::GFxValue, 1> id{ RE::GFxValue{ a_control.sliderId } };
        auto       data = Film::Call(entry, "GetSliderPartData", id);
        const bool fromEntry = Film::Member(data, "parts").IsArray();
        if (!fromEntry) {
            data = Film::CharGen("GetSliderPartData", id);
        }
        const auto list = Film::Member(data, "parts");
        SKSE::log::debug("[racemenu] parts of slider {} ({}): {} {} parts, asked of {}", a_control.sliderId, a_control.callback,
            data.IsObject() ? "an object with" : data.IsUndefined() ? "nothing:" : "not an object:", list.IsArray() ? list.GetArraySize() : 0,
            fromEntry ? "the entry" : "CharGen");
        if (a_control.skeePart) {
            items.push_back({ { "name", "The race's own" } });
        }
        for (const auto& part : Film::Elements(list)) {
            std::string editorId;
            auto        name = PartDisplayName(part, &editorId);
            Core::Json  one{ { "name", std::move(name) } };
            if (!editorId.empty()) {
                one["editorId"] = std::move(editorId);
            }
            if (const auto source = Film::Text(part, "source"); !source.empty()) {
                one["plugin"] = source;
            }
            items.push_back(std::move(one));
        }
        return items;
    }

    std::uint64_t Shape()
    {
        // FNV-1a over what makes the model's shape: each category's text and flag, each entry's type, sliderID,
        // callback, text and range.
        std::uint64_t hash = 1469598103934665603ull;
        const auto    mix = [&hash](std::string_view a_text) {
            for (const unsigned char c : a_text) {
                hash = (hash ^ c) * 1099511628211ull;
            }
            hash = (hash ^ 0xFF) * 1099511628211ull;
        };
        for (const auto& category : Film::Elements(Entries("categoryList"))) {
            mix(Film::Text(category, "text"));
            mix(std::to_string(Film::Number(category, "flag")));
        }
        for (const auto& entry : Film::Elements(Entries("itemList"))) {
            mix(std::to_string(Film::Number(entry, "type")));
            mix(std::to_string(Film::Number(entry, "sliderID")));
            mix(Film::Text(entry, "callbackName"));
            mix(Film::Text(entry, "text"));
            mix(std::to_string(Film::Number(entry, "sliderMin")));
            mix(std::to_string(Film::Number(entry, "sliderMax")));
        }
        if (const auto* player = RE::PlayerCharacter::GetSingleton()) {
            if (const auto* race = player->GetRace()) {
                mix(std::to_string(race->GetFormID()));
            }
        }
        return hash;
    }

    Core::Json Read(Index& a_index, const Core::Json& a_stage, bool a_pending)
    {
        a_index = {};
        Core::Json model = Core::Json::object();

        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* base = player ? player->GetActorBase() : nullptr;
        model["name"] = player && player->GetName() ? player->GetName() : "";
        model["sex"] = base && base->GetSex() == RE::SEX::kFemale ? 1 : 0;
        model["pending"] = a_pending;
        model["stage"] = a_stage;

        // The tabs, in the film's order. A category with filterFlag 0 is hidden (RACE in a limited menu).
        struct Tab
        {
            std::string   id;
            std::uint32_t flag;
            std::string   key;
            std::string   kind;
        };
        std::vector<Tab> tabs;
        Core::Json       tabsOut = Core::Json::array();
        bool             limited = true;
        for (const auto& category : Film::Elements(Entries("categoryList"))) {
            const auto flag = static_cast<std::uint32_t>(Film::Number(category, "flag"));
            const auto key = Film::Text(category, "textFilter");
            const auto shown = Film::Number(category, "filterFlag", 1) != 0;
            const auto label = Film::Translated(Film::Text(category, "text"));
            if (flag == 2 && shown) {
                limited = false;
            }
            if (!shown) {
                continue;
            }
            Core::Json tab{ { "label", label } };
            if (const auto* known = flag ? KnownOf(flag) : nullptr) {
                tab["id"] = known->id;
                tab["kind"] = known->kind;
                if (known->area) {
                    tab["area"] = known->area;
                }
                tabs.push_back({ known->id, flag, {}, known->kind });
            } else if (!key.empty()) {
                const auto id = "mod:" + key;
                tab["id"] = id;
                tab["kind"] = "controls";
                tab["mod"] = true;
                tabs.push_back({ id, 0, key, "controls" });
            } else {
                continue;
            }
            tabsOut.push_back(std::move(tab));
        }
        model["tabs"] = std::move(tabsOut);
        const auto flagged = Film::Get(std::string{ Film::kPanels } + ".bLimitedMenu");
        model["limited"] = limited || (flagged.IsBool() && flagged.GetBool());

        // The entries.
        Core::Json races = Core::Json::array();
        Core::Json controls = Core::Json::array();
        Core::Json layers = Core::Json::array();
        int        slots[5]{};
        const auto lists = Film::Get(std::string{ Film::kPanels } + ".makeupList");
        std::vector<std::map<std::string, std::uint32_t>> catalogs(5);
        std::uint32_t                                     counts[5]{};
        for (std::uint32_t list = 0; list < 5; ++list) {
            RE::GFxValue items;
            if (lists.IsArray() && lists.GetElement(list, &items)) {
                std::uint32_t at = 0;
                for (const auto& item : Film::Elements(items)) {
                    catalogs[list].emplace(PathKey(Film::Text(item, "texture")), at++);
                }
                counts[list] = at;
            }
        }
        model["catalogs"] = { { "warpaint", counts[0] }, { "body", counts[1] }, { "hand", counts[2] }, { "feet", counts[3] }, { "face", counts[4] } };

        const auto* playerRace = player ? player->GetRace() : nullptr;
        std::optional<double> activeRaceId;
        if (const auto active = Film::Get(std::string{ Film::kPanels } + ".itemList.listState.activeEntry"); active.IsObject()) {
            if (static_cast<int>(Film::Number(active, "type", -1)) == kRace) {
                activeRaceId = Film::Number(active, "raceID", -1);
            }
        }
        std::vector<RaceSelectionRules::RaceCandidate> raceCandidates;
        const auto  entries = Film::Elements(Entries("itemList"));
        for (std::uint32_t at = 0; at < entries.size(); ++at) {
            auto       entry = entries[at];
            const auto type = static_cast<int>(Film::Number(entry, "type", -1));
            const auto text = Film::Text(entry, "text");

            if (type == kRace) {
                const auto   name = Film::Translated(text);
                const auto*  race = RaceNamed(name);
                const double raceId = Film::Number(entry, "raceID", at);
                Core::Json   one{ { "id", raceId }, { "name", name } };
                if (auto about = Film::Text(entry, "raceDescription"); !about.empty()) {
                    one["description"] = Film::Translated(about);
                }
                if (const char* art = RaceArt(race)) {
                    one["art"] = art;
                }
                raceCandidates.push_back({
                    .id = raceId,
                    .matchesPlayerRace = (race && playerRace && race == playerRace),
                    .isActiveEntry = (activeRaceId && raceId == *activeRaceId),
                    .equipped = (Film::Number(entry, "equipState") > 0),
                });
                races.push_back(std::move(one));
                continue;
            }

            if (type >= kWarPaint && type <= kFacePaint) {
                const auto listType = static_cast<int>(Film::Number(entry, "listType", type - kWarPaint));
                if (listType < 0 || listType >= static_cast<int>(std::size(slots))) {
                    continue;
                }
                const auto area = AreaOf(listType);
                const auto slot = slots[listType]++;
                const auto id = std::format("{}:{}", area, slot);
                const auto texture = Film::Text(entry, "texture");
                const auto key = PathKey(texture);
                const auto found = catalogs[listType].find(key);
                const bool none = texture.empty() || key.ends_with("\\default.dds") || key == "default.dds";
                Core::Json one{ { "id", id }, { "area", area }, { "slot", slot }, { "color", Film::Argb(Film::Number(entry, "fillColor")) } };
                if (none) {
                    one["texture"] = -1;
                } else if (found != catalogs[listType].end()) {
                    one["texture"] = found->second;
                    one["textureName"] = Film::Translated(Film::Text(entry, "text"));
                    if (one["textureName"].get_ref<const std::string&>().empty()) {
                        one["textureName"] = FileName(texture);
                    }
                } else {
                    one["texture"] = -1;
                    one["textureName"] = FileName(texture);
                }
                if (std::string_view{ area } != "warpaint") {
                    const auto glow = static_cast<std::uint32_t>(static_cast<std::int64_t>(Film::Number(entry, "glowColor")) & 0xFFFFFFFF);
                    one["glow"] = std::format("#{:06X}", glow & 0xFFFFFF);
                    one["glowStrength"] = static_cast<double>(glow >> 24) / 10.0;
                }
                a_index.layers[id] = { at, type, listType, Film::Number(entry, "tintType"), Film::Number(entry, "tintIndex") };
                layers.push_back(std::move(one));
                continue;
            }

            if (type != kSlider) {
                continue;
            }
            const auto sliderId = Film::Number(entry, "sliderID", -1);
            const auto callback = Film::Text(entry, "callbackName");
            const auto interval = Film::Number(entry, "interval", 0.01);
            const auto id = std::format("{}", static_cast<std::int64_t>(sliderId));
            if (a_index.controls.contains(id)) {
                continue;
            }
            const auto kind = KindOf(entry, callback, interval, sliderId);

            // The tabs it is in, by the film's rule (CategoryFilter): no filterFlag is every tab, a flag in
            // common, or a text key of a mod's category.
            const auto flagValue = Film::Member(entry, "filterFlag");
            const auto flag = flagValue.IsNumber() ? static_cast<std::uint32_t>(flagValue.GetNumber()) : 0xFFFFFFFFu;
            const auto keys = TextFilters(entry);
            Core::Json in = Core::Json::array();
            for (const auto& tab : tabs) {
                if (tab.kind == "race" || tab.kind == "paint") {
                    continue;
                }
                const bool member =
                    (tab.id == "body" && callback == "ChangeHeight") ||
                    (tab.key.empty() ? (flag & tab.flag) != 0 : std::ranges::find(keys, tab.key) != keys.end());
                if (member) {
                    in.push_back(tab.id);
                }
            }

            const double minVal = Film::Number(entry, "sliderMin");
            const double maxVal = Film::Number(entry, "sliderMax", 1);
            double       posVal = Film::Number(entry, "position");
            if (callback == "ChangeWeight") {
                posVal = PresetRules::WeightSliderPosition(PresetRules::WeightFromSlider(posVal, maxVal), minVal, maxVal);
            }
            Core::Json one{ { "id", id }, { "label", Film::Translated(text) }, { "tabs", std::move(in) }, { "kind", kind },
                { "value", posVal }, { "min", minVal }, { "max", maxVal },
                { "step", interval }, { "source", Source(entry, sliderId) } };
            if (kind == "steps") {
                one["none"] = Film::Number(entry, "sliderMin") < 0;
            } else if (kind == "tint") {
                one["color"] = Film::Argb(Film::Number(entry, "fillColor"));
                one["tint"] = Film::Number(entry, "tintType", -1);
            }
            const auto extra = Film::Member(entry, "extraData");
            const bool skeePart = kind == "part" && extra.IsObject() && Film::Number(extra, "type", -1) == 2;
            a_index.controls[id] = { at, callback, sliderId, kind, skeePart };
            if (kind == "part") {
                const auto value = static_cast<std::size_t>((std::max)(0.0, Film::Number(entry, "position")));
                if (auto partName = PartNameAt(entry, a_index.controls[id], value)) {
                    one["part"] = std::move(*partName);
                }
            }
            controls.push_back(std::move(one));
        }
        model["races"] = std::move(races);
        model["controls"] = std::move(controls);
        model["layers"] = std::move(layers);
        if (const auto selectedRace = RaceSelectionRules::ResolveActiveRaceId(raceCandidates)) {
            model["race"] = *selectedRace;
        }
        return model;
    }
}
