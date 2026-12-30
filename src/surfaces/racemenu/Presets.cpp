#include "surfaces/racemenu/Presets.h"

#include "core/Frame.h"
#include "surfaces/racemenu/PresetRules.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <thread>

namespace Lodestar::RaceMenu::Presets
{
    namespace
    {
        namespace fs = std::filesystem;
        using Clock = std::chrono::steady_clock;

        // RaceMenu's folder, relative to the game's working directory, as the film writes it
        // (PresetEditor.as: "Data\\SKSE\\Plugins\\CharGen\\Presets\\").
        constexpr const char* kFolder = "Data\\SKSE\\Plugins\\CharGen\\Presets";

        // How long a load may wait for the skin overrides to be cleared, and how long it counts as under way
        // at most (the core settles within 8 s whatever the film does; a menu closed meanwhile drops the task).
        constexpr auto kClearWait = std::chrono::seconds(2);
        constexpr auto kLoadMost = std::chrono::seconds(15);

        // ---- State. Set on the UI thread; the settle task and Busy() may read it from elsewhere. ----

        std::atomic<bool>          g_loading{ false };
        std::atomic<bool>          g_saving{ false };
        std::atomic<std::int64_t>  g_loadSince{ 0 };  // Clock ticks, as milliseconds
        std::atomic<std::uint32_t> g_current{ 0 };    // the load under way
        std::atomic<std::uint32_t> g_serial{ 0 };     // monotonic serial across loads and resets
        std::uint32_t              g_applied = 0;     // UI thread: the last load that reached the film

        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
        }

        // ---- Names and paths ----

        std::string Utf8(const fs::path& a_path)
        {
            const auto text = a_path.u8string();
            return { reinterpret_cast<const char*>(text.data()), text.size() };
        }

        fs::path PathOf(std::string_view a_file)
        {
            const auto norm = PresetRules::NormalizePresetRelativePath(a_file);
            if (!norm) {
                return {};
            }
            const auto winRel = PresetRules::ToWindowsRelativePath(*norm);
            return fs::path{ kFolder } / fs::path{ std::u8string{ reinterpret_cast<const char8_t*>(winRel.data()), winRel.size() } };
        }

        // The path skee is given: the folder, a backslash, the relative file path.
        std::string SkeePath(std::string_view a_file)
        {
            const auto norm = PresetRules::NormalizePresetRelativePath(a_file);
            const auto winRel = norm ? PresetRules::ToWindowsRelativePath(*norm) : std::string{ a_file };
            return std::string{ kFolder } + "\\" + winRel;
        }

        bool EndsWithJslot(std::string_view a_text)
        {
            return PresetRules::IsJslotName(a_text);
        }

        // A normalized relative .jslot path inside kFolder (may include subfolders, never traversal).
        std::optional<std::string> SafeRelativePreset(std::string_view a_file)
        {
            return PresetRules::NormalizePresetRelativePath(a_file);
        }

