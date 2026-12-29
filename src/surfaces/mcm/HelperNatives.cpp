#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <sstream>

#include "surfaces/mcm/Helper.h"
#include "surfaces/mcm/Internal.h"
#include "surfaces/mcm/Mcm.h"

// MCM_ConfigBase's native functions (data/Source/Scripts/MCM_ConfigBase.psc): MCM Helper's job, done by Lodestar.
// A mod's menu is its config (MCM\Config\<folder>\config.json), its settings' defaults beside it (settings.ini) and
// the player's values in MCM\Settings\<folder>.ini, which Lodestar writes as they change, as MCM Helper did. The
// config is read as the menu registers (Lodestar_Register) and again on LoadConfig, and the script's ModName and
// Pages are set from it, as MCM Helper set them.
//
// Not done yet: MCM Helper's keybinds.json (hotkeys outside the menu), and the question MCM Helper asked before
// taking a key another control uses (the key is taken).
namespace Lodestar::Mcm
{
    namespace
    {
        using Quest = RE::TESQuest;
        using namespace Detail;
        using Helper::Shown;
        constexpr auto kClass = "MCM_ConfigBase";

        struct Mod
        {
            std::string                                     folder;
            Json                                            config;
            Helper::Settings                                settings;
            std::map<std::string, std::vector<std::string>> menus;   // SetMenuOptions, by control id
            std::map<int, const Json*>                      placed;  // the shown page's controls, by place
            bool                                            loaded = false;
        };

        std::map<RE::FormID, Mod>                    g_mods;                // under Lock()
        std::map<std::string, Helper::Settings>      g_byName;              // standalone INI settings by lowercase folder name, under Lock()
        std::map<std::string, std::string>           g_folders;             // lowercase displayName/modName -> real folder name ("" = negative cache), under Lock()
        std::map<std::string, std::string>           g_preindexedFolders;   // static folder/modName/displayName mappings from game thread, under Lock()
        std::map<std::string, std::string>           g_preindexedDefaults;  // lowercase folder -> default settings.ini text from game thread, under Lock()
        std::atomic_bool                             g_preindexed{ false };
        std::set<std::pair<RE::FormID, std::string>> g_warnedMissing;       // deduplicates missing-config log spam per session, under Lock()
        std::set<std::string>                        g_warnedBadName;       // deduplicates non-plain folder name log spam per session, under Lock()

        std::mutex                           g_saveLock;    // serializes Data/MCM/Settings/*.ini disk writes outside Lock()
        std::map<std::string, std::uint64_t> g_folderRev;   // monotonic save revision per lowercase folder, under Lock()
        std::map<std::string, std::uint64_t> g_writtenRev;  // latest revision written per lowercase folder, under g_saveLock

        struct PendingSave
        {
            std::string   folder;
            std::string   content;
            std::uint64_t rev = 0;
        };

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

        // A config folder's name as a script or a config gives it: one plain name, so it can never point outside
        // MCM\Config or MCM\Settings ("..", a drive, a separator).
        bool PlainName(std::string_view a_name)
        {
            return !a_name.empty() && a_name.size() < 128 && a_name != "." && a_name != ".." && a_name.find("..") == std::string_view::npos &&
                   a_name.find_first_of("/\\:*?\"<>|") == std::string_view::npos &&
                   std::ranges::none_of(a_name, [](char c) { return static_cast<unsigned char>(c) < 0x20; });
        }

        // A file under Data, through the game's files: loose, or in an archive.
        std::optional<std::string> ReadGameFile(const std::string& a_path)
        {
            RE::BSResourceNiBinaryStream stream{ a_path };
            if (!stream.good() || !stream.stream) {
                return std::nullopt;
            }
            std::string text(stream.stream->totalSize, '\0');
            if (!text.empty() && !stream.read(text.data(), static_cast<std::uint32_t>(text.size()))) {
                return std::nullopt;
            }
            return text;
        }

        std::optional<std::string> ReadLoose(const std::filesystem::path& a_path)
        {
            std::ifstream file{ a_path, std::ios::binary };
            if (!file) {
                return std::nullopt;
            }
            std::stringstream text;
            text << file.rdbuf();
            return text.str();
        }

        std::optional<Json> ParseConfig(const std::string& a_folder)
        {
            if (!PlainName(a_folder)) {
                return std::nullopt;
            }
            const auto text = ReadGameFile(std::format("MCM\\Config\\{}\\config.json", a_folder));
            if (!text) {
                return std::nullopt;
            }
            auto json = Json::parse(*text, nullptr, false, true);
            if (json.is_discarded() || !json.is_object()) {
                SKSE::log::warn("[mcm] MCM\\Config\\{}\\config.json is not JSON Lodestar can read", a_folder);
                return std::nullopt;
            }
            return json;
        }

        // The mod's config folder: the one named by ModName, or else the one whose config calls itself that (a
        // save made after the name was set to the config's displayName). Game thread only.
        std::optional<std::pair<std::string, Json>> FindConfig(const std::string& a_name)
        {
            if (a_name.empty()) {
                return std::nullopt;
            }
            {
                std::string mapped;
                {
                    const std::scoped_lock lock{ Lock() };
                    if (const auto it = g_preindexedFolders.find(Lower(a_name)); it != g_preindexedFolders.end()) {
                        mapped = it->second;
                    }
                }
                if (!mapped.empty()) {
                    if (auto json = ParseConfig(mapped)) {
                        return std::pair{ std::move(mapped), std::move(*json) };
                    }
                }
            }
            if (!PlainName(a_name)) {
                bool first = false;
                {
                    const std::scoped_lock lock{ Lock() };
                    first = g_warnedBadName.insert(a_name).second;
                }
                if (first) {
                    SKSE::log::warn("[mcm] a menu names its config folder \"{}\", which is not a plain folder name: it is looked for by its config's name only", a_name);
                }
            } else if (auto json = ParseConfig(a_name)) {
                return std::pair{ a_name, std::move(*json) };
            }
            std::error_code error;
            for (std::filesystem::directory_iterator it{ "Data/MCM/Config", error }, end; !error && it != end; it.increment(error)) {
                std::error_code entryError;
                if (!it->is_directory(entryError) || entryError) {
                    continue;
                }
                const auto u8 = it->path().filename().u8string();
                const std::string name(reinterpret_cast<const char*>(u8.data()), u8.size());
                auto       json = ParseConfig(name);
                if (json && (Lower(StringOf(*json, "modName")) == Lower(a_name) || Lower(StringOf(*json, "displayName")) == Lower(a_name))) {
                    return std::pair{ name, std::move(*json) };
                }
            }
            return std::nullopt;
        }

        RE::VMHandle HandleOf(Quest* a_quest)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            return policy && a_quest ? policy->GetHandleForObject(Quest::FORMTYPE, a_quest) : 0;
        }

        // "Plugin.esp|0x800" or "Plugin.esp|800".
        RE::TESForm* FormOf(std::string_view a_text)
        {
            const auto bar = a_text.find('|');
            if (bar == std::string_view::npos) {
                return nullptr;
            }
            auto id = a_text.substr(bar + 1);
            if (id.starts_with("0x") || id.starts_with("0X")) {
                id.remove_prefix(2);
            }
            RE::FormID local = 0;
            if (std::from_chars(id.data(), id.data() + id.size(), local, 16).ec != std::errc{}) {
                return nullptr;
            }
            auto* data = RE::TESDataHandler::GetSingleton();
            return data ? data->LookupForm(local, a_text.substr(0, bar)) : nullptr;
        }