        // What the player typed as a file name (without .jslot): trimmed, and empty when Windows would refuse it.
        std::string CleanName(std::string_view a_name)
        {
            std::string name{ a_name };
            const auto space = [](unsigned char c) { return std::isspace(c) != 0; };
            while (!name.empty() && space(name.back())) {
                name.pop_back();
            }
            while (!name.empty() && space(name.front())) {
                name.erase(name.begin());
            }
            if (EndsWithJslot(name)) {
                name.resize(name.size() - 6);
                while (!name.empty() && space(name.back())) {
                    name.pop_back();
                }
            }
            if (name.empty() || name.back() == '.') {
                return {};
            }
            for (const unsigned char c : name) {
                if (c < 0x20 || std::string_view{ "\\/:*?\"<>|" }.find(static_cast<char>(c)) != std::string_view::npos) {
                    return {};
                }
            }
            std::string upper;
            for (const unsigned char c : name.substr(0, name.find('.'))) {
                upper.push_back(static_cast<char>(std::toupper(c)));
            }
            static constexpr std::string_view kReserved[]{ "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7",
                "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
            if (std::ranges::any_of(kReserved, [&](std::string_view a_reserved) { return a_reserved == upper; })) {
                return {};
            }
            return name;
        }

        // ---- The list ----

        Core::Json List()
        {
            struct Item
            {
                std::string  file;
                std::string  name;
                std::string  folder;
                std::int64_t modified = 0;
            };
            std::vector<Item> items;
            std::error_code   error;
            const fs::path    root{ kFolder };
            for (fs::recursive_directory_iterator it{ root, fs::directory_options::skip_permission_denied, error }, end; !error && it != end; it.increment(error)) {
                std::error_code fileError;
                if (!it->is_regular_file(fileError) || fileError) {
                    continue;
                }
                const auto& path = it->path();
                if (!EndsWithJslot(Utf8(path.filename()))) {
                    continue;  // .slot (binary) presets are not listed
                }
                const auto rel = path.lexically_relative(root);
                if (rel.empty()) {
                    continue;
                }
                const auto norm = SafeRelativePreset(Utf8(rel));
                if (!norm) {
                    continue;
                }
                std::int64_t modified = 0;
                const auto   written = fs::last_write_time(path, fileError);
                if (!fileError) {
                    const auto system = std::chrono::clock_cast<std::chrono::system_clock>(written);
                    modified = std::chrono::duration_cast<std::chrono::seconds>(system.time_since_epoch()).count();
                }
                items.push_back({ *norm, Utf8(path.stem()), PresetRules::PresetFolderOf(*norm), modified });
            }
            if (error && error != std::errc::no_such_file_or_directory) {
                SKSE::log::warn("[racemenu] presets: the folder {} could not be read: {}", kFolder, error.message());
            }
            std::ranges::sort(items, [](const Item& a, const Item& b) { return a.modified != b.modified ? a.modified > b.modified : a.name < b.name; });

            Core::Json out = Core::Json::array();
            for (const auto& item : items) {
                out.push_back({ { "file", item.file }, { "name", item.name }, { "folder", item.folder }, { "modified", item.modified } });
            }
            SKSE::log::info("[racemenu] presets: {} in {}", items.size(), kFolder);
            return { { "presets", { { "items", std::move(out) } } } };
        }

        // ---- Reading a file without loading it ----

        std::optional<std::uint64_t> Unsigned(const Core::Json& a_value)
        {
            if (a_value.is_number_unsigned()) {
                return a_value.get<std::uint64_t>();
            }
            if (a_value.is_number_integer()) {
                return static_cast<std::uint64_t>(static_cast<std::uint32_t>(a_value.get<std::int64_t>()));
            }
            if (a_value.is_number_float()) {
                return static_cast<std::uint64_t>(a_value.get<double>());
            }
            return std::nullopt;
        }

        // A form of a plugin by its number there, as skee resolves it (GetFormFromIdentifier): null when the
        // plugin is not loaded. A light plugin's number is its last three digits.
        RE::BGSHeadPart* PartOf(const std::string& a_mod, std::uint32_t a_number)
        {
            auto*       data = RE::TESDataHandler::GetSingleton();
            const auto* file = data ? data->LookupModByName(a_mod) : nullptr;
            if (!file || file->compileIndex == 0xFF) {
                return nullptr;
            }
            const auto local = a_number & (file->IsLight() ? 0xFFFu : 0xFFFFFFu);
            return data->LookupForm<RE::BGSHeadPart>(local, a_mod);
        }

        // "Plugin.esp|00ABCD", or an EditorID.
        RE::BGSHeadPart* PartOf(std::string_view a_identifier)
        {
            const auto bar = a_identifier.find('|');
            if (bar == std::string_view::npos) {
                return RE::TESForm::LookupByEditorID<RE::BGSHeadPart>(a_identifier);
            }
            const auto    hex = a_identifier.substr(bar + 1);
            std::uint32_t number = 0;
            const auto [end, error] = std::from_chars(hex.data(), hex.data() + hex.size(), number, 16);
            if (error != std::errc{}) {
                return nullptr;
            }
            return PartOf(std::string{ a_identifier.substr(0, bar) }, number);
        }

        bool Loaded(const std::string& a_mod)
        {
            auto*       data = RE::TESDataHandler::GetSingleton();
            const auto* file = data ? data->LookupModByName(a_mod) : nullptr;
            return file && file->compileIndex != 0xFF;
        }

        bool IsFace(const RE::BGSHeadPart* a_part)
        {
            return a_part->type.get() == RE::BGSHeadPart::HeadPartType::kFace;
        }

        // 0 male, 1 female, -1 either or neither.
        int SexOf(const RE::BGSHeadPart* a_part)
        {
            const bool male = a_part->flags.all(RE::BGSHeadPart::Flag::kMale);
            const bool female = a_part->flags.all(RE::BGSHeadPart::Flag::kFemale);
            return male == female ? -1 : (female ? 1 : 0);
        }

        // [I] A .jslot holds no sex: the face part's own, or what every part made for one sex agrees on.
        std::optional<int> SexOf(const std::vector<RE::BGSHeadPart*>& a_parts)
        {
            for (auto* part : a_parts) {
                if (IsFace(part) && SexOf(part) >= 0) {
                    return SexOf(part);
                }
            }
            int sex = -1;
            for (auto* part : a_parts) {
                const auto one = SexOf(part);
                if (one < 0) {
                    continue;
                }
                if (sex >= 0 && one != sex) {
                    return std::nullopt;
                }
                sex = one;
            }
            return sex >= 0 ? std::optional<int>{ sex } : std::nullopt;
        }

        // [I] A .jslot holds no race: prefer a race every headpart's validRaces holds (the player's when it does,
        // else the first playable one in the face part's list). When a modded hair/eye/brow part narrows the strict
        // intersection to nothing, fall back to the face part's validRaces (using its EditorID hint if present) and
        // finally a majority vote across all headparts.
        RE::TESRace* RaceOf(const std::vector<RE::BGSHeadPart*>& a_parts)
        {
            std::vector<RE::BGSListForm*> lists;
            RE::BGSListForm*              faceList = nullptr;
            RE::BGSHeadPart*              facePart = nullptr;
            for (auto* part : a_parts) {
                if (!part) {
                    continue;
                }
                if (!facePart && IsFace(part)) {
                    facePart = part;
                }
                if (!part->validRaces) {
                    continue;
                }
                lists.push_back(part->validRaces);
                if (!faceList && IsFace(part)) {
                    faceList = part->validRaces;
                }
            }
            const auto firstPlayable = [](RE::BGSListForm* a_list, const auto& a_pred) -> RE::TESRace* {
                if (!a_list) {
                    return nullptr;
                }
                for (auto* form : a_list->forms) {
                    auto* race = form ? form->As<RE::TESRace>() : nullptr;
                    if (race && race->data.flags.all(RE::RACE_DATA::Flag::kPlayable) && a_pred(race)) {
                        return race;
                    }
                }
                return nullptr;
            };
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* playerRace = player ? player->GetRace() : nullptr;

            // Pass 1: strict intersection across every part with a validRaces list.
            if (!lists.empty()) {
                const auto fitsAll = [&](RE::TESRace* a_race) {
                    return a_race && std::ranges::all_of(lists, [&](RE::BGSListForm* a_list) { return a_list->HasForm(a_race); });
                };
                if (fitsAll(playerRace)) {
                    return playerRace;
                }
                if (auto* race = firstPlayable(faceList ? faceList : lists.front(), fitsAll)) {
                    return race;
                }
            }

            // Pass 2: face headpart EditorID hint or its validRaces list (handles modded parts with disjoint lists).
            if (facePart) {
                const char* edid = facePart->GetFormEditorID();
                if (const auto hint = PresetRules::RaceHintFromEditorId(edid ? edid : ""); !hint.empty()) {
                    if (auto* hinted = RE::TESForm::LookupByEditorID<RE::TESRace>(hint);
                        hinted && hinted->data.flags.all(RE::RACE_DATA::Flag::kPlayable) && (!faceList || faceList->HasForm(hinted))) {
                        return hinted;
                    }
                }
            }
            if (faceList) {
                if (playerRace && faceList->HasForm(playerRace)) {
                    return playerRace;
                }
                if (auto* race = firstPlayable(faceList, [](RE::TESRace*) { return true; })) {
                    return race;
                }
            }

            // Pass 3: majority vote across all headparts' validRaces lists (tie-breaking on player's race).
            if (lists.empty()) {
                return nullptr;
            }
            std::map<RE::TESRace*, std::size_t> votes;
            for (auto* list : lists) {
                for (auto* form : list->forms) {
                    auto* race = form ? form->As<RE::TESRace>() : nullptr;
                    if (race && race->data.flags.all(RE::RACE_DATA::Flag::kPlayable)) {
                        ++votes[race];
                    }
                }
            }
            RE::TESRace* best = nullptr;
            std::size_t  bestCount = 0;
            for (const auto& [race, count] : votes) {
                if (count > bestCount || (count == bestCount && race == playerRace)) {
                    best = race;
                    bestCount = count;
                }
            }
            return best;
        }

        Core::Json Unreadable(std::string_view a_file, std::string_view a_why)
        {
            SKSE::log::warn("[racemenu] preset {}: {}", a_file, a_why);
            return { { "preset", { { "file", a_file }, { "ok", false }, { "why", a_why } } } };
        }

        // What a .jslot holds (skee's PresetInterface::SaveJsonPreset layout), read from the file itself: skee's
        // ReadPreset leaves out the plugins and parts that are not loaded (G20).
        Core::Json Read(std::string_view a_file)
        {
            const auto norm = SafeRelativePreset(a_file);
            if (!norm) {
                return Unreadable(a_file, "it is not a preset file name");
            }
            std::ifstream stream{ PathOf(*norm), std::ios::binary };
            if (!stream) {
                return Unreadable(a_file, "the file could not be opened");
            }
            std::string text{ std::istreambuf_iterator<char>{ stream }, std::istreambuf_iterator<char>{} };
            if (text.starts_with("\xEF\xBB\xBF")) {
                text.erase(0, 3);
            }
            const auto root = Core::Json::parse(text, nullptr, false, true);
            if (root.is_discarded() || !root.is_object()) {
                return Unreadable(a_file, "it is not a RaceMenu preset (the file is not JSON)");
            }
            if (!root.contains("version") || (!root.contains("mods") && !root.contains("modNames"))) {
                return Unreadable(a_file, "it is not a RaceMenu preset (no version or plugin list)");
            }

            // The plugins: modNames (every plugin), or the older mods [{index, name}].
            std::vector<std::string>               mods;
            std::map<std::uint64_t, std::string>   byIndex;
            if (const auto it = root.find("mods"); it != root.end() && it->is_array()) {
                for (const auto& mod : *it) {
                    if (!mod.is_object() || !mod.contains("name") || !mod["name"].is_string()) {
                        continue;
                    }
                    if (const auto index = mod.contains("index") ? Unsigned(mod["index"]) : std::nullopt) {
                        byIndex.emplace(*index, mod["name"].get<std::string>());
                    }
                    mods.push_back(mod["name"].get<std::string>());
                }
            }
            if (const auto it = root.find("modNames"); it != root.end() && it->is_array()) {
                mods.clear();
                for (const auto& name : *it) {
                    if (name.is_string()) {
                        mods.push_back(name.get<std::string>());
                    }
                }
            }
            Core::Json modList = Core::Json::array();
            std::size_t missing = 0;
            for (const auto& mod : mods) {
                const bool loaded = Loaded(mod);
                missing += loaded ? 0 : 1;
                modList.push_back({ { "name", mod }, { "loaded", loaded } });
            }

            // The head parts: formIdentifier "Plugin|number", or the older formId with the mods' index.
            Core::Json                    parts = Core::Json::array();
            std::vector<RE::BGSHeadPart*> found;
            if (const auto it = root.find("headParts"); it != root.end() && it->is_array()) {
                for (const auto& part : *it) {
                    if (!part.is_object()) {
                        continue;
                    }
                    std::string      said;
                    RE::BGSHeadPart* form = nullptr;
                    if (part.contains("formIdentifier") && part["formIdentifier"].is_string()) {
                        said = part["formIdentifier"].get<std::string>();
                        form = PartOf(said);
                    } else if (const auto id = part.contains("formId") ? Unsigned(part["formId"]) : std::nullopt) {
                        const auto number = static_cast<std::uint32_t>(*id);
                        const auto index = (number >> 24) != 0xFE ? (number >> 24) : (number >> 12);
                        const auto mod = byIndex.find(index);
                        said = std::format("{}|{:06X}", mod != byIndex.end() ? mod->second : "?", number & 0xFFFFFF);
                        form = mod != byIndex.end() ? PartOf(mod->second, number) : nullptr;
                    } else {
                        continue;
                    }
                    const char* editorId = form ? form->GetFormEditorID() : nullptr;
                    parts.push_back(editorId && *editorId ? std::string{ editorId } : said);
                    if (form) {
                        found.push_back(form);
                    }
                }
            }

            // Tints the preset shows (a mask at alpha 0 is not seen).
            int tints = 0;
            if (const auto it = root.find("tintInfo"); it != root.end() && it->is_array()) {
                for (const auto& tint : *it) {
                    const auto color = tint.is_object() && tint.contains("color") ? Unsigned(tint["color"]) : std::nullopt;
                    if (color && ((*color >> 24) & 0xFF) != 0) {
                        ++tints;
                    }
                }
            }

            // Morphs: skee's own (saved only when not 0) and the game's 19 face morphs that are not 0.
            int  morphs = 0;
            bool sculpt = false;
            if (const auto it = root.find("morphs"); it != root.end() && it->is_object()) {
                if (const auto custom = it->find("custom"); custom != it->end() && custom->is_array()) {
                    morphs += static_cast<int>(custom->size());
                }
                if (const auto defaults = it->find("default"); defaults != it->end() && defaults->is_object()) {
                    if (const auto values = defaults->find("morphs"); values != defaults->end() && values->is_array()) {
                        morphs += static_cast<int>(std::count_if(values->begin(), values->end(), [](const Core::Json& a_value) {
                            return a_value.is_number() && a_value.get<double>() != 0.0;
                        }));
                    }
                }
                if (const auto hosts = it->find("sculpt"); hosts != it->end() && hosts->is_array()) {
                    sculpt = std::any_of(hosts->begin(), hosts->end(), [](const Core::Json& a_host) {
                        return a_host.is_object() && a_host.contains("data") && a_host["data"].is_array() && !a_host["data"].empty();
                    });
                }
            }

            Core::Json out{ { "file", a_file }, { "ok", true }, { "parts", std::move(parts) }, { "tints", tints }, { "morphs", morphs },
                { "sculpt", sculpt }, { "mods", std::move(modList) } };
            const auto sex = SexOf(found);
            if (sex) {
                out["sex"] = *sex;
            }
            auto* race = RaceOf(found);
            if (race) {
                const char* name = race->GetFullName();
                out["race"] = name && *name ? std::string{ name } : std::string{ race->GetFormEditorID() ? race->GetFormEditorID() : "" };
            }
            SKSE::log::info("[racemenu] preset {}: {} parts ({} found), {} tints, {} morphs, sculpt {}, {} plugins ({} not loaded), race {}, sex {}",
                a_file, out["parts"].size(), found.size(), tints, morphs, sculpt, mods.size(), missing,
                out.contains("race") ? out["race"].get<std::string>() : "not said", sex ? std::to_string(*sex) : "not said");
            return { { "preset", std::move(out) } };
        }

        // ---- Loading ----

        // Runs a_then once a Papyrus call has returned, on the VM's thread.
        class Then final : public RE::BSScript::IStackCallbackFunctor
        {
        public:
            explicit Then(std::function<void()> a_then) :
                _then(std::move(a_then))
            {}

            void operator()(RE::BSScript::Variable) override
            {
                if (_then) {
                    _then();
                }
            }

            void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

        private:
            std::function<void()> _then;
        };

        // G6: skee's ApplyPresetData only adds skin overrides, so the player's are cleared first, through
        // Papyrus (no SKEE C++ interface here): NiOverride.RemoveAllReferenceSkinOverrides(ObjectReference ref),
        // native global. a_then runs on the VM's thread once it has. False when it could not be called.
        bool ClearSkinOverrides(std::function<void()> a_then)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!vm || !player) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
            callback.reset(new Then(std::move(a_then)));
            return vm->DispatchStaticCall("NiOverride", "RemoveAllReferenceSkinOverrides",
                RE::MakeFunctionArguments(static_cast<RE::TESObjectREFR*>(player)), callback);
        }

        // Hears the preset editor's "loadedPreset" {name, success, data} while the film's onLoadFile runs.
        std::optional<bool> g_heard;

        class LoadedHandler final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                g_heard = a_params.argCount > 0 ? Film::Flag(a_params.args[0], "success", false) : false;
            }
        };

        RE::GPtr<RE::GFxFunctionHandler> g_loadedHandler;

        void Ended(const Send& a_send, std::uint32_t a_serial, std::string_view a_file, bool a_ok, std::string_view a_why = {})
        {
            if (g_current.load() != a_serial) {
                return;  // a later load has it
            }
            g_loading = false;
            if (a_ok) {
                SKSE::log::info("[racemenu] load {}: settled", a_file);
                a_send({ { "loaded", { { "file", a_file }, { "ok", true } } } });
            } else {
                SKSE::log::warn("[racemenu] load {}: failed, {}", a_file, a_why);
                a_send({ { "loaded", { { "file", a_file }, { "ok", false }, { "why", a_why } } } });
            }
        }

        // The film's way (PresetEditor.onLoadFile, which dispatches "loadedPreset"; RaceMenu.onLoadPreset then
        // sends RSM_RequestTintSave and, 500 ms on, ReloadSliders + RSM_RequestTintLoad + RSM_HairColorChange).
        // Nullopt when the film has no preset editor to load through.
        std::optional<bool> LoadThroughEditor(const std::string& a_file)
        {
            auto*        movie = Film::Movie();
            auto         editor = Film::Get(std::string{ Film::kPanels } + ".presetEditor");
            RE::GFxValue onLoadFile;
            RE::GFxValue add;
            if (!movie || !editor.IsObject() || !editor.GetMember("onLoadFile", &onLoadFile) || onLoadFile.IsUndefined() ||
                !editor.GetMember("addEventListener", &add) || add.IsUndefined()) {
                return std::nullopt;
            }
            if (!g_loadedHandler) {
                g_loadedHandler = RE::make_gptr<LoadedHandler>();
            }
            RE::GFxValue scope;
            RE::GFxValue function;
            movie->CreateObject(&scope);
            movie->CreateFunction(&function, g_loadedHandler.get());
            scope.SetMember("fn", function);

            // addEventListener(event: String, scope: Object, callBack: String) (gfx.events.EventDispatcher)
            const std::array listen{ RE::GFxValue{ "loadedPreset" }, scope, RE::GFxValue{ "fn" } };
            editor.Invoke("addEventListener", nullptr, listen.data(), listen.size());

            const auto norm = SafeRelativePreset(a_file);
            if (!norm) {
                return std::nullopt;
            }
            const auto folder = PresetRules::PresetFolderOf(*norm);
            const auto leaf = PresetRules::PresetLeafOf(*norm);
            const auto dirPath = folder.empty()
                                     ? std::string{ kFolder }
                                     : (std::string{ kFolder } + "\\" + PresetRules::ToWindowsRelativePath(folder));

            // onLoadFile(event: {directoryPath: String, input: String}); inside it skee's
            // CG.LoadPreset(directoryPath + "\\" + input, Object, Boolean json = ext == ".jslot"), synchronous.
            RE::GFxValue event;
            movie->CreateObject(&event);
            event.SetMember("directoryPath", RE::GFxValue{ dirPath.c_str() });
            event.SetMember("input", RE::GFxValue{ leaf.c_str() });
            g_heard.reset();
            editor.Invoke("onLoadFile", nullptr, &event, 1);

            editor.Invoke("removeEventListener", nullptr, listen.data(), listen.size());
            if (!g_heard) {
                SKSE::log::warn("[racemenu] load {}: the preset editor did not say whether it loaded", a_file);
            }
            return g_heard.value_or(false);
        }

        // The native way, for a film without the preset editor (recipe §7).
        bool LoadNatively(const std::string& a_file)
        {
            auto* movie = Film::Movie();
            if (!movie) {
                return false;
            }
            const auto   path = SkeePath(a_file);
            RE::GFxValue data;
            movie->CreateObject(&data);
            // CG.LoadPreset(path: String, out: Object, json: Boolean): true when it failed. Exactly three
            // arguments of these types: skee asserts them (G10).
            const std::array arguments{ RE::GFxValue{ path.c_str() }, data, RE::GFxValue{ true } };
            const auto       result = Film::CharGen("LoadPreset", arguments);
            if (!result.IsBool()) {
                SKSE::log::warn("[racemenu] load {}: skee's CharGen has no LoadPreset", a_file);
                return false;
            }
            if (result.GetBool()) {
                return false;
            }
            // As RaceMenu.onLoadPreset and its ReloadSliders do after a load.
            Film::ModEvent("RSM_RequestTintSave");
            Film::CharGen("ReloadSliders");  // CG.ReloadSliders(): no arguments
            Film::ModEvent("RSM_RequestTintLoad");
            const auto hair = Film::Number(data, "hairColor", -1.0);
            if (hair >= 0.0) {
                Film::ModEvent("RSM_HairColorChange", std::to_string(static_cast<std::uint32_t>(hair)), 0.0f);
            }
            return true;
        }

        struct PresetOverrides
        {
            RE::BGSHeadPart*      presetFace = nullptr;
            std::optional<double> weight;
        };

        // Reads the preset's kFace headpart (resolved by HDPT record type, NEVER headParts[].type) and actor weight.
        PresetOverrides ReadPresetOverrides(std::string_view a_file)
        {
            PresetOverrides out;
            const auto      norm = SafeRelativePreset(a_file);
            if (!norm) {
                return out;
            }
            std::ifstream stream{ PathOf(*norm), std::ios::binary };
            if (!stream) {
                return out;
            }
            std::string text{ std::istreambuf_iterator<char>{ stream }, std::istreambuf_iterator<char>{} };
            if (text.starts_with("\xEF\xBB\xBF")) {
                text.erase(0, 3);
            }
            const auto root = Core::Json::parse(text, nullptr, false, true);
            if (root.is_discarded() || !root.is_object()) {
                return out;
            }

            std::map<std::uint64_t, std::string> byIndex;
            if (const auto it = root.find("mods"); it != root.end() && it->is_array()) {
                for (const auto& mod : *it) {
                    if (mod.is_object() && mod.contains("name") && mod["name"].is_string()) {
                        if (const auto idx = mod.contains("index") ? Unsigned(mod["index"]) : std::nullopt) {
                            byIndex.emplace(*idx, mod["name"].get<std::string>());
                        }
                    }
                }
            }
            if (const auto it = root.find("headParts"); it != root.end() && it->is_array()) {
                for (const auto& part : *it) {
                    if (!part.is_object()) {
                        continue;
                    }
                    RE::BGSHeadPart* form = nullptr;
                    if (part.contains("formIdentifier") && part["formIdentifier"].is_string()) {
                        form = PartOf(part["formIdentifier"].get<std::string>());
                    } else if (const auto id = part.contains("formId") ? Unsigned(part["formId"]) : std::nullopt) {
                        const auto number = static_cast<std::uint32_t>(*id);
                        const auto index = (number >> 24) != 0xFE ? (number >> 24) : (number >> 12);
                        if (const auto mod = byIndex.find(index); mod != byIndex.end()) {
                            form = PartOf(mod->second, number);
                        }
                    }
                    if (form && IsFace(form)) {
                        out.presetFace = form;
                        break;
                    }
                }
            }
            if (const auto actor = root.find("actor"); actor != root.end() && actor->is_object()) {
                if (const auto weight = actor->find("weight"); weight != actor->end() && weight->is_number()) {
                    out.weight = PresetRules::NormalizeWeight(weight->get<double>());
                }
            }
            return out;
        }

        PresetRules::FaceHeadPartCandidate CandidateOf(const RE::BGSHeadPart* a_part, int a_playerSex, RE::TESRace* a_playerRace)
        {
            PresetRules::FaceHeadPartCandidate c;
            if (!a_part) {
                return c;
            }
            const auto* file = a_part->GetFile(0);
            const char* edid = a_part->GetFormEditorID();
            const char* name = a_part->GetFullName();
            const int   partSex = SexOf(a_part);
            c.formId = a_part->GetFormID();
            c.editorId = edid ? std::string{ edid } : std::string{};
            c.fullName = name ? std::string{ name } : std::string{};
            c.plugin = file && file->fileName ? std::string{ file->fileName } : std::string{};
            c.playable = a_part->flags.all(RE::BGSHeadPart::Flag::kPlayable);
            c.extraPart = a_part->flags.all(RE::BGSHeadPart::Flag::kIsExtraPart);
            c.matchesSex = partSex < 0 || partSex == a_playerSex;
            c.validForRace = a_part->validRaces && a_playerRace && a_part->validRaces->HasForm(a_playerRace);
            return c;
        }

        RE::BGSHeadPart* ResolveTargetFacePart(RE::BGSHeadPart* a_presetFace)
        {
            if (!a_presetFace) {
                return nullptr;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* base = player ? player->GetActorBase() : nullptr;
            auto* race = player ? player->GetRace() : nullptr;
            auto* data = RE::TESDataHandler::GetSingleton();
            if (!base || !race || !data) {
                return a_presetFace;
            }
            const int         playerSex = base->GetSex() == RE::SEX::kFemale ? 1 : 0;
            const char*       raceEdid = race->GetFormEditorID();
            const auto        presetCand = CandidateOf(a_presetFace, playerSex, race);
            std::vector<PresetRules::FaceHeadPartCandidate> candidates;
            for (const auto* part : data->GetFormArray<RE::BGSHeadPart>()) {
                if (part && IsFace(part)) {
                    candidates.push_back(CandidateOf(part, playerSex, race));
                }
            }
            const auto chosenId = PresetRules::SelectMatchingFaceHeadPart(presetCand, raceEdid ? raceEdid : "", candidates);
            if (chosenId == 0) {
                return a_presetFace;
            }
            if (auto* chosen = RE::TESForm::LookupByID<RE::BGSHeadPart>(chosenId)) {
                return chosen;
            }
            return a_presetFace;
        }

        // On the UI thread once the skin overrides are cleared (or the wait for it is over).
        void Apply(const std::string& a_file, const Hooks& a_hooks, std::uint32_t a_serial)
        {
            if (g_applied == a_serial || g_current.load() != a_serial) {
                return;  // applied already, or given up
            }
            g_applied = a_serial;
            if (!Film::Movie()) {
                Ended(a_hooks.send, a_serial, a_file, false, "the character menu closed");
                return;
            }
            const auto overrides = ReadPresetOverrides(a_file);
            auto*      targetFace = ResolveTargetFacePart(overrides.presetFace);
            if (targetFace) {
                SKSE::log::info("[racemenu] load {}: target face headpart {} ({:#x})", a_file,
                    targetFace->GetFormEditorID() ? targetFace->GetFormEditorID() : "", targetFace->GetFormID());
            }
            if (overrides.weight) {
                SKSE::log::info("[racemenu] load {}: target weight {:.0f}", a_file, *overrides.weight);
            }
            a_hooks.beforeLoad();
            if (targetFace && a_hooks.applyFacePart) {
                a_hooks.applyFacePart(targetFace);
            }
            auto ok = LoadThroughEditor(a_file);
            if (ok) {
                SKSE::log::info("[racemenu] load {}: through the film's preset editor, {}", a_file, *ok ? "loaded" : "failed");
            } else {
                ok = LoadNatively(a_file);
                SKSE::log::info("[racemenu] load {}: natively (the film has no preset editor), {}", a_file, *ok ? "loaded" : "failed");
            }
            if (!*ok) {
                Ended(a_hooks.send, a_serial, a_file, false, "RaceMenu could not load it");
                return;
            }
            a_hooks.afterSettle([hooks = a_hooks, file = a_file, a_serial, targetFace, targetWeight = overrides.weight] {
                if (targetFace && hooks.applyFacePart) {
                    hooks.applyFacePart(targetFace);
                }
                if (targetWeight && hooks.applyWeight) {
                    hooks.applyWeight(*targetWeight);
                }
                Ended(hooks.send, a_serial, file, true);
            });
        }

        void Load(std::string_view a_file, const Hooks& a_hooks)
        {
            const std::string file{ a_file };
            const auto        refuse = [&](std::string_view a_why) {
                SKSE::log::warn("[racemenu] load {}: refused, {}", file, a_why);
                a_hooks.send({ { "loaded", { { "file", file }, { "ok", false }, { "why", a_why } } } });
            };
            if (Busy()) {
                refuse("a preset is still loading or saving");
                return;
            }
            const auto norm = SafeRelativePreset(file);
            if (!norm) {
                refuse("it is not a preset file name");
                return;
            }
            std::error_code error;
            if (!fs::is_regular_file(PathOf(*norm), error)) {
                refuse("the file is not in the presets folder");
                return;
            }
            if (!Film::Movie()) {
                refuse("the character menu is not open");
                return;
            }

            const auto serial = ++g_serial;
            g_current = serial;
            g_loadSince = NowMs();
            g_loading = true;
            SKSE::log::info("[racemenu] load {}: clearing the player's skin overrides first", *norm);

            const auto proceed = [normFile = *norm, hooks = a_hooks, serial] { Apply(normFile, hooks, serial); };
            if (!ClearSkinOverrides([proceed] { Film::OnUI(proceed); })) {
                SKSE::log::warn("[racemenu] load {}: NiOverride.RemoveAllReferenceSkinOverrides could not be called; loading without it", *norm);
                proceed();
                return;
            }
            // Should Papyrus not answer, the load goes on without waiting further.
            Core::Frame::After(kClearWait, [proceed, normFile = *norm, serial] {
                Film::OnUI([proceed, normFile, serial] {
                    if (g_applied != serial && g_current.load() == serial) {
                        SKSE::log::warn("[racemenu] load {}: Papyrus did not clear the skin overrides within 2 s; loading anyway", normFile);
                    }
                    proceed();
                });
            });
        }

        // ---- Saving ----

        void Save(bool a_overwrite, std::string_view a_name, const Hooks& a_hooks)
        {
            const auto name = CleanName(a_name);
            const auto file = name.empty() ? std::string{ a_name } : name + ".jslot";
            const auto answer = [&](bool a_ok, std::string_view a_why) {
                if (a_ok) {
                    SKSE::log::info("[racemenu] save {}: saved{}", file, a_overwrite ? " (replacing)" : "");
                    a_hooks.send({ { "saved", { { "file", file }, { "ok", true } } } });
                } else {
                    SKSE::log::warn("[racemenu] save {}: {}", file, a_why);
                    a_hooks.send({ { "saved", { { "file", file }, { "ok", false }, { "why", a_why } } } });
                }
            };
            if (name.empty()) {
                answer(false, "name");
                return;
            }
            if (Busy()) {
                answer(false, "a preset is still loading or saving");
                return;
            }
            if (!Film::Movie()) {
                answer(false, "the character menu is not open");
                return;
            }
            std::error_code error;
            const auto      path = PathOf(file);
            if (!a_overwrite && fs::exists(path, error)) {
                answer(false, "exists");  // skee's IFileStream::Create would replace it without asking
                return;
            }

            g_saving = true;
            const auto skeePath = SkeePath(file);
            // CG.SavePreset(path: String, json: Boolean): true when it failed. The second argument must be a
            // Boolean: skee asserts it (G10).
            const std::array arguments{ RE::GFxValue{ skeePath.c_str() }, RE::GFxValue{ true } };
            const auto       result = Film::CharGen("SavePreset", arguments);
            g_saving = false;

            if (!result.IsBool()) {
                answer(false, "skee's CharGen has no SavePreset");
                return;
            }
            if (result.GetBool()) {
                answer(false, "RaceMenu could not write the file");
                return;
            }
            if (!fs::exists(path, error)) {
                answer(false, "the file is not there after saving");
                return;
            }
            answer(true, {});
            a_hooks.send(List());
        }

        // ---- Deleting ----

        void Delete(std::string_view a_file, const Hooks& a_hooks)
        {
            const std::string file{ a_file };
            const auto        answer = [&](bool a_ok, std::string_view a_why) {
                if (a_ok) {
                    SKSE::log::info("[racemenu] delete {}: deleted", file);
                    a_hooks.send({ { "deleted", { { "file", file }, { "ok", true } } } });
                } else {
                    SKSE::log::warn("[racemenu] delete {}: {}", file, a_why);
                    a_hooks.send({ { "deleted", { { "file", file }, { "ok", false }, { "why", a_why } } } });
                }
            };
            if (Busy()) {
                answer(false, "a preset is still loading or saving");
                return;
            }
            const auto norm = SafeRelativePreset(file);
            if (!norm) {
                answer(false, "it is not a preset file name");
                return;
            }
            const auto      path = PathOf(*norm);
            std::error_code error;
            if (!fs::is_regular_file(path, error) || error) {
                answer(false, "the file is not in the presets folder");
                return;
            }
            const bool removed = fs::remove(path, error);
            if (error || !removed) {
                answer(false, error ? error.message() : "could not delete the file");
                return;
            }
            answer(true, {});
            a_hooks.send(List());
        }
    }

    bool OnPage(const std::vector<std::string_view>& a_parts, const Hooks& a_hooks)
    {
        if (a_parts.empty()) {
            return false;
        }
        const auto verb = a_parts[0];
        if (verb == "presets") {
            a_hooks.send(List());
        } else if (verb == "preset" && a_parts.size() >= 2) {
            a_hooks.send(Read(a_parts[1]));
        } else if (verb == "load" && a_parts.size() >= 2) {
            Load(a_parts[1], a_hooks);
        } else if (verb == "save" && a_parts.size() >= 3) {
            Save(a_parts[1] == "1", a_parts[2], a_hooks);
        } else if (verb == "delete" && a_parts.size() >= 2) {
            Delete(a_parts[1], a_hooks);
        } else {
            return false;
        }
        return true;
    }

    bool Busy()
    {
        if (g_saving) {
            return true;
        }
        return g_loading && NowMs() - g_loadSince.load() < std::chrono::duration_cast<std::chrono::milliseconds>(kLoadMost).count();
    }

    void Reset()
    {
        g_loading = false;
        g_saving = false;
        g_loadSince = 0;
        g_current = ++g_serial;
    }
}