        // ---- Loading ----

        void SetProperties(Mod& a_mod, const RE::BSTSmartPointer<RE::BSScript::Object>& a_object)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (!vm || !a_object) {
                return;
            }
            // Leave ModName untouched on the Papyrus object: overwriting it with displayName bakes the display name
            // into the save, so configs packed in a BSA could no longer be found by folder name on later sessions.
            std::vector<std::string> pages;
            if (const auto list = a_mod.config.find("pages"); list != a_mod.config.end() && list->is_array()) {
                for (const auto& page : *list) {
                    pages.push_back(StringOf(page, "pageDisplayName"));
                }
            }
            RE::BSTSmartPointer<RE::BSScript::Array> array;
            if (auto* variable = a_object->GetProperty("Pages");
                variable && vm->CreateArray(RE::BSScript::TypeInfo{ RE::BSScript::TypeInfo::RawType::kString }, static_cast<std::uint32_t>(pages.size()), array) && array) {
                for (std::uint32_t i = 0; i < pages.size(); ++i) {
                    (*array)[i].SetString(pages[i]);
                }
                variable->SetArray(array);
            }
        }

        // Reads the mod's config and settings, and sets its script's Pages from them. VM thread.
        bool Load(Quest* a_quest, const RE::BSTSmartPointer<RE::BSScript::Object>& a_object)
        {
            if (!a_quest || !a_object) {
                return false;
            }
            std::string folder;
            {
                const std::scoped_lock lock{ Lock() };
                if (const auto it = g_mods.find(a_quest->GetFormID()); it != g_mods.end() && it->second.loaded) {
                    folder = it->second.folder;
                }
            }
            if (folder.empty()) {
                const auto* name = a_object->GetProperty("ModName");
                folder = name && name->IsString() ? std::string{ name->GetString() } : std::string{};
            }
            auto found = FindConfig(folder);
            // MCM Helper resolves MCM\Config\<PluginStem>\config.json from the quest's defining plugin when ModName is
            // left empty on the quest (e.g. PhotoMode.esp, Crafting Grants XP.esp), or if ModName holds a stale displayName.
            std::string pluginStem;
            if (!found) {
                if (const auto* file = a_quest->GetFile(0)) {
                    pluginStem = Helper::PluginStem(file->GetFilename());
                    if (!pluginStem.empty() && Lower(pluginStem) != Lower(folder)) {
                        found = FindConfig(pluginStem);
                    }
                }
            }
            if (!found) {
                const std::string& label = !folder.empty() ? folder : pluginStem;
                bool               first = false;
                {
                    const std::scoped_lock lock{ Lock() };
                    first = g_warnedMissing.emplace(a_quest->GetFormID(), label).second;
                }
                if (first) {
                    SKSE::log::warn("[mcm] {:08X}: no MCM\\Config folder for its menu \"{}\"", a_quest->GetFormID(), label);
                }
                return false;
            }
            const auto defaultsText = ReadGameFile(std::format("MCM\\Config\\{}\\settings.ini", found->first)).value_or("");
            const auto userText = ReadLoose(std::filesystem::path{ "Data/MCM/Settings" } / (found->first + ".ini")).value_or("");
            const std::scoped_lock lock{ Lock() };
            auto&                  mod = g_mods[a_quest->GetFormID()];
            // The shown page's controls point into the config about to be replaced.
            mod.placed.clear();
            mod.folder = std::move(found->first);
            mod.config = std::move(found->second);
            mod.settings = {};
            mod.settings.LoadDefaults(defaultsText);
            mod.settings.LoadUser(userText);
            mod.loaded = true;
            const auto folderKey = Lower(mod.folder);
            g_preindexedDefaults[folderKey] = defaultsText;
            g_preindexedFolders[folderKey] = mod.folder;
            g_folders[folderKey] = mod.folder;
            if (const auto name = StringOf(mod.config, "modName"); !name.empty()) {
                g_preindexedFolders.try_emplace(Lower(name), mod.folder);
                g_folders[Lower(name)] = mod.folder;
            }
            if (const auto display = StringOf(mod.config, "displayName"); !display.empty()) {
                g_preindexedFolders.try_emplace(Lower(display), mod.folder);
                g_folders[Lower(display)] = mod.folder;
            }
            g_byName[folderKey] = mod.settings;
            SetProperties(mod, a_object);
            SKSE::log::info("[mcm] read the MCM Helper menu of {} (MCM\\Config\\{})", StringOf(mod.config, "displayName"), mod.folder);
            return true;
        }

        // Ensures the mod of a quest is loaded. Lock not held here; callers must re-lookup via FindLoadedLocked under Lock().
        bool EnsureLoaded(Quest* a_quest)
        {
            if (!a_quest) {
                return false;
            }
            {
                const std::scoped_lock lock{ Lock() };
                if (const auto it = g_mods.find(a_quest->GetFormID()); it != g_mods.end() && it->second.loaded) {
                    return true;
                }
            }
            return Load(a_quest, ObjectOf(HandleOf(a_quest), kClass));
        }

        // Finds a loaded mod. Caller MUST hold Lock().
        Mod* FindLoadedLocked(Quest* a_quest)
        {
            if (!a_quest) {
                return nullptr;
            }
            const auto it = g_mods.find(a_quest->GetFormID());
            return it != g_mods.end() && it->second.loaded ? &it->second : nullptr;
        }

        // Caller MUST hold Lock().
        std::uint64_t NextSaveRevLocked(const std::string& a_folder)
        {
            return ++g_folderRev[Lower(a_folder)];
        }

        // Writes serialized user INI text to Data/MCM/Settings/<folder>.ini outside Lock().
        void SaveFolderText(const PendingSave& a_save)
        {
            if (!PlainName(a_save.folder)) {
                return;
            }
            const std::scoped_lock saveLock{ g_saveLock };
            auto&                  written = g_writtenRev[Lower(a_save.folder)];
            if (a_save.rev < written) {
                return;  // a newer snapshot was already flushed to disk
            }
            written = a_save.rev;

            std::error_code error;
            const auto      dir = std::filesystem::path{ "Data/MCM/Settings" };
            std::filesystem::create_directories(dir, error);
            const auto target = dir / (a_save.folder + ".ini");
            const auto temp = dir / (a_save.folder + ".ini.tmp");
            {
                std::ofstream file{ temp, std::ios::binary | std::ios::trunc };
                if (file && (file << a_save.content) && file.good()) {
                    file.close();
                    std::filesystem::rename(temp, target, error);
                    if (!error) {
                        return;
                    }
                    std::filesystem::remove(temp, error);
                }
            }
            std::ofstream file{ target, std::ios::binary | std::ios::trunc };
            if (!file) {
                SKSE::log::warn("[mcm] could not write MCM\\Settings\\{}.ini", a_save.folder);
                return;
            }
            file << a_save.content;
        }

        // ---- Values ----

        // The script a value lives on: the form a control names, or the mod's own.
        RE::BSTSmartPointer<RE::BSScript::Object> SourceObject(Quest* a_self, const Json& a_values)
        {
            const auto source = StringOf(a_values, "sourceForm");
            const auto script = StringOf(a_values, "scriptName");
            if (source.empty()) {
                return ObjectOf(HandleOf(a_self), script.empty() ? kClass : script);
            }
            auto* form = FormOf(source);
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!form || !policy || script.empty()) {
                return {};
            }
            return ObjectOf(policy->GetHandleForObject(form->GetFormType(), form), script);
        }

        // A control's value, from where its valueOptions say it lives. Called with the lock held.
        std::optional<Shown> Read(Quest* a_self, Mod& a_mod, const Json& a_control)
        {
            const auto values = a_control.find("valueOptions");
            if (values == a_control.end() || !values->is_object()) {
                return std::nullopt;
            }
            const auto source = Lower(StringOf(*values, "sourceType"));
            const auto type = Lower(StringOf(a_control, "type"));
            const bool text = type == "menu" || type == "input" || type == "text";
            const auto fallback = [&]() -> std::string {
                const auto it = values->find("defaultValue");
                if (it == values->end()) {
                    return {};
                }
                return it->is_string() ? it->get<std::string>() : it->is_boolean() ? (it->get<bool>() ? "1" : "0") : it->dump(-1, ' ', false, Json::error_handler_t::replace);
            };
            if (source.starts_with("modsetting")) {
                const auto value = a_mod.settings.Get(Helper::IdOf(a_control)).value_or(fallback());
                return text ? Shown{ value, 0.0f } : Shown{ "", source == "modsettingbool" ? (Helper::Settings::AsBool(value) ? 1.0f : 0.0f) : Helper::Settings::AsFloat(value) };
            }
            if (source == "globalvalue") {
                auto* global = FormOf(StringOf(*values, "sourceForm"));
                return global && global->Is(RE::FormType::Global) ? std::optional{ Shown{ "", global->As<RE::TESGlobal>()->value } } : std::nullopt;
            }
            if (source.starts_with("propertyvalue")) {
                const auto object = SourceObject(a_self, *values);
                const auto* variable = object ? object->GetProperty(StringOf(*values, "propertyName")) : nullptr;
                if (!variable) {
                    return std::nullopt;
                }
                if (variable->IsString()) {
                    return Shown{ std::string{ variable->GetString() }, 0.0f };
                }
                if (variable->IsBool()) {
                    return Shown{ "", variable->GetBool() ? 1.0f : 0.0f };
                }
                if (variable->IsFloat()) {
                    return Shown{ "", variable->GetFloat() };
                }
                if (variable->IsInt()) {
                    return Shown{ "", static_cast<float>(variable->GetSInt()) };
                }
                return std::nullopt;
            }
            // A text control's value written in its config.
            if (const auto it = values->find("value"); it != values->end()) {
                return Shown{ it->is_string() ? it->get<std::string>() : it->dump(-1, ' ', false, Json::error_handler_t::replace), 0.0f };
            }
            return std::nullopt;
        }

        // Writes a control's value where it lives. Called with the lock held. Populates a_save when a mod setting
        // changed so the caller can flush it to disk after releasing Lock().
        bool Write(Quest* a_self, Mod& a_mod, const Json& a_control, const Shown& a_value, std::optional<PendingSave>& a_save)
        {
            const auto values = a_control.find("valueOptions");
            if (values == a_control.end() || !values->is_object()) {
                return false;
            }
            const auto source = Lower(StringOf(*values, "sourceType"));
            if (source.starts_with("modsetting")) {
                std::string value = a_value.text;
                if (source == "modsettingbool") {
                    value = a_value.number != 0.0f ? "1" : "0";
                } else if (source == "modsettingint") {
                    value = std::to_string(Memory::SafeRoundInt32(a_value.number).value_or(0));
                } else if (source == "modsettingfloat") {
                    value = Helper::Settings::FromFloat(a_value.number);
                }
                const auto id = Helper::IdOf(a_control);
                if (a_mod.settings.Set(id, value)) {
                    a_save = PendingSave{ a_mod.folder, a_mod.settings.UserIni(), NextSaveRevLocked(a_mod.folder) };
                    if (const auto it = g_byName.find(Lower(a_mod.folder)); it != g_byName.end()) {
                        it->second.Set(id, value);
                    }
                }
                return true;
            }
            if (source == "globalvalue") {
                if (auto* global = FormOf(StringOf(*values, "sourceForm")); global && global->Is(RE::FormType::Global)) {
                    global->As<RE::TESGlobal>()->value = a_value.number;
                }
                return true;
            }
            if (source.starts_with("propertyvalue")) {
                const auto object = SourceObject(a_self, *values);
                if (auto* variable = object ? object->GetProperty(StringOf(*values, "propertyName")) : nullptr) {
                    if (source == "propertyvaluebool") {
                        variable->SetBool(a_value.number != 0.0f);
                    } else if (source == "propertyvaluefloat") {
                        variable->SetFloat(a_value.number);
                    } else if (source == "propertyvaluestring") {
                        variable->SetString(a_value.text);
                    } else {
                        variable->SetSInt(Memory::SafeRoundInt32(a_value.number).value_or(0));
                    }
                }
                return true;
            }
            return false;
        }

        // Whether a group's control (a toggle or hiddenToggle on this page that declares it) is on. Lock held.
        std::function<bool(int)> GroupsOf(Quest* a_self, Mod& a_mod, const Json& a_pageJson)
        {
            std::map<int, bool> groups;
            if (const auto content = a_pageJson.find("content"); content != a_pageJson.end() && content->is_array()) {
                for (const auto& control : *content) {
                    const auto group = control.find("groupControl");
                    if (group != control.end() && group->is_number_integer()) {
                        groups[group->get<int>()] = Read(a_self, a_mod, control).value_or(Shown{}).number != 0.0f;
                    }
                }
            }
            return [groups](int a_group) {
                const auto it = groups.find(a_group);
                return it == groups.end() || it->second;
            };
        }

        // ---- After a change ----

        // The option shows its new value; a group's control builds the page again, since others hang on it.
        // Lock held.
        void Shows(Quest* a_self, Mod& a_mod, int a_place, const Json& a_control, const Shown& a_value)
        {
            const auto type = Lower(StringOf(a_control, "type"));
            if (a_control.contains("groupControl")) {
                ResetPage(a_self->GetFormID());
                return;
            }
            auto& page = PageOf(a_self->GetFormID());
            if (type == "enum" || type == "stepper") {
                const auto options = Helper::OptionsOf(a_control, a_mod.menus);
                const auto at = static_cast<int>(a_value.number);
                page.SetRaw(a_place, at >= 0 && at < static_cast<int>(options.size()) ? options[at] : std::string{}, a_value.number);
            } else if (type == "menu" || type == "input" || type == "text") {
                page.SetRaw(a_place, a_value.text, std::nullopt);
            } else {
                page.SetRaw(a_place, std::nullopt, a_value.number);
            }
            OptionsChanged(a_self->GetFormID(), a_place, true);
        }

        // Replaces every "{value}" placeholder in a string with the control's string value.
        std::string SubstituteValue(std::string a_text, std::string_view a_value)
        {
            constexpr std::string_view kToken = "{value}";
            std::size_t                pos = 0;
            while ((pos = a_text.find(kToken, pos)) != std::string::npos) {
                a_text.replace(pos, kToken.size(), a_value);
                pos += a_value.size();
            }
            return a_text;
        }

        // Binds "{value}" as the Papyrus type matching the control's source or widget kind.
        RE::BSScript::Variable TypedActionValue(const Json& a_control, const Shown& a_shown, const std::string& a_textValue)
        {
            RE::BSScript::Variable out;
            std::string            source;
            if (const auto values = a_control.find("valueOptions"); values != a_control.end() && values->is_object()) {
                source = Lower(StringOf(*values, "sourceType"));
            }
            if (source == "modsettingbool" || source == "propertyvaluebool") {
                out.SetBool(a_shown.number != 0.0f);
                return out;
            }
            if (source == "modsettingint" || source == "propertyvalueint") {
                out.SetSInt(Memory::SafeRoundInt32(a_shown.number).value_or(0));
                return out;
            }
            if (source == "modsettingfloat" || source == "propertyvaluefloat" || source == "globalvalue") {
                out.SetFloat(a_shown.number);
                return out;
            }
            if (source == "modsettingstring" || source == "propertyvaluestring") {
                out.SetString(a_shown.text);
                return out;
            }
            const auto controlType = Lower(StringOf(a_control, "type"));
            if (controlType == "toggle") {
                out.SetBool(a_shown.number != 0.0f);
            } else if (controlType == "enum" || controlType == "stepper" || controlType == "color" || controlType == "keymap") {
                out.SetSInt(Memory::SafeRoundInt32(a_shown.number).value_or(0));
            } else if (controlType == "slider") {
                out.SetFloat(a_shown.number);
            } else {
                out.SetString(a_textValue);
            }
            return out;
        }

        // A control's action (CallFunction, CallGlobalFunction, SendEvent, RunConsoleCommand), its parameters as
        // written, "{value}" the control's new value.
        void Act(Quest* a_self, const Json& a_control, const Shown& a_shown)
        {
            const auto action = a_control.find("action");
            if (action == a_control.end() || !action->is_object()) {
                return;
            }
            const std::string textValue = a_shown.text.empty() ? Helper::Settings::FromFloat(a_shown.number) : a_shown.text;
            const auto        type = Lower(StringOf(*action, "type"));

            if (type == "sendevent") {
                const auto eventName = StringOf(*action, "eventName");
                if (eventName.empty()) {
                    SKSE::log::warn("[mcm] SendEvent action is missing eventName");
                    return;
                }
                const auto strArg = SubstituteValue(StringOf(*action, "strArg"), textValue);
                float      numArg = 0.0f;
                if (const auto it = action->find("numArg"); it != action->end()) {
                    if (it->is_number()) {
                        numArg = it->get<float>();
                    } else if (it->is_boolean()) {
                        numArg = it->get<bool>() ? 1.0f : 0.0f;
                    } else if (it->is_string() && it->get<std::string>() == "{value}") {
                        numArg = a_shown.number;
                    }
                }
                RE::TESForm* sender = a_self;
                if (const auto form = StringOf(*action, "form"); !form.empty()) {
                    sender = FormOf(form);
                }
                SKSE::ModCallbackEvent ev{ eventName, strArg, numArg, sender };
                if (auto* source = SKSE::GetModCallbackEventSource()) {
                    source->SendEvent(&ev);
                }
                return;
            }

            if (type == "runconsolecommand") {
                auto command = SubstituteValue(StringOf(*action, "command"), textValue);
                if (command.empty()) {
                    SKSE::log::warn("[mcm] RunConsoleCommand action is missing command");
                    return;
                }
                SKSE::GetTaskInterface()->AddTask([cmd = std::move(command)] {
                    RE::Console::ExecuteCommand(cmd.c_str());
                });
                return;
            }

            if (type != "callglobalfunction" && type != "callfunction" && !type.empty()) {
                SKSE::log::warn("[mcm] unsupported action type \"{}\"", type);
                return;
            }

            auto* args = new Arguments();
            if (const auto params = action->find("params"); params != action->end() && params->is_array()) {
                for (const auto& param : *params) {
                    RE::BSScript::Variable value;
                    if (param.is_string()) {
                        const auto text = param.get<std::string>();
                        if (text == "{value}") {
                            value = TypedActionValue(a_control, a_shown, textValue);
                        } else {
                            value.SetString(text);
                        }
                    } else if (param.is_boolean()) {
                        value.SetBool(param.get<bool>());
                    } else if (param.is_number_integer()) {
                        value.SetSInt(param.get<std::int32_t>());
                    } else if (param.is_number()) {
                        value.SetFloat(param.get<float>());
                    }
                    args->values.push_back(std::move(value));
                }
            }
            const auto function = StringOf(*action, "function");
            if (type == "callglobalfunction") {
                auto script = StringOf(*action, "script");
                if (script.empty()) {
                    script = StringOf(*action, "scriptName");
                }
                CallStatic(script, function, args);
                return;
            }
            const auto form = StringOf(*action, "form");
            auto       script = StringOf(*action, "scriptName");
            if (script.empty()) {
                script = StringOf(*action, "script");
            }
            if (form.empty()) {
                CallMethod(HandleOf(a_self), script.empty() ? kClass : script, function, args);
                return;
            }
            auto* target = FormOf(form);
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!target || !policy || script.empty()) {
                SKSE::log::warn("[mcm] an action names {} with no script Lodestar can call", form);
                delete args;
                return;
            }
            CallMethod(policy->GetHandleForObject(target->GetFormType(), target), script, function, args);
        }

        // OnSettingChange on the mod's script, for a control with an id.
        void Changed(Quest* a_self, const Json& a_control)
        {
            if (const auto id = Helper::IdOf(a_control); !id.empty()) {
                CallMethod(HandleOf(a_self), kClass, "OnSettingChange", RE::MakeFunctionArguments(std::string{ id }));
            }
        }

        // A control on the shown page, by an option id, with its mod. Lock held while it is used.
        const Json* ControlAt(Mod& a_mod, std::int32_t a_option)
        {
            const auto it = a_mod.placed.find(a_option % 256);
            return it != a_mod.placed.end() ? it->second : nullptr;
        }

        // Sets a control's value, shows it, runs its action and tells the mod. Lock not held.
        void Change(Quest* a_self, std::int32_t a_option, const std::function<std::optional<Shown>(Mod&, const Json&)>& a_new)
        {
            if (!EnsureLoaded(a_self)) {
                return;
            }
            // A copy of the control: once the lock is let go, the config may be read again and the original freed.
            Json                       control;
            Shown                      value;
            std::optional<PendingSave> pendingSave;
            {
                const std::scoped_lock lock{ Lock() };
                auto*                  mod = FindLoadedLocked(a_self);
                const auto*            at = mod ? ControlAt(*mod, a_option) : nullptr;
                if (!at) {
                    return;
                }
                const auto shown = a_new(*mod, *at);
                if (!shown) {
                    return;
                }
                const bool wrote = Write(a_self, *mod, *at, *shown, pendingSave);
                const bool isActionText = Lower(StringOf(*at, "type")) == "text" && at->contains("action");
                if (wrote || isActionText) {
                    Shows(a_self, *mod, a_option % 256, *at, *shown);
                }
                value = *shown;
                control = *at;
            }
            if (pendingSave) {
                SaveFolderText(*pendingSave);
            }
            Act(a_self, control, value);
            Changed(a_self, control);
        }

        // ---- The natives ----

        void LoadConfig(Quest* a_self)
        {
            if (a_self) {
                Load(a_self, ObjectOf(HandleOf(a_self), kClass));
            }
        }

        void OnPageReset(Quest* a_self, std::string a_page)
        {
            if (!EnsureLoaded(a_self)) {
                return;
            }
            {
                const std::scoped_lock lock{ Lock() };
                auto*                  mod = FindLoadedLocked(a_self);
                if (!mod) {
                    return;
                }
                const auto* pageJson = Helper::PageOf(mod->config, a_page);
                if (!pageJson) {
                    mod->placed.clear();
                    return;
                }
                const auto groups = GroupsOf(a_self, *mod, *pageJson);
                mod->placed = Helper::Build(
                    PageOf(a_self->GetFormID()), mod->config, *pageJson, [&](const Json& a_control) { return Read(a_self, *mod, a_control); }, groups, mod->menus);
            }
            // MCM Helper's own event for a page opened, which a mod may override.
            CallMethod(HandleOf(a_self), kClass, "OnPageSelect", RE::MakeFunctionArguments(std::string{ a_page }));
        }

        void OnOptionHighlight(Quest* a_self, std::int32_t a_option)
        {
            if (!EnsureLoaded(a_self)) {
                return;
            }
            const std::scoped_lock lock{ Lock() };
            auto*                  mod = FindLoadedLocked(a_self);
            if (const auto* control = mod ? ControlAt(*mod, a_option) : nullptr) {
                PageOf(a_self->GetFormID()).SetInfo(StringOf(*control, "help"));
            }
        }

        void OnOptionSelect(Quest* a_self, std::int32_t a_option)
        {
            Change(a_self, a_option, [&](Mod& a_mod, const Json& a_control) -> std::optional<Shown> {
                const auto type = Lower(StringOf(a_control, "type"));
                const auto now = Read(a_self, a_mod, a_control).value_or(Shown{});
                if (type == "toggle") {
                    return Shown{ "", now.number != 0.0f ? 0.0f : 1.0f };
                }
                if (type == "stepper") {
                    const auto count = static_cast<int>(Helper::OptionsOf(a_control, a_mod.menus).size());
                    return Shown{ "", count ? static_cast<float>((static_cast<int>(now.number) + 1) % count) : 0.0f };
                }
                if (type == "text" && a_control.contains("action")) {
                    return now;  // nothing to set: the action runs
                }
                return std::nullopt;
            });
        }

        void OnOptionDefault(Quest* a_self, std::int32_t a_option)
        {
            Change(a_self, a_option, [&](Mod& a_mod, const Json& a_control) -> std::optional<Shown> {
                const auto values = a_control.find("valueOptions");
                if (values == a_control.end() || !values->is_object()) {
                    return std::nullopt;
                }
                auto text = a_mod.settings.Default(Helper::IdOf(a_control));
                if (!text && values->contains("defaultValue")) {
                    const auto& d = (*values)["defaultValue"];
                    text = d.is_string() ? d.get<std::string>() : d.is_boolean() ? (d.get<bool>() ? "1" : "0") : d.dump(-1, ' ', false, Json::error_handler_t::replace);
                }
                if (!text) {
                    return std::nullopt;
                }
                const auto type = Lower(StringOf(a_control, "type"));
                if (type == "menu") {
                    const auto options = Helper::OptionsOf(a_control, a_mod.menus);
                    int        index = 0;
                    for (std::size_t i = 0; i < options.size(); ++i) {
                        if (Memory::StringsMatch(options[i], *text)) {
                            index = static_cast<int>(i);
                            break;
                        }
                    }
                    return Shown{ *text, static_cast<float>(index) };
                }
                if (type == "input") {
                    return Shown{ *text, 0.0f };
                }
                return Shown{ "", type == "toggle" ? (Helper::Settings::AsBool(*text) ? 1.0f : 0.0f) : Helper::Settings::AsFloat(*text) };
            });
        }

        std::optional<std::string> DefaultFallbackOf(const Mod& a_mod, const Json& a_control)
        {
            if (auto text = a_mod.settings.Default(Helper::IdOf(a_control))) {
                return text;
            }
            if (const auto values = a_control.find("valueOptions"); values != a_control.end() && values->is_object()) {
                if (const auto d = values->find("defaultValue"); d != values->end()) {
                    return d->is_string() ? d->get<std::string>() : d->is_boolean() ? (d->get<bool>() ? "1" : "0") : d->dump(-1, ' ', false, Json::error_handler_t::replace);
                }
            }
            return std::nullopt;
        }

        void OnOptionSliderOpen(Quest* a_self, std::int32_t a_option)
        {
            if (!EnsureLoaded(a_self)) {
                return;
            }
            const std::scoped_lock lock{ Lock() };
            auto*                  mod = FindLoadedLocked(a_self);
            const auto*            control = mod ? ControlAt(*mod, a_option) : nullptr;
            auto&                  page = PageOf(a_self->GetFormID());
            if (!control || !page.In(Stage::kSlider)) {
                return;
            }
            const auto valuesIt = control->find("valueOptions");
            const Json values = valuesIt != control->end() && valuesIt->is_object() ? *valuesIt : Json::object();
            auto&      dialog = page.Dialog();
            dialog.sliderStart = Read(a_self, *mod, *control).value_or(Shown{}).number;
            dialog.sliderMin = Helper::FloatOf(values, "min", 0.0f);
            dialog.sliderMax = Helper::FloatOf(values, "max", 100.0f);
            dialog.sliderInterval = Helper::FloatOf(values, "step", 1.0f);
            const auto fallback = mod->settings.Default(Helper::IdOf(*control));
            dialog.sliderDefault = fallback ? Helper::Settings::AsFloat(*fallback) : Helper::FloatOf(values, "defaultValue", dialog.sliderStart);
        }

        void OnOptionSliderAccept(Quest* a_self, std::int32_t a_option, float a_value)
        {
            Change(a_self, a_option, [&](Mod&, const Json&) { return std::optional{ Shown{ "", a_value } }; });
        }

        void OnOptionMenuOpen(Quest* a_self, std::int32_t a_option)
        {
            if (!EnsureLoaded(a_self)) {
                return;
            }
            const std::scoped_lock lock{ Lock() };
            auto*                  mod = FindLoadedLocked(a_self);
            const auto*            control = mod ? ControlAt(*mod, a_option) : nullptr;
            auto&                  page = PageOf(a_self->GetFormID());
            if (!control || !page.In(Stage::kMenu)) {
                return;
            }
            auto&      dialog = page.Dialog();
            const auto options = Helper::OptionsOf(*control, mod->menus);
            dialog.menuOptions = options;
            const auto now = Read(a_self, *mod, *control).value_or(Shown{});
            const bool byText = Lower(StringOf(*control, "type")) == "menu";
            const auto indexOf = [&](const std::string& a_text) {
                for (std::size_t i = 0; i < options.size(); ++i) {
                    if (Memory::StringsMatch(options[i], a_text)) {
                        return static_cast<int>(i);
                    }
                }
                return -1;
            };
            dialog.menuStart = byText ? indexOf(now.text) : static_cast<int>(now.number);
            if (const auto fallback = DefaultFallbackOf(*mod, *control)) {
                dialog.menuDefault = byText ? indexOf(*fallback) : Helper::Settings::AsInt(*fallback);
            }
        }

        void OnOptionMenuAccept(Quest* a_self, std::int32_t a_option, std::int32_t a_index)
        {
            Change(a_self, a_option, [&](Mod& a_mod, const Json& a_control) -> std::optional<Shown> {
                const auto options = Helper::OptionsOf(a_control, a_mod.menus);
                if (a_index < 0 || a_index >= static_cast<int>(options.size())) {
                    return std::nullopt;
                }
                if (Lower(StringOf(a_control, "type")) != "menu") {
                    return Shown{ "", static_cast<float>(a_index) };
                }
                return Shown{ options[a_index], 0.0f };
            });
        }

        void OnOptionColorOpen(Quest* a_self, std::int32_t a_option)
        {
            if (!EnsureLoaded(a_self)) {
                return;
            }
            const std::scoped_lock lock{ Lock() };
            auto*                  mod = FindLoadedLocked(a_self);
            const auto*            control = mod ? ControlAt(*mod, a_option) : nullptr;
            auto&                  page = PageOf(a_self->GetFormID());
            if (!control || !page.In(Stage::kColor)) {
                return;
            }
            page.Dialog().colorStart = static_cast<int>(Memory::MaskColor(Read(a_self, *mod, *control).value_or(Shown{}).number));
            if (const auto fallback = DefaultFallbackOf(*mod, *control)) {
                page.Dialog().colorDefault = static_cast<int>(Memory::MaskColorInt(Helper::Settings::AsInt(*fallback)));
            }
        }

        void OnOptionColorAccept(Quest* a_self, std::int32_t a_option, std::int32_t a_color)
        {
            Change(a_self, a_option, [&](Mod&, const Json&) { return std::optional{ Shown{ "", static_cast<float>(Memory::MaskColorInt(a_color)) } }; });
        }

        void OnOptionKeyMapChange(Quest* a_self, std::int32_t a_option, std::int32_t a_key, std::string, std::string)
        {
            Change(a_self, a_option, [&](Mod&, const Json&) { return std::optional{ Shown{ "", static_cast<float>(a_key) } }; });
        }

        void OnOptionInputOpen(Quest* a_self, std::int32_t a_option)
        {
            if (!EnsureLoaded(a_self)) {
                return;
            }
            const std::scoped_lock lock{ Lock() };
            auto*                  mod = FindLoadedLocked(a_self);
            const auto*            control = mod ? ControlAt(*mod, a_option) : nullptr;
            auto&                  page = PageOf(a_self->GetFormID());
            if (control && page.In(Stage::kInput)) {
                page.Dialog().inputText = Read(a_self, *mod, *control).value_or(Shown{}).text;
            }
        }

        void OnOptionInputAccept(Quest* a_self, std::int32_t a_option, std::string a_text)
        {
            Change(a_self, a_option, [&](Mod&, const Json&) { return std::optional{ Shown{ a_text, 0.0f } }; });
        }

        // The name of the control that uses the key, so another mod's menu asks before taking it.
        std::string GetCustomControl(Quest* a_self, std::int32_t a_key)
        {
            if (a_key < 0 || !EnsureLoaded(a_self)) {
                return {};
            }
            const std::scoped_lock lock{ Lock() };
            auto*                  mod = FindLoadedLocked(a_self);
            if (!mod) {
                return {};
            }
            std::string found;
            Helper::EachControl(mod->config, [&](const Json& a_control) {
                if (found.empty() && Lower(StringOf(a_control, "type")) == "keymap" &&
                    static_cast<int>(Read(a_self, *mod, a_control).value_or(Shown{ "", -1.0f }).number) == a_key) {
                    found = Translated(StringOf(a_control, "text"));
                }
            });
            return found;
        }

        template <class T>
        T Setting(Quest* a_self, const std::string& a_id, T a_none)
        {
            if (!EnsureLoaded(a_self)) {
                return a_none;
            }
            const std::scoped_lock lock{ Lock() };
            auto*                  mod = FindLoadedLocked(a_self);
            if (!mod) {
                return a_none;
            }
            const auto value = mod->settings.Get(a_id);
            if (!value) {
                return a_none;
            }
            if constexpr (std::is_same_v<T, bool>) {
                return Helper::Settings::AsBool(*value);
            } else if constexpr (std::is_same_v<T, std::int32_t>) {
                return Helper::Settings::AsInt(*value);
            } else if constexpr (std::is_same_v<T, float>) {
                return Helper::Settings::AsFloat(*value);
            } else {
                return *value;
            }
        }

        void SetSetting(Quest* a_self, const std::string& a_id, std::string a_value)
        {
            if (!EnsureLoaded(a_self)) {
                return;
            }
            std::optional<PendingSave> pendingSave;
            {
                const std::scoped_lock lock{ Lock() };
                auto*                  mod = FindLoadedLocked(a_self);
                if (mod && mod->settings.Set(a_id, a_value)) {
                    pendingSave = PendingSave{ mod->folder, mod->settings.UserIni(), NextSaveRevLocked(mod->folder) };
                    if (const auto it = g_byName.find(Lower(mod->folder)); it != g_byName.end()) {
                        it->second.Set(a_id, std::move(a_value));
                    }
                }
            }
            if (pendingSave) {
                SaveFolderText(*pendingSave);
            }
        }

        std::int32_t GetModSettingInt(Quest* a_self, std::string a_id) { return Setting<std::int32_t>(a_self, a_id, 0); }
        bool         GetModSettingBool(Quest* a_self, std::string a_id) { return Setting<bool>(a_self, a_id, false); }
        float        GetModSettingFloat(Quest* a_self, std::string a_id) { return Setting<float>(a_self, a_id, 0.0f); }
        std::string  GetModSettingString(Quest* a_self, std::string a_id) { return Setting<std::string>(a_self, a_id, std::string{}); }
        void         SetModSettingInt(Quest* a_self, std::string a_id, std::int32_t a_value) { SetSetting(a_self, a_id, std::to_string(a_value)); }
        void         SetModSettingBool(Quest* a_self, std::string a_id, bool a_value) { SetSetting(a_self, a_id, a_value ? "1" : "0"); }
        void         SetModSettingFloat(Quest* a_self, std::string a_id, float a_value) { SetSetting(a_self, a_id, Helper::Settings::FromFloat(a_value)); }
        void         SetModSettingString(Quest* a_self, std::string a_id, std::string a_value) { SetSetting(a_self, a_id, std::move(a_value)); }

        void SetMenuOptions(Quest* a_self, std::string a_id, std::vector<std::string> a_options, std::vector<std::string>)
        {
            if (!EnsureLoaded(a_self)) {
                return;
            }
            const std::scoped_lock lock{ Lock() };
            if (auto* mod = FindLoadedLocked(a_self)) {
                mod->menus[Lower(a_id)] = std::move(a_options);
            }
        }

        void RefreshMenu(Quest* a_self)
        {
            if (a_self) {
                ResetPage(a_self->GetFormID());
            }
        }

        // ---- Global MCM script natives (data/Source/Scripts/MCM.psc) ----

        struct GlobalTarget
        {
            Helper::Settings* settings = nullptr;
            std::string       folder;
            RE::FormID        form = 0;
        };

        // Resolves a mod name passed to MCM.GetModSetting*/SetModSetting* to its settings store and real folder name.
        // Lock held. Safe to call from Papyrus tasklet threads: relies on PreindexHelpers() and loose std::ifstream
        // only, never calling RE::BSResourceNiBinaryStream or scanning directories off the game thread.
        GlobalTarget GlobalSettings(const std::string& a_modName)
        {
            const auto  key = Lower(a_modName);
            std::string folder;
            bool        knownFolder = false;
            if (const auto it = g_folders.find(key); it != g_folders.end()) {
                folder = it->second;
                knownFolder = true;
            }
            for (auto& [formId, mod] : g_mods) {
                if (!mod.loaded) {
                    continue;
                }
                if (Lower(mod.folder) == key || (!folder.empty() && Lower(mod.folder) == Lower(folder)) ||
                    Lower(StringOf(mod.config, "modName")) == key || Lower(StringOf(mod.config, "displayName")) == key) {
                    if (!knownFolder || folder != mod.folder) {
                        g_folders[key] = mod.folder;
                    }
                    return { &mod.settings, mod.folder, formId };
                }
            }
            if (!knownFolder) {
                if (PlainName(a_modName)) {
                    folder = a_modName;
                }
                // Cache fallback and negative lookups so subsequent Papyrus calls never repeat scans.
                g_folders[key] = folder;
            }
            if (folder.empty() || !PlainName(folder)) {
                return {};
            }
            const auto folderKey = Lower(folder);
            auto [it, inserted] = g_byName.try_emplace(folderKey);
            if (inserted) {
                if (const auto def = g_preindexedDefaults.find(folderKey); def != g_preindexedDefaults.end()) {
                    it->second.LoadDefaults(def->second);
                } else {
                    it->second.LoadDefaults(ReadLoose(std::filesystem::path{ "Data/MCM/Config" } / folder / "settings.ini").value_or(""));
                }
                it->second.LoadUser(ReadLoose(std::filesystem::path{ "Data/MCM/Settings" } / (folder + ".ini")).value_or(""));
            }
            return { &it->second, folder, 0 };
        }

        template <class T>
        T GlobalSetting(const std::string& a_modName, const std::string& a_id, T a_none)
        {
            const std::scoped_lock lock{ Lock() };
            const auto             target = GlobalSettings(a_modName);
            if (!target.settings) {
                return a_none;
            }
            const auto value = target.settings->Get(a_id);
            if (!value) {
                return a_none;
            }
            if constexpr (std::is_same_v<T, bool>) {
                return Helper::Settings::AsBool(*value);
            } else if constexpr (std::is_same_v<T, std::int32_t>) {
                return Helper::Settings::AsInt(*value);
            } else if constexpr (std::is_same_v<T, float>) {
                return Helper::Settings::AsFloat(*value);
            } else {
                return *value;
            }
        }

        void SetGlobalSetting(const std::string& a_modName, const std::string& a_id, std::string a_value)
        {
            RE::VMHandle               notifyHandle = 0;
            std::optional<PendingSave> pendingSave;
            {
                const std::scoped_lock lock{ Lock() };
                const auto             target = GlobalSettings(a_modName);
                if (!target.settings || target.folder.empty()) {
                    return;
                }
                if (target.settings->Set(a_id, a_value)) {
                    pendingSave = PendingSave{ target.folder, target.settings->UserIni(), NextSaveRevLocked(target.folder) };
                    // Keep standalone cache in sync if this mod also has a registered quest entry.
                    const auto folderKey = Lower(target.folder);
                    if (const auto it = g_byName.find(folderKey); it != g_byName.end() && &it->second != target.settings) {
                        it->second.Set(a_id, a_value);
                    }
                    if (target.form) {
                        if (const auto* entry = Find(target.form)) {
                            notifyHandle = entry->handle;
                        }
                    }
                }
            }
            if (pendingSave) {
                SaveFolderText(*pendingSave);
            }
            if (notifyHandle) {
                CallMethod(notifyHandle, kClass, "OnSettingChange", RE::MakeFunctionArguments(std::string{ a_id }));
            }
        }

        bool         GlobalIsInstalled(RE::StaticFunctionTag*) { return true; }
        std::int32_t GlobalGetVersionCode(RE::StaticFunctionTag*) { return 14; }
        bool         GlobalGetBool(RE::StaticFunctionTag*, std::string a_mod, std::string a_id) { return GlobalSetting<bool>(a_mod, a_id, false); }
        std::int32_t GlobalGetInt(RE::StaticFunctionTag*, std::string a_mod, std::string a_id) { return GlobalSetting<std::int32_t>(a_mod, a_id, 0); }
        float        GlobalGetFloat(RE::StaticFunctionTag*, std::string a_mod, std::string a_id) { return GlobalSetting<float>(a_mod, a_id, 0.0f); }
        std::string  GlobalGetString(RE::StaticFunctionTag*, std::string a_mod, std::string a_id) { return GlobalSetting<std::string>(a_mod, a_id, std::string{}); }
        void         GlobalSetBool(RE::StaticFunctionTag*, std::string a_mod, std::string a_id, bool a_v) { SetGlobalSetting(a_mod, a_id, a_v ? "1" : "0"); }
        void         GlobalSetInt(RE::StaticFunctionTag*, std::string a_mod, std::string a_id, std::int32_t a_v) { SetGlobalSetting(a_mod, a_id, std::to_string(a_v)); }
        void         GlobalSetFloat(RE::StaticFunctionTag*, std::string a_mod, std::string a_id, float a_v) { SetGlobalSetting(a_mod, a_id, Helper::Settings::FromFloat(a_v)); }
        void         GlobalSetString(RE::StaticFunctionTag*, std::string a_mod, std::string a_id, std::string a_v) { SetGlobalSetting(a_mod, a_id, std::move(a_v)); }
    }

    namespace Detail
    {
        bool IsHelperMenu(const RE::BSTSmartPointer<RE::BSScript::Object>& a_object)
        {
            for (const auto* type = a_object ? a_object->GetTypeInfo() : nullptr; type; type = type->GetParent()) {
                if (_stricmp(type->GetName(), kClass) == 0) {
                    return true;
                }
            }
            return false;
        }

        std::optional<std::string> LoadHelper(RE::TESQuest* a_quest, const RE::BSTSmartPointer<RE::BSScript::Object>& a_object)
        {
            if (!IsHelperMenu(a_object) || !a_quest) {
                return std::nullopt;
            }
            {
                const std::scoped_lock lock{ Lock() };
                if (const auto it = g_mods.find(a_quest->GetFormID()); it != g_mods.end() && it->second.loaded) {
                    SetProperties(it->second, a_object);
                    return Helper::DisplayNameOf(it->second.config, it->second.folder);
                }
            }
            if (Load(a_quest, a_object)) {
                const std::scoped_lock lock{ Lock() };
                if (const auto* mod = FindLoadedLocked(a_quest)) {
                    return Helper::DisplayNameOf(mod->config, mod->folder);
                }
            }
            return std::nullopt;
        }

        bool IsHelperForm(RE::FormID a_form)
        {
            const std::scoped_lock lock{ Lock() };
            const auto             it = g_mods.find(a_form);
            return it != g_mods.end() && it->second.loaded;
        }

        bool IsHelperNonRecordable(RE::FormID a_form, int a_place)
        {
            if (a_place < 0 || a_place >= kPlaces) {
                return false;
            }
            const std::scoped_lock lock{ Lock() };
            const auto             it = g_mods.find(a_form);
            if (it == g_mods.end() || !it->second.loaded) {
                return false;
            }
            const auto* control = ControlAt(it->second, a_place);
            if (!control) {
                return false;
            }
            const auto type = Lower(StringOf(*control, "type"));
            return (type == "text" && control->contains("action")) || (type == "keymap" && !control->contains("valueOptions"));
        }

        void PreindexHelpers()
        {
            if (g_preindexed.exchange(true)) {
                return;
            }
            std::map<std::string, std::string>              folders;
            std::vector<std::pair<std::string, std::string>> aliases;
            std::map<std::string, std::string>              defaults;
            std::map<std::string, Helper::Settings>         byName;

            const auto indexFolder = [&](const std::string& a_name, const std::filesystem::path& a_userPath) {
                if (!PlainName(a_name)) {
                    return;
                }
                const auto folderKey = Lower(a_name);
                if (defaults.contains(folderKey)) {
                    return;
                }
                folders[folderKey] = a_name;
                if (auto json = ParseConfig(a_name)) {
                    if (const auto modName = StringOf(*json, "modName"); !modName.empty()) {
                        aliases.emplace_back(Lower(modName), a_name);
                    }
                    if (const auto displayName = StringOf(*json, "displayName"); !displayName.empty()) {
                        aliases.emplace_back(Lower(displayName), a_name);
                    }
                }
                const auto defText = ReadGameFile(std::format("MCM\\Config\\{}\\settings.ini", a_name)).value_or("");
                const auto userText = ReadLoose(a_userPath).value_or("");
                Helper::Settings settings;
                settings.LoadDefaults(defText);
                settings.LoadUser(userText);
                defaults.emplace(folderKey, defText);
                byName.emplace(folderKey, std::move(settings));
            };

            std::error_code error;
            for (std::filesystem::directory_iterator it{ "Data/MCM/Config", error }, end; !error && it != end; it.increment(error)) {
                std::error_code entryError;
                if (!it->is_directory(entryError) || entryError) {
                    continue;
                }
                const auto        u8 = it->path().filename().u8string();
                const std::string name(reinterpret_cast<const char*>(u8.data()), u8.size());
                indexFolder(name, std::filesystem::path{ "Data/MCM/Settings" } / (name + ".ini"));
            }

            error.clear();
            for (std::filesystem::directory_iterator it{ "Data/MCM/Settings", error }, end; !error && it != end; it.increment(error)) {
                std::error_code entryError;
                if (!it->is_regular_file(entryError) || entryError) {
                    continue;
                }
                const auto        extU8 = it->path().extension().u8string();
                const std::string ext(reinterpret_cast<const char*>(extU8.data()), extU8.size());
                if (Lower(ext) != ".ini") {
                    continue;
                }
                const auto        stemU8 = it->path().stem().u8string();
                const std::string name(reinterpret_cast<const char*>(stemU8.data()), stemU8.size());
                indexFolder(name, it->path());
            }

            for (auto& [alias, folder] : aliases) {
                folders.try_emplace(std::move(alias), std::move(folder));
            }

            const std::size_t count = defaults.size();
            {
                const std::scoped_lock lock{ Lock() };
                for (const auto& [k, v] : folders) {
                    g_preindexedFolders.try_emplace(k, v);
                    g_folders.try_emplace(k, v);
                }
                for (auto& [k, v] : defaults) {
                    g_preindexedDefaults.try_emplace(k, std::move(v));
                }
                for (auto& [k, v] : byName) {
                    g_byName.try_emplace(k, std::move(v));
                }
            }
            SKSE::log::info("[mcm] pre-indexed {} MCM Helper config folder(s)", count);
        }

        void ForgetHelpers()
        {
            const std::scoped_lock lock{ Lock() };
            g_mods.clear();
            g_byName.clear();
            g_folders = g_preindexedFolders;
            g_warnedMissing.clear();
            g_warnedBadName.clear();
        }
    }

    bool RegisterHelperNatives(RE::BSScript::IVirtualMachine* a_vm)
    {
        if (!a_vm) {
            return false;
        }
        const auto bind = [&](std::string_view a_name, auto a_function) { a_vm->RegisterFunction(a_name, kClass, a_function); };
        bind("LoadConfig", LoadConfig);
        bind("OnPageReset", OnPageReset);
        bind("OnOptionHighlight", OnOptionHighlight);
        bind("OnOptionSelect", OnOptionSelect);
        bind("OnOptionDefault", OnOptionDefault);
        bind("OnOptionSliderOpen", OnOptionSliderOpen);
        bind("OnOptionSliderAccept", OnOptionSliderAccept);
        bind("OnOptionMenuOpen", OnOptionMenuOpen);
        bind("OnOptionMenuAccept", OnOptionMenuAccept);
        bind("OnOptionColorOpen", OnOptionColorOpen);
        bind("OnOptionColorAccept", OnOptionColorAccept);
        bind("OnOptionKeyMapChange", OnOptionKeyMapChange);
        bind("OnOptionInputOpen", OnOptionInputOpen);
        bind("OnOptionInputAccept", OnOptionInputAccept);
        bind("GetCustomControl", GetCustomControl);
        bind("GetModSettingInt", GetModSettingInt);
        bind("GetModSettingBool", GetModSettingBool);
        bind("GetModSettingFloat", GetModSettingFloat);
        bind("GetModSettingString", GetModSettingString);
        bind("SetModSettingInt", SetModSettingInt);
        bind("SetModSettingBool", SetModSettingBool);
        bind("SetModSettingFloat", SetModSettingFloat);
        bind("SetModSettingString", SetModSettingString);
        bind("SetMenuOptions", SetMenuOptions);
        bind("RefreshMenu", RefreshMenu);

        const auto bindGlobal = [&](std::string_view a_name, auto a_function) { a_vm->RegisterFunction(a_name, "MCM", a_function, true); };
        bindGlobal("IsInstalled", GlobalIsInstalled);
        bindGlobal("GetVersionCode", GlobalGetVersionCode);
        bindGlobal("GetModSettingBool", GlobalGetBool);
        bindGlobal("GetModSettingInt", GlobalGetInt);
        bindGlobal("GetModSettingFloat", GlobalGetFloat);
        bindGlobal("GetModSettingString", GlobalGetString);
        bindGlobal("SetModSettingBool", GlobalSetBool);
        bindGlobal("SetModSettingInt", GlobalSetInt);
        bindGlobal("SetModSettingFloat", GlobalSetFloat);
        bindGlobal("SetModSettingString", GlobalSetString);
        SKSE::log::info("[mcm] MCM and MCM_ConfigBase native functions are bound: Lodestar reads MCM Helper's menus");
        return true;
    }
}
