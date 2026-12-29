#include "surfaces/mcm/Internal.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <deque>
#include <format>
#include <fstream>
#include <limits>
#include <map>
#include <set>

#include "core/Frame.h"
#include "surfaces/mcm/Memory.h"

// The MCM memory's game side (docs/design/03-mcm-replacement.md, "MCM memory"; the pure part is Memory.h): the
// profiles on disk, what the menu tells it the player changed, and putting settings back.
//
// Lock ordering invariant: Detail::Lock() -> g_exclusionsLock.
// g_exclusionsLock is ALWAYS a leaf lock and must never acquire Detail::Lock().
//
// Putting back runs each mod's own script as the menu would, with no one looking: OpenConfig, SetPage for each
// page that holds a remembered option, then for each option what the player did (SelectOption for a toggle, and
// for a text until it shows the value; the dialog's Request...DialogData and then its Set... for a slider, menu,
// colour or input; RemapKey for a key), the page built again (SetPage) and the option read to see that it took,
// and CloseConfig. Each call waits for the one before it to return. While the mod is not shown, Lodestar's
// SKI_ConfigBase answers yes to the mod's questions and builds a page again at once (ForcePageReset), as it did for
// MCM Recorder. A mod that does not answer for 15 seconds is given up.
namespace Lodestar::Mcm::Detail
{
    bool WriteAtomicFile(const std::filesystem::path& a_path, std::string_view a_bytes)
    {
        std::error_code error;
        if (const auto parent = a_path.parent_path(); !parent.empty()) {
            std::filesystem::create_directories(parent, error);
        }
        const auto temp = std::filesystem::path{ a_path }.concat(L".tmp");
        {
            std::ofstream file{ temp, std::ios::binary | std::ios::trunc };
            if (!file) {
                return false;
            }
            if (!a_bytes.empty()) {
                file.write(a_bytes.data(), static_cast<std::streamsize>(a_bytes.size()));
            }
            file.flush();
            const bool ok = !file.fail();
            file.close();
            if (!ok || file.fail()) {
                std::filesystem::remove(temp, error);
                return false;
            }
        }
        constexpr std::array<DWORD, 5> kBackoffMs{ 10, 20, 40, 80, 160 };
        DWORD                          lastError = ERROR_SUCCESS;
        for (int attempt = 0; attempt < 5; ++attempt) {
            if (::MoveFileExW(temp.c_str(), a_path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                return true;
            }
            lastError = ::GetLastError();
            if (lastError != ERROR_ACCESS_DENIED && lastError != ERROR_SHARING_VIOLATION && lastError != ERROR_LOCK_VIOLATION) {
                break;
            }
            if (attempt < 4) {
                ::Sleep(kBackoffMs[static_cast<std::size_t>(attempt)]);
            }
        }
        std::filesystem::remove(temp, error);
        const auto  u8 = a_path.u8string();
        std::string pathText{ u8.begin(), u8.end() };
        SKSE::log::error("[mcm] memory: could not replace {} (Win32 error {})", pathText, lastError);
        return false;
    }

    namespace
    {
        using Clock = std::chrono::steady_clock;
        using Memory::Setting;

        constexpr auto kClass = "SKI_ConfigBase";
        constexpr auto kDefault = "Default";
        constexpr auto kNoPage = "\x01";
        constexpr int  kMaxClicks = 12;
        constexpr int  kMaxPasses = 5;
        constexpr auto kStuck = std::chrono::seconds{ 15 };
        constexpr auto kQuiet = std::chrono::seconds{ 10 };   // a new game: no menu registered for this long
        constexpr auto kSettle = std::chrono::seconds{ 20 };  // and the game started at least this long ago
        // A save's menus register again within two seconds of its load (75 of them in 1.5 s, 2026-11-26).
        constexpr auto kQuietLoad = std::chrono::seconds{ 3 };
        constexpr auto kSettleLoad = std::chrono::seconds{ 5 };
        constexpr auto kWindow = std::chrono::minutes{ 10 };  // menus registering later

        std::string TranslateSV(std::string_view a_text)
        {
            if (a_text.find('$') == std::string_view::npos) {
                return std::string{ a_text };
            }
            return Translated(std::string{ a_text });
        }

        std::optional<int> ParseInt(std::string_view a_text)
        {
            if (a_text.empty()) {
                return std::nullopt;
            }
            int         value = 0;
            const auto* end = a_text.data() + a_text.size();
            const auto  res = std::from_chars(a_text.data(), end, value);
            if (res.ec != std::errc{} || res.ptr != end) {
                return std::nullopt;
            }
            return value;
        }

        std::optional<std::size_t> ParseSize(std::string_view a_text)
        {
            if (a_text.empty()) {
                return std::nullopt;
            }
            std::size_t value = 0;
            const auto* end = a_text.data() + a_text.size();
            const auto  res = std::from_chars(a_text.data(), end, value);
            if (res.ec != std::errc{} || res.ptr != end) {
                return std::nullopt;
            }
            return value;
        }

        // ---- The profiles ----

        std::filesystem::path Folder()
        {
            wchar_t exe[MAX_PATH]{};
            ::GetModuleFileNameW(nullptr, exe, MAX_PATH);
            return std::filesystem::path(exe).parent_path() / L"Data" / L"SKSE" / L"Plugins" / L"Lodestar" / L"MCM Memory";
        }

        std::filesystem::path FileOf(const std::string& a_profile)
        {
            return Folder() / std::filesystem::path{ std::u8string{ a_profile.begin(), a_profile.end() } }.concat(L".json");
        }

        std::optional<Json> ReadJson(const std::filesystem::path& a_path)
        {
            std::ifstream file{ a_path, std::ios::binary };
            if (!file) {
                return std::nullopt;
            }
            auto json = Json::parse(file, nullptr, false);
            return json.is_discarded() ? std::nullopt : std::optional<Json>{ std::move(json) };
        }

        bool WriteJson(const std::filesystem::path& a_path, const Json& a_json)
        {
            // A mod's text need not be UTF-8 (Windows-1252 labels): replaced, never thrown on.
            return WriteAtomicFile(a_path, a_json.dump(1, '\t', false, Json::error_handler_t::replace));
        }

        std::filesystem::path DefaultExclusionsFile()
        {
            return Folder() / L"default-exclusions.ini";
        }

        std::filesystem::path UserExclusionsFile()
        {
            return Folder() / L"exclusions.ini";
        }

        std::optional<std::string> ReadText(const std::filesystem::path& a_path)
        {
            std::ifstream file{ a_path, std::ios::binary };
            if (!file) {
                return std::nullopt;
            }
            return std::string{ std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
        }

        bool WriteText(const std::filesystem::path& a_path, std::string_view a_text)
        {
            return WriteAtomicFile(a_path, a_text);
        }

        bool                             g_loaded = false;
        std::string                      g_active = kDefault;
        Memory::Profile                  g_profile;
        std::mutex                       g_exclusionsLock;  // Leaf lock: Detail::Lock() -> g_exclusionsLock
        Memory::Exclusions               g_exclusions;
        std::atomic<Memory::AutoRestore> g_autoRestore{ Memory::AutoRestore::kBoth };

        Memory::ExclusionKind ExclusionKindOf(std::string_view a_name, std::string_view a_file)
        {
            const std::scoped_lock lock{ g_exclusionsLock };
            return g_exclusions.KindOf(a_name, a_file);
        }

        bool IsExcluded(std::string_view a_name, std::string_view a_file)
        {
            return ExclusionKindOf(a_name, a_file) != Memory::ExclusionKind::kNone;
        }

        void SaveExclusions()
        {
            std::string ini;
            {
                const std::scoped_lock lock{ g_exclusionsLock };
                ini = g_exclusions.FormatUserIni();
            }
            if (!WriteText(UserExclusionsFile(), ini)) {
                SKSE::log::error("[mcm] memory: exclusions.ini could not be written");
            }
        }

        void Load()
        {
            if (g_loaded) {
                return;
            }
            g_loaded = true;
            if (const auto json = ReadJson(Folder() / L"memory.json"); json && json->is_object()) {
                if (const auto it = json->find("active"); it != json->end() && it->is_string()) {
                    const auto active = it->get<std::string>();
                    if (Memory::ValidProfileName(active)) {
                        g_active = active;
                    }
                }
            }
            g_profile = Memory::Profile::FromJson(ReadJson(FileOf(g_active)).value_or(Json{}));

            bool        writeStarter = false;
            std::size_t defaultCount = 0;
            std::size_t userExcludeCount = 0;
            std::size_t userIncludeCount = 0;
            {
                const std::scoped_lock lock{ g_exclusionsLock };
                if (const auto defaults = ReadText(DefaultExclusionsFile())) {
                    g_exclusions.LoadDefaults(*defaults);
                }
                if (const auto user = ReadText(UserExclusionsFile())) {
                    g_exclusions.LoadUser(*user);
                } else {
                    writeStarter = true;
                }
                defaultCount = g_exclusions.DefaultCount();
                userExcludeCount = g_exclusions.UserExcludeCount();
                userIncludeCount = g_exclusions.UserIncludeCount();
            }
            if (writeStarter) {
                SaveExclusions();
            }
            SKSE::log::info("[mcm] memory: profile \"{}\", {} settings of {} mods; exclusions: {} default, {} user excluded, {} user included", g_active,
                g_profile.Count(), g_profile.Mods().size(), defaultCount, userExcludeCount, userIncludeCount);
        }

        void SaveProfile()
        {
            if (!WriteJson(FileOf(g_active), g_profile.ToJson())) {
                SKSE::log::error("[mcm] memory: profile \"{}\" could not be written", g_active);
            }
        }

        void SaveActive()
        {
            WriteJson(Folder() / L"memory.json", Json{ { "active", g_active } });
        }

        std::vector<std::string> Profiles()
        {
            std::vector<std::string> names{ kDefault };
            std::error_code          error;
            for (const auto& file : std::filesystem::directory_iterator{ Folder(), error }) {
                if (file.path().extension() != L".json" || file.path().stem() == L"memory") {
                    continue;
                }
                const auto  u8 = file.path().stem().u8string();
                std::string name{ u8.begin(), u8.end() };
                if (Memory::ValidProfileName(name) && std::ranges::find(names, name) == names.end()) {
                    names.push_back(std::move(name));
                }
            }
            if (std::ranges::find(names, g_active) == names.end()) {
                names.push_back(g_active);
            }
            std::ranges::sort(names);
            return names;
        }

        // ---- Putting back ----

        struct Job
        {
            RE::FormID               form = 0;
            RE::VMHandle             handle = 0;
            std::string              name;
            std::string              file;
            std::vector<std::string> pages;
            std::vector<Setting>     settings;
        };

        struct DeferredItem
        {
            Setting         setting;
            std::string     why;
            Memory::Outcome outcome = Memory::Outcome::kUnavailable;
        };

        struct Run
        {
            std::deque<Job>           jobs;
            Job                       job;
            bool                      busy = false;  // a job is open
            std::size_t               at = 0;        // the setting being put back
            std::vector<DeferredItem> deferred;      // unavailable/disabled at current pass: retried at pass boundary
            int                       pass = 0;
            int                       passChanged = 0;
            bool                      needPagesRefresh = false;
            bool                      pageMatchedTranslated = false;
            bool                      profileDirty = false;
            std::string               page;            // the page built last, "\x01" for none
            int                       pageIndex = -1;  // its index among the mod's pages, -1 for the opening page
            int                       clicks = 0;      // what was done to the setting: then it is read again
            std::string               firstText;
            std::string               prevText;
            int                       menuTargetIndex = -1;
            std::string               menuTargetText;
            std::string               menuBeforeText;
            bool                      menuBeforeNotInOptions = false;
            std::uint32_t             menuPreResets = 0;
            float                     sliderTarget = 0.0f;
            float                     sliderInterval = 0.0f;
            int                       total = 0;
            int                       done = 0;
            int                       restored = 0;  // as remembered now
            int                       changed = 0;   // of those, the ones that were not before
            int                       unavailable = 0;
            int                       failed = 0;
            bool                      automatic = false;  // after a new game or a load, not asked for
        };

        Run g_run;

        // The settings the last restore of each mod could not put back, and why: the page lists them
        // (memorySettings). Until the game quits, the mod is restored again, or the setting is forgotten or changed.
        // Game thread.
        struct Failure
        {
            std::string     name;
            std::string     file;
            Setting         setting;
            std::string     why;
            Memory::Outcome outcome = Memory::Outcome::kFailed;
        };
        std::vector<Failure> g_failures;

        struct RestoredKey
        {
            std::string name;
            std::string file;
            Setting     setting;
        };
        std::vector<RestoredKey> g_restored;

        bool FailureOfMod(const Failure& a_failure, std::string_view a_name, std::string_view a_file)
        {
            return a_failure.name == a_name && (a_failure.file.empty() || a_file.empty() || a_failure.file == a_file);
        }

        // The mod's failures, or only the one of this setting.
        void DropFailures(std::string_view a_name, std::string_view a_file, const Setting* a_only = nullptr)
        {
            std::erase_if(g_failures, [&](const Failure& f) { return FailureOfMod(f, a_name, a_file) && (!a_only || f.setting.SameOption(*a_only)); });
        }

        const Failure* FailureOf(std::string_view a_name, std::string_view a_file, const Setting& a_setting)
        {
            const auto it = std::ranges::find_if(g_failures, [&](const Failure& f) { return FailureOfMod(f, a_name, a_file) && f.setting.SameOption(a_setting); });
            return it != g_failures.end() ? &*it : nullptr;
        }

        bool RestoredOfMod(const RestoredKey& a_key, std::string_view a_name, std::string_view a_file)
        {
            return a_key.name == a_name && (a_key.file.empty() || a_file.empty() || a_key.file == a_file);
        }

        void DropRestored(std::string_view a_name, std::string_view a_file, const Setting* a_only = nullptr)
        {
            std::erase_if(g_restored, [&](const RestoredKey& r) { return RestoredOfMod(r, a_name, a_file) && (!a_only || r.setting.SameOption(*a_only)); });
        }

        bool IsRestored(std::string_view a_name, std::string_view a_file, const Setting& a_setting)
        {
            return std::ranges::any_of(g_restored, [&](const RestoredKey& r) { return RestoredOfMod(r, a_name, a_file) && r.setting.SameOption(a_setting); });
        }

        void MarkRestored(std::string_view a_name, std::string_view a_file, const Setting& a_setting)
        {
            DropFailures(a_name, a_file, &a_setting);
            if (!IsRestored(a_name, a_file, a_setting)) {
                g_restored.push_back({ std::string{ a_name }, std::string{ a_file }, a_setting });
            }
        }

        std::atomic_bool           g_restoring{ false };
        std::optional<Json>        g_last;
        std::atomic<std::uint64_t> g_generation{ 0 };  // a call's answer from before a job was given up is dropped
        std::atomic<std::uint64_t> g_sessionGen{ 0 };  // bumped on GameLoading/NewGame to drop stale Changed() tasks
        std::atomic<std::uint64_t> g_stepGen{ 0 };     // generation that armed g_stepAt, so a stale timeout never aborts a newer restore
        std::atomic<std::int64_t>  g_stepAt{ 0 };      // when the last call went out, for the watchdog

        // The restore after a new game or a load.
        std::atomic_bool          g_auto{ false };
        std::atomic<std::int64_t> g_autoAt{ 0 };
        std::atomic<std::int64_t> g_registeredAt{ 0 };
        std::atomic_bool          g_autoLoad{ false };  // after a load, not a new game: the shorter wait
        std::set<RE::FormID>      g_autoDone;           // game thread
        std::atomic_bool          g_watching{ false };

        std::int64_t Now() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }

        // VM thread only.
        std::optional<std::vector<std::string>> ReadPagesFromVM(RE::VMHandle a_handle)
        {
            const auto object = ObjectOf(a_handle, kClass);
            if (!object) {
                return std::nullopt;
            }
            std::vector<std::string> pages;
            if (const auto* list = object->GetProperty("Pages"); list && list->IsArray()) {
                if (const auto array = list->GetArray()) {
                    pages.reserve(array->size());
                    for (std::uint32_t i = 0; i < array->size(); ++i) {
                        const auto& page = (*array)[i];
                        pages.emplace_back(page.IsString() ? std::string{ page.GetString() } : std::string{});
                    }
                }
            }
            return pages;
        }

        int FindPageIndex(const std::vector<std::string>& a_pages, std::string_view a_wanted, bool* a_matchedTranslated = nullptr)
        {
            if (a_matchedTranslated) {
                *a_matchedTranslated = false;
            }
            if (a_wanted.empty()) {
                return -1;
            }
            for (std::size_t i = 0; i < a_pages.size(); ++i) {
                if (Memory::SamePage(a_pages[i], a_wanted)) {
                    return static_cast<int>(i);
                }
            }
            const bool anyKey = a_wanted.find('$') != std::string_view::npos ||
                                std::ranges::any_of(a_pages, [](const std::string& p) { return p.find('$') != std::string_view::npos; });
            if (anyKey) {
                const auto wantedTr = TranslateSV(a_wanted);
                for (std::size_t i = 0; i < a_pages.size(); ++i) {
                    if (Memory::SamePage(TranslateSV(a_pages[i]), wantedTr)) {
                        if (a_matchedTranslated) {
                            *a_matchedTranslated = true;
                        }
                        return static_cast<int>(i);
                    }
                }
            }
            return -1;
        }

        bool OnBuiltPage(std::string_view a_settingPage)
        {
            if (g_run.page == kNoPage) {
                return false;
            }
            if (Memory::SamePage(a_settingPage, g_run.page)) {
                return true;
            }
            if (a_settingPage.empty() || g_run.page.empty()) {
                return false;
            }
            if (g_run.pageMatchedTranslated &&
                (a_settingPage.find('$') != std::string_view::npos || g_run.page.find('$') != std::string_view::npos)) {
                return Memory::SamePage(TranslateSV(a_settingPage), TranslateSV(g_run.page));
            }
            return false;
        }

        int ControlPriority(Type a_type)
        {
            switch (a_type) {
            case Type::kToggle:
                return 0;
            case Type::kMenu:
                return 1;
            case Type::kText:
                return 2;
            case Type::kSlider:
            case Type::kColor:
            case Type::kInput:
            case Type::kKeyMap:
            default:
                return 3;
            }
        }

        void PrepareJobSettings(Job& a_job)
        {
            if (a_job.settings.empty()) {
                return;
            }
            // Coalesce "" duplicates superseded by pages[0] (never mutates g_profile on disk).
            std::vector<Setting> kept;
            kept.reserve(a_job.settings.size());
            const bool hasNamedFirstPage = !a_job.pages.empty() && !a_job.pages[0].empty();
            for (const auto& setting : a_job.settings) {
                if (hasNamedFirstPage && setting.page.empty()) {
                    const bool dupOnFirst = std::ranges::any_of(a_job.settings, [&](const Setting& a_other) {
                        return Memory::SamePage(a_other.page, a_job.pages[0]) && setting.SameOptionIgnoringPage(a_other);
                    });
                    if (dupOnFirst) {
                        continue;
                    }
                }
                kept.push_back(setting);
            }

            // Group by page ("" first if present, then first-seen order).
            std::vector<std::string> pageOrder;
            if (std::ranges::any_of(kept, [](const Setting& s) { return s.page.empty(); })) {
                pageOrder.emplace_back();
            }
            for (const auto& setting : kept) {
                const bool seen = std::ranges::any_of(pageOrder, [&](const std::string& p) { return Memory::SamePage(p, setting.page); });
                if (!seen) {
                    pageOrder.push_back(setting.page);
                }
            }

            std::vector<bool>    taken(kept.size(), false);
            std::vector<Setting> ordered;
            ordered.reserve(kept.size());
            for (const auto& pageName : pageOrder) {
                std::vector<Setting> group;
                for (std::size_t i = 0; i < kept.size(); ++i) {
                    if (!taken[i] && Memory::SamePage(pageName, kept[i].page)) {
                        taken[i] = true;
                        group.push_back(std::move(kept[i]));
                    }
                }
                std::stable_sort(group.begin(), group.end(), [](const Setting& a_left, const Setting& a_right) {
                    return ControlPriority(a_left.type) < ControlPriority(a_right.type);
                });
                for (auto& setting : group) {
                    ordered.push_back(std::move(setting));
                }
            }
            a_job.settings = std::move(ordered);
        }

        void Step();
        void NextSetting();
        void NextJob();
        void CloseJob();
        void FailRest(std::string_view a_why);
        void Done(bool a_ok, std::string_view a_why = {}, Memory::Outcome a_outcome = Memory::Outcome::kUnknown);

        // Calls the job's script; Step runs on the game thread once it has returned.
        void Ask(const char* a_function, RE::BSScript::IFunctionArguments* a_args, std::function<void()> a_then = {})
        {
            const auto generation = g_generation.load();
            g_stepGen = generation;
            g_stepAt = Now();
            const bool sent = CallMethod(g_run.job.handle, kClass, a_function, a_args, [generation, then = std::move(a_then)](const RE::BSScript::Variable&) {
                SKSE::GetTaskInterface()->AddTask([generation, then] {
                    if (generation == g_generation && g_restoring) {
                        then ? then() : Step();
                    }
                });
            });
            if (!sent) {
                SKSE::log::warn("[mcm] memory: {} of {} could not be called", a_function, g_run.job.name);
                SKSE::GetTaskInterface()->AddTask([generation] {
                    if (generation != g_generation || !g_restoring) {
                        return;
                    }
                    if (!g_run.busy) {  // CloseConfig: the next mod
                        NextJob();
                        return;
                    }
                    FailRest("the mod's script could not be called");
                    CloseJob();
                });
            }
        }

        void LogNotRestored(const Setting& a_setting, Memory::Outcome a_outcome, std::string_view a_why)
        {
            const auto  section = TranslateSV(Memory::StripMarkup(a_setting.section));
            const auto  page = a_setting.page.empty() ? std::string{ "opening page" } : a_setting.page;
            const auto* kind = a_outcome == Memory::Outcome::kUnavailable ? "unavailable" : "failed";
            if (!section.empty()) {
                SKSE::log::warn("[mcm] memory: {}: \"{}\" ({} / {}) not put back [{}]: {}", g_run.job.name, a_setting.label, page, section, kind, a_why);
            } else {
                SKSE::log::warn("[mcm] memory: {}: \"{}\" ({}) not put back [{}]: {}", g_run.job.name, a_setting.label, page, kind, a_why);
            }
        }

        // A setting of the job under way was not put back.
        void Failed(const Setting& a_setting, Memory::Outcome a_outcome, std::string a_why)
        {
            if (a_outcome == Memory::Outcome::kUnavailable) {
                ++g_run.unavailable;
            } else {
                ++g_run.failed;
            }
            DropRestored(g_run.job.name, g_run.job.file, &a_setting);
            DropFailures(g_run.job.name, g_run.job.file, &a_setting);
            g_failures.push_back({ g_run.job.name, g_run.job.file, a_setting, std::move(a_why), a_outcome });
        }

        // The job's settings not put back yet are counted as failed.
        void FailRest(std::string_view a_why)
        {
            for (auto i = g_run.at; i < g_run.job.settings.size(); ++i) {
                Failed(g_run.job.settings[i], Memory::Outcome::kFailed, std::string{ a_why });
            }
            for (const auto& item : g_run.deferred) {
                Failed(item.setting, Memory::Outcome::kFailed, std::string{ a_why });
            }
            g_run.deferred.clear();
            g_run.at = g_run.job.settings.size();
        }

        void Tell()
        {
            SendMemory();
        }

        const Setting& Current()
        {
            return g_run.job.settings[g_run.at];
        }

        bool CanDefer()
        {
            return g_run.clicks == 0 && (g_run.pass + 1) < kMaxPasses;
        }

        void Defer(const Setting& a_setting, std::string a_why, Memory::Outcome a_outcome = Memory::Outcome::kUnavailable)
        {
            g_run.deferred.push_back({ a_setting, std::move(a_why), a_outcome });
            ++g_run.at;
            NextSetting();
        }

        std::optional<Option> OptionNow(int* a_place = nullptr)
        {
            const std::scoped_lock lock{ Lock() };
            const auto&            page = PageOf(g_run.job.form);
            const int              place = Memory::Find(page, Current(), !g_run.pageMatchedTranslated);
            if (a_place) {
                *a_place = place;
            }
            const auto* option = place >= 0 ? page.At(place) : nullptr;
            return option ? std::optional<Option>{ *option } : std::nullopt;
        }

        void Finish()
        {
            const bool dirty = g_run.profileDirty;
            g_restoring = false;
            if (dirty) {
                SaveProfile();
            }
            g_last = Json{
                { "restored", g_run.restored },
                { "failed", g_run.failed },
                { "unavailable", g_run.unavailable },
                { "mods", g_run.total }
            };
            SKSE::log::info("[mcm] memory: {} settings as remembered ({} changed), {} unavailable, {} failed, over {} mods",
                g_run.restored, g_run.changed, g_run.unavailable, g_run.failed, g_run.total);
            // After a load nothing is said when every setting was as remembered already (or only unavailable).
            if (!g_run.automatic || g_run.changed || g_run.failed) {
                RE::SendHUDMessage::ShowHUDMessage(std::format("MCM memory: {} settings put back{}", g_run.changed,
                    g_run.failed ? std::format(", {} failed (the Mod Configuration menu shows which)", g_run.failed) : std::string{}).c_str());
            }
            g_run = {};
            Tell();
        }

        void NextJob()
        {
            if (g_run.jobs.empty()) {
                Finish();
                return;
            }
            g_run.job = std::move(g_run.jobs.front());
            g_run.jobs.pop_front();
            g_run.busy = true;
            g_run.at = 0;
            g_run.deferred.clear();
            g_run.pass = 0;
            g_run.passChanged = 0;
            g_run.needPagesRefresh = false;
            g_run.pageMatchedTranslated = false;
            g_run.page = kNoPage;
            g_run.pageIndex = -1;
            g_run.clicks = 0;
            g_run.firstText.clear();
            g_run.prevText.clear();
            g_run.menuTargetIndex = -1;
            g_run.menuTargetText.clear();
            g_run.menuBeforeText.clear();
            g_run.menuBeforeNotInOptions = false;
            g_run.menuPreResets = 0;
            g_run.sliderTarget = 0.0f;
            g_run.sliderInterval = 0.0f;
            Tell();
            SKSE::log::info("[mcm] memory: restoring {} ({} settings)", g_run.job.name, g_run.job.settings.size());
            const auto generation = g_generation.load();
            const auto form = g_run.job.form;
            const auto handle = g_run.job.handle;
            g_stepGen = generation;
            g_stepAt = Now();
            const bool sent = CallMethod(handle, kClass, "OpenConfig", RE::MakeFunctionArguments(),
                [generation, form, handle](const RE::BSScript::Variable&) {
                    // Re-read Pages on the VM thread after OpenConfig (matching Mcm.cpp::SendConfig) so dynamic-page
                    // MCMs restore cleanly.
                    auto refreshed = ReadPagesFromVM(handle);
                    if (refreshed) {
                        const std::scoped_lock lock{ Lock() };
                        if (generation == g_generation.load() && g_restoring) {
                            if (auto* entry = Find(form)) {
                                entry->pages = *refreshed;
                            }
                        }
                    }
                    SKSE::GetTaskInterface()->AddTask([generation, refreshed = std::move(refreshed)]() mutable {
                        if (generation == g_generation.load() && g_restoring) {
                            if (refreshed) {
                                g_run.job.pages = std::move(*refreshed);
                            }
                            PrepareJobSettings(g_run.job);
                            NextSetting();
                        }
                    });
                });
            if (!sent) {
                SKSE::log::warn("[mcm] memory: OpenConfig of {} could not be called", g_run.job.name);
                SKSE::GetTaskInterface()->AddTask([generation] {
                    if (generation != g_generation || !g_restoring) {
                        return;
                    }
                    FailRest("the mod's script could not be called");
                    CloseJob();
                });
            }
        }

        void CloseJob()
        {
            g_run.busy = false;
            ++g_run.done;
            Ask("CloseConfig", RE::MakeFunctionArguments(), [] { NextJob(); });
        }

        // The setting at g_run.at is put back, from its page.
        void NextSetting()
        {
            g_run.clicks = 0;
            g_run.firstText.clear();
            g_run.prevText.clear();
            g_run.menuTargetIndex = -1;
            g_run.menuTargetText.clear();
            g_run.menuBeforeText.clear();
            g_run.menuBeforeNotInOptions = false;
            g_run.menuPreResets = 0;
            g_run.sliderTarget = 0.0f;
            g_run.sliderInterval = 0.0f;

            if (g_run.at >= g_run.job.settings.size()) {
                if (g_run.deferred.empty() || g_run.passChanged == 0 || (g_run.pass + 1) >= kMaxPasses) {
                    auto remaining = std::move(g_run.deferred);
                    g_run.deferred.clear();
                    for (const auto& item : remaining) {
                        LogNotRestored(item.setting, item.outcome, item.why);
                        Failed(item.setting, item.outcome, item.why);
                    }
                    CloseJob();
                    return;
                }
                g_run.job.settings.clear();
                g_run.job.settings.reserve(g_run.deferred.size());
                for (auto& item : g_run.deferred) {
                    g_run.job.settings.push_back(std::move(item.setting));
                }
                g_run.deferred.clear();
                g_run.at = 0;
                ++g_run.pass;
                g_run.passChanged = 0;

                if (g_run.needPagesRefresh) {
                    g_run.needPagesRefresh = false;
                    const auto generation = g_generation.load();
                    const auto form = g_run.job.form;
                    const auto handle = g_run.job.handle;
                    g_stepGen = generation;
                    g_stepAt = Now();
                    const bool sent = CallMethod(handle, kClass, "GetStateOptionIndex", RE::MakeFunctionArguments(std::string{}),
                        [generation, form, handle](const RE::BSScript::Variable&) {
                            auto refreshed = ReadPagesFromVM(handle);
                            if (refreshed) {
                                const std::scoped_lock lock{ Lock() };
                                if (generation == g_generation.load() && g_restoring) {
                                    if (auto* entry = Find(form)) {
                                        entry->pages = *refreshed;
                                    }
                                }
                            }
                            SKSE::GetTaskInterface()->AddTask([generation, refreshed = std::move(refreshed)]() mutable {
                                if (generation != g_generation.load() || !g_restoring) {
                                    return;
                                }
                                if (refreshed) {
                                    g_run.job.pages = std::move(*refreshed);
                                    if (g_run.page != kNoPage && !g_run.page.empty()) {
                                        g_run.pageIndex = FindPageIndex(g_run.job.pages, g_run.page, &g_run.pageMatchedTranslated);
                                        if (g_run.pageIndex < 0) {
                                            g_run.page = kNoPage;
                                            g_run.pageMatchedTranslated = false;
                                        }
                                    }
                                }
                                NextSetting();
                            });
                        });
                    if (!sent) {
                        SKSE::GetTaskInterface()->AddTask([generation] {
                            if (generation == g_generation.load() && g_restoring) {
                                NextSetting();
                            }
                        });
                    }
                    return;
                }
            }

            const auto& setting = Current();
            if (!OnBuiltPage(setting.page)) {
                bool matchedTranslated = false;
                int  pageIndex = -1;
                if (!setting.page.empty()) {
                    pageIndex = FindPageIndex(g_run.job.pages, setting.page, &matchedTranslated);
                    if (pageIndex < 0) {
                        g_run.needPagesRefresh = true;
                        const auto why = std::format("the mod has no page \"{}\" now", setting.page);
                        if (CanDefer()) {
                            Defer(setting, why, Memory::Outcome::kUnavailable);
                        } else {
                            Done(false, why, Memory::Outcome::kUnavailable);
                        }
                        return;
                    }
                }
                g_run.pageMatchedTranslated = matchedTranslated;
                g_run.page = setting.page.empty() ? std::string{} : g_run.job.pages[static_cast<std::size_t>(pageIndex)];
                g_run.pageIndex = pageIndex;
                Ask("SetPage", RE::MakeFunctionArguments(std::string{ g_run.page }, static_cast<std::int32_t>(g_run.pageIndex)), [] { Step(); });
                return;
            }
            Step();
        }

        // The setting is done: as remembered, or not and why.
        void Done(bool a_ok, std::string_view a_why, Memory::Outcome a_outcome)
        {
            if (a_ok) {
                ++g_run.restored;
                if (g_run.clicks > 0) {
                    ++g_run.changed;
                    ++g_run.passChanged;
                }
                MarkRestored(g_run.job.name, g_run.job.file, Current());
            } else {
                const auto& setting = Current();
                const auto  outcome = a_outcome != Memory::Outcome::kUnknown ? a_outcome : Memory::ClassifyFailure(a_why);
                LogNotRestored(setting, outcome, a_why);
                Failed(setting, outcome, std::string{ a_why });
            }
            ++g_run.at;
            NextSetting();
        }

        // What was done to the setting has returned: its page is built again from the mod's values, as a mod may
        // show its new value only then (ForcePageReset), and Step reads the option again.
        void Rebuild()
        {
            Ask("SetPage", RE::MakeFunctionArguments(std::string{ g_run.page }, static_cast<std::int32_t>(g_run.pageIndex)));
        }

        // Puts back the current setting on the page built, or sees that it is back.
        void Step()
        {
            if (!g_run.busy) {
                return;
            }
            if (g_run.at >= g_run.job.settings.size()) {
                NextSetting();
                return;
            }
            const auto& setting = Current();
            int         place = -1;
            const auto  option = OptionNow(&place);
            if (!option) {
                if (CanDefer()) {
                    Defer(setting, "the option is not on its page", Memory::Outcome::kUnavailable);
                } else {
                    Done(false, "the option is not on its page", Memory::Outcome::kUnavailable);
                }
                return;
            }
            if (Detail::IsHelperNonRecordable(g_run.job.form, place)) {
                Done(false, "the mod manages this control separately", Memory::Outcome::kUnavailable);
                return;
            }

            if (g_run.clicks > 0) {
                bool matched = false;
                if (setting.type == Type::kMenu) {
                    matched = Memory::AsRemembered(*option, setting, TranslateSV) ||
                              (!g_run.menuTargetText.empty() && Memory::StringsMatch(option->strValue, g_run.menuTargetText, TranslateSV)) ||
                              (setting.text.empty() && g_run.menuTargetText.empty() && g_run.menuTargetIndex >= 0 && option->strValue.empty());
                    if (matched) {
                        Setting copy = setting;
                        if (Memory::BackfillMenuText(copy, g_run.menuTargetIndex, g_run.menuTargetText, option->strValue)) {
                            if (g_profile.UpdateIfPresent(g_run.job.name, g_run.job.file, copy)) {
                                g_run.profileDirty = true;
                            }
                        }
                    }
                } else if (setting.type == Type::kSlider) {
                    matched = Memory::SliderValuesMatch(option->numValue, g_run.sliderTarget, g_run.sliderInterval);
                } else {
                    matched = Memory::AsRemembered(*option, setting, TranslateSV);
                }
                if (matched) {
                    Done(true);
                    return;
                }
                // Stateless filter-selector menu: placeholder was not one of the menu options, the mod rebuilt
                // via ForcePageReset, and the page reverted to the same placeholder text.
                if (setting.type == Type::kMenu && g_run.menuBeforeNotInOptions &&
                    Detail::PageSeqOf(g_run.job.form).resets != g_run.menuPreResets &&
                    Memory::StringsMatch(option->strValue, g_run.menuBeforeText, TranslateSV)) {
                    Done(false, "this menu does not display a saved value", Memory::Outcome::kUnavailable);
                    return;
                }
                // It was done and the page built again, and it still does not show the value: a text goes on until
                // it shows the value, cycles back, stalls, or stops; anything else did not take.
                if (setting.type != Type::kText || g_run.clicks >= kMaxClicks ||
                    Memory::StringsMatch(option->strValue, g_run.firstText, TranslateSV) ||
                    Memory::StringsMatch(option->strValue, g_run.prevText, TranslateSV)) {
                    Done(false, "the mod did not take the value", Memory::Outcome::kFailed);
                    return;
                }
            } else {
                if (Memory::AsRemembered(*option, setting, TranslateSV)) {
                    Done(true);
                    return;
                }
            }

            const bool isDisabledOrHidden = (option->flags & (Flag::kDisabled | Flag::kHidden)) != 0;
            const bool inspectDisabledEmptyMenu = isDisabledOrHidden && setting.type == Type::kMenu && setting.text.empty();
            if (isDisabledOrHidden && !inspectDisabledEmptyMenu) {
                const auto* why = (option->flags & Flag::kDisabled) ? "the option is disabled" : "the option is hidden";
                if (CanDefer()) {
                    Defer(setting, why, Memory::Outcome::kUnavailable);
                } else {
                    Done(false, why, Memory::Outcome::kUnavailable);
                }
                return;
            }

            const auto at = static_cast<std::int32_t>(place);
            switch (setting.type) {
            case Type::kToggle:
            case Type::kText:
                if (g_run.clicks == 0) {
                    g_run.firstText = option->strValue;
                }
                g_run.prevText = option->strValue;
                ++g_run.clicks;
                Ask("SelectOption", RE::MakeFunctionArguments(std::int32_t{ at }), [] { Rebuild(); });
                break;
            case Type::kSlider:
                Ask("RequestSliderDialogData", RE::MakeFunctionArguments(std::int32_t{ at }), [] {
                    float target = Current().number;
                    float interval = 0.0f;
                    {
                        const std::scoped_lock lock{ Lock() };
                        const auto&            d = PageOf(g_run.job.form).Dialog();
                        interval = d.sliderInterval;
                        target = Memory::NormalizeSliderValue(Current().number, d.sliderMin, d.sliderMax, d.sliderInterval);
                    }
                    g_run.sliderTarget = target;
                    g_run.sliderInterval = interval;
                    ++g_run.clicks;
                    Ask("SetSliderValue", RE::MakeFunctionArguments(static_cast<float>(target)), [] { Rebuild(); });
                });
                break;
            case Type::kMenu:
                Ask("RequestMenuDialogData", RE::MakeFunctionArguments(std::int32_t{ at }), [isDisabledOrHidden] {
                    std::vector<std::string> options;
                    int                      menuStart = -1;
                    Option                   optionBefore{};
                    bool                     hasOptionBefore = false;
                    {
                        const std::scoped_lock lock{ Lock() };
                        const auto&            page = PageOf(g_run.job.form);
                        const auto&            dialog = page.Dialog();
                        options = dialog.menuOptions;
                        menuStart = dialog.menuStart;
                        const int p = Memory::Find(page, Current(), !g_run.pageMatchedTranslated);
                        if (const auto* opt = p >= 0 ? page.At(p) : nullptr) {
                            optionBefore = *opt;
                            hasOptionBefore = true;
                        }
                    }
                    const auto& settingNow = Current();
                    const int   index = Memory::ResolveMenuIndex(options, settingNow, TranslateSV);
                    if (index < 0 || static_cast<std::size_t>(index) >= options.size()) {
                        if (CanDefer()) {
                            Defer(settingNow, "the menu does not have that choice", Memory::Outcome::kUnavailable);
                        } else {
                            Done(false, "the menu does not have that choice", Memory::Outcome::kUnavailable);
                        }
                        return;
                    }
                    const std::string targetText = options[static_cast<std::size_t>(index)];
                    if (!targetText.empty() && menuStart == index && hasOptionBefore &&
                        Memory::StringsMatch(optionBefore.strValue, targetText, TranslateSV)) {
                        Setting copy = settingNow;
                        if (Memory::BackfillMenuText(copy, index, targetText, optionBefore.strValue)) {
                            if (g_profile.UpdateIfPresent(g_run.job.name, g_run.job.file, copy)) {
                                g_run.profileDirty = true;
                            }
                        }
                        Done(true);
                        return;
                    }
                    const bool nowDisabledOrHidden = isDisabledOrHidden ||
                                                     (hasOptionBefore && (optionBefore.flags & (Flag::kDisabled | Flag::kHidden)) != 0);
                    if (nowDisabledOrHidden) {
                        const bool  isDis = hasOptionBefore ? ((optionBefore.flags & Flag::kDisabled) != 0) : true;
                        const auto* why = isDis ? "the option is disabled" : "the option is hidden";
                        if (CanDefer()) {
                            Defer(settingNow, why, Memory::Outcome::kUnavailable);
                        } else {
                            Done(false, why, Memory::Outcome::kUnavailable);
                        }
                        return;
                    }
                    const bool beforeInOptions = hasOptionBefore && !optionBefore.strValue.empty() &&
                                                 std::ranges::any_of(options, [&](const std::string& o) {
                                                     return Memory::StringsMatch(optionBefore.strValue, o, TranslateSV);
                                                 });
                    const auto preResets = Detail::PageSeqOf(g_run.job.form).resets;
                    g_run.menuBeforeText = hasOptionBefore ? optionBefore.strValue : std::string{};
                    g_run.menuBeforeNotInOptions = hasOptionBefore && !optionBefore.strValue.empty() && !beforeInOptions;
                    g_run.menuPreResets = preResets;
                    g_run.menuTargetIndex = index;
                    g_run.menuTargetText = targetText;
                    ++g_run.clicks;
                    Ask("SetMenuIndex", RE::MakeFunctionArguments(std::int32_t{ index }), [preResets] {
                        if (Detail::PageSeqOf(g_run.job.form).resets == preResets) {
                            if (const auto nowOpt = OptionNow()) {
                                const auto& curSetting = Current();
                                const bool  matchedInPlace =
                                    Memory::AsRemembered(*nowOpt, curSetting, TranslateSV) ||
                                    (!g_run.menuTargetText.empty() && Memory::StringsMatch(nowOpt->strValue, g_run.menuTargetText, TranslateSV));
                                if (matchedInPlace) {
                                    Setting copy = curSetting;
                                    if (Memory::BackfillMenuText(copy, g_run.menuTargetIndex, g_run.menuTargetText, nowOpt->strValue)) {
                                        if (g_profile.UpdateIfPresent(g_run.job.name, g_run.job.file, copy)) {
                                            g_run.profileDirty = true;
                                        }
                                    }
                                    Done(true);
                                    return;
                                }
                            }
                        }
                        Rebuild();
                    });
                });
                break;
            case Type::kColor:
                ++g_run.clicks;
                Ask("RequestColorDialogData", RE::MakeFunctionArguments(std::int32_t{ at }), [] {
                    const auto color = static_cast<std::int32_t>(Memory::MaskColor(Current().number));
                    Ask("SetColorValue", RE::MakeFunctionArguments(std::int32_t{ color }), [] { Rebuild(); });
                });
                break;
            case Type::kInput:
                ++g_run.clicks;
                Ask("RequestInputDialogData", RE::MakeFunctionArguments(std::int32_t{ at }), [] {
                    Ask("SetInputText", RE::MakeFunctionArguments(std::string{ Current().text }), [] { Rebuild(); });
                });
                break;
            case Type::kKeyMap:
                {
                    const auto key = Memory::SafeRoundInt32(setting.number);
                    if (!key) {
                        Done(false, "it has no value to put back", Memory::Outcome::kFailed);
                        return;
                    }
                    ++g_run.clicks;
                    Ask("RemapKey",
                        RE::MakeFunctionArguments(std::int32_t{ at }, std::int32_t{ *key }, std::string{}, std::string{}),
                        [] { Rebuild(); });
                }
                break;
            default:
                Done(false, "it has no value to put back", Memory::Outcome::kFailed);
                break;
            }
        }

        // Every registered menu the profile holds settings of (skipping excluded mods), or only these.
        std::deque<Job> JobsFor(const std::set<RE::FormID>* a_only)
        {
            std::deque<Job>        jobs;
            const std::scoped_lock lock{ Lock() };
            for (const auto& entry : Entries()) {
                if (!entry.form || !entry.handle || (a_only && !a_only->contains(entry.form))) {
                    continue;
                }
                if (IsExcluded(entry.modName, entry.file)) {
                    continue;
                }
                if (const auto* mod = g_profile.Of(entry.modName, entry.file); mod && !mod->settings.empty()) {
                    jobs.push_back({ entry.form, entry.handle, entry.modName, entry.file, entry.pages, mod->settings });
                }
            }
            return jobs;
        }

        bool Start(std::deque<Job> a_jobs, bool a_automatic = false)
        {
            if (g_restoring || a_jobs.empty()) {
                return false;
            }
            for (const auto& job : a_jobs) {
                for (const auto& setting : job.settings) {
                    DropFailures(job.name, job.file, &setting);
                    DropRestored(job.name, job.file, &setting);
                }
            }
            const auto generation = ++g_generation;
            g_run = {};
            g_run.automatic = a_automatic;
            g_run.total = static_cast<int>(a_jobs.size());
            g_run.jobs = std::move(a_jobs);
            g_stepGen = generation;
            g_stepAt = Now();  // before the watchdog can see a restore under way
            g_restoring = true;
            g_last.reset();
            NextJob();
            return true;
        }

        // Gives up the job that does not answer, if the restore is still on the generation that timed out.
        void GiveUp(std::uint64_t a_expectedGeneration)
        {
            if (!g_restoring || g_generation.load() != a_expectedGeneration) {
                return;
            }
            ++g_generation;
            SKSE::log::warn("[mcm] memory: {} did not answer for {} seconds: given up", g_run.job.name, kStuck.count());
            if (g_run.busy) {
                FailRest("the mod did not answer");
                CallMethod(g_run.job.handle, kClass, "CloseConfig", RE::MakeFunctionArguments());
                g_run.busy = false;
                ++g_run.done;
            }
            NextJob();
        }

        // The registered menus the memory holds settings of and has not put back since the new game or the load:
        // their restore starts. False when there are none, or a restore is under way. Game thread.
        bool StartWaiting(std::string_view a_why)
        {
            if (!g_auto || g_restoring) {
                return false;
            }
            Load();
            std::set<RE::FormID> waiting;
            {
                const std::scoped_lock lock{ Lock() };
                for (const auto& entry : Entries()) {
                    if (entry.form && !g_autoDone.contains(entry.form) && !IsExcluded(entry.modName, entry.file) &&
                        g_profile.Of(entry.modName, entry.file)) {
                        waiting.insert(entry.form);
                    }
                }
            }
            if (waiting.empty()) {
                return false;
            }
            g_autoDone.insert(waiting.begin(), waiting.end());
            SKSE::log::info("[mcm] memory: {}: restoring {} mods", a_why, waiting.size());
            return Start(JobsFor(&waiting), true);
        }

        // Runs on the game thread while Skyrim is alive (automatically pauses on loading screens and never outlives
        // process exit). Watches stuck restores and the post-load / new-game auto-restore window.
        class WatchTick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                if (!g_restoring && !g_auto) {
                    return;
                }
                const auto now = Now();
                if (now - _lastCheck < 250) {
                    return;
                }
                _lastCheck = now;

                if (g_restoring) {
                    auto* ui = RE::UI::GetSingleton();
                    if (ui && (ui->IsMenuOpen(RE::Console::MENU_NAME) ||
                               ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) ||
                               ui->IsMenuOpen(RE::MainMenu::MENU_NAME) ||
                               (g_run.automatic && ui->GameIsPaused() && !MenuUp()))) {
                        g_stepAt = now;
                        return;
                    }
                    const auto stepGen = g_stepGen.load();
                    const auto stepAt = g_stepAt.load();
                    if (now - stepAt > std::chrono::duration_cast<std::chrono::milliseconds>(kStuck).count() && stepGen == g_generation.load()) {
                        g_stepAt = now;
                        GiveUp(stepGen);
                    }
                    return;
                }

                if (!g_auto) {
                    return;
                }
                const auto ms = [](auto a_duration) { return std::chrono::duration_cast<std::chrono::milliseconds>(a_duration).count(); };
                if (now - g_autoAt > ms(kWindow)) {
                    g_auto = false;
                    return;
                }
                const bool load = g_autoLoad;
                if (now - g_autoAt < ms(load ? kSettleLoad : kSettle) || now - g_registeredAt < ms(load ? kQuietLoad : kQuiet)) {
                    return;
                }
                auto* ui = RE::UI::GetSingleton();
                if (!ui || ui->GameIsPaused()) {
                    return;
                }
                StartWaiting("the game has started");
            }

        private:
            std::int64_t _lastCheck = 0;
        };

        WatchTick g_watchTick;
    }

    namespace
    {
        // The page's remembered object for a mod (docs/contracts/mcm.md, "A mod's remembered settings"). Game thread.
        Json Remembered(std::string_view a_id, const Entry& a_entry)
        {
            Json settings = Json::array();
            if (const auto* mod = g_profile.Of(a_entry.modName, a_entry.file)) {
                for (const auto& s : mod->settings) {
                    const auto* failure = FailureOf(a_entry.modName, a_entry.file, s);
                    Json        status = nullptr;
                    if (failure) {
                        status = std::string{ Memory::OutcomeKey(failure->outcome) };
                    } else if (IsRestored(a_entry.modName, a_entry.file, s)) {
                        status = "restored";
                    }
                    const auto keyName = [&]() -> std::string {
                        if (s.type == Type::kKeyMap) {
                            if (const auto key = Memory::SafeRoundInt32(s.number)) {
                                return KeyNameOf(*key);
                            }
                        }
                        return {};
                    }();
                    settings.push_back({
                        { "page", Translated(s.page) },
                        { "section", Translated(s.section) },
                        { "state", s.state },
                        { "label", Translated(s.label) },
                        { "nth", s.nth },
                        { "type", Memory::TypeKey(s.type) },
                        { "number", s.number },
                        { "text", Translated(s.text) },
                        { "key", keyName },
                        { "status", std::move(status) },
                        { "failed", failure ? Json(failure->why) : Json(nullptr) }
                    });
                }
            }
            const int id = ParseInt(a_id).value_or(-1);
            return { { "id", id }, { "settings", std::move(settings) } };
        }
    }

    namespace Recall
    {
        void Start()
        {
            Load();
            if (!g_watching.exchange(true)) {
                Core::Frame::Use(g_watchTick);
            }
        }

        void Stop()
        {
            if (g_watching.exchange(false)) {
                Core::Frame::Unuse(g_watchTick);
            }
        }

        void SetAutoRestore(Memory::AutoRestore a_mode)
        {
            g_autoRestore = a_mode;
            if (a_mode == Memory::AutoRestore::kManual || (a_mode == Memory::AutoRestore::kNewGame && g_autoLoad)) {
                g_auto = false;
            }
            Tell();
        }

        Json State()
        {
            Load();
            Json mods = Json::object();
            Json failed = Json::object();
            Json unavailable = Json::object();
            Json excluded = Json::object();
            {
                const std::scoped_lock lock{ Lock() };
                const auto&            entries = Entries();
                for (std::size_t id = 0; id < entries.size(); ++id) {
                    if (!entries[id].form) {
                        continue;
                    }
                    const auto kind = ExclusionKindOf(entries[id].modName, entries[id].file);
                    if (kind != Memory::ExclusionKind::kNone) {
                        excluded[std::to_string(id)] = kind == Memory::ExclusionKind::kDefault ? "default" : "user";
                    }
                    if (const auto* mod = g_profile.Of(entries[id].modName, entries[id].file); mod && !mod->settings.empty()) {
                        mods[std::to_string(id)] = mod->settings.size();
                        std::size_t failedCount = 0;
                        std::size_t unavailableCount = 0;
                        for (const auto& setting : mod->settings) {
                            if (const auto* f = FailureOf(entries[id].modName, entries[id].file, setting)) {
                                if (f->outcome == Memory::Outcome::kUnavailable) {
                                    ++unavailableCount;
                                } else {
                                    ++failedCount;
                                }
                            }
                        }
                        if (failedCount > 0) {
                            failed[std::to_string(id)] = failedCount;
                        }
                        if (unavailableCount > 0) {
                            unavailable[std::to_string(id)] = unavailableCount;
                        }
                    }
                }
            }
            Json restoring = nullptr;
            if (g_restoring) {
                restoring = { { "done", g_run.done }, { "total", g_run.total }, { "mod", Translated(g_run.job.name) } };
            }
            return {
                { "profile", g_active },
                { "profiles", Profiles() },
                { "settings", g_profile.Count() },
                { "mods", std::move(mods) },
                { "restoring", std::move(restoring) },
                { "last", g_last.value_or(nullptr) },
                { "failed", std::move(failed) },
                { "unavailable", std::move(unavailable) },
                { "excluded", std::move(excluded) },
                { "autoRestore", Memory::AutoRestoreKey(g_autoRestore.load()) }
            };
        }

        bool Restoring() { return g_restoring; }

        std::optional<Setting> OptionAt(RE::FormID a_form, int a_place)
        {
            const std::scoped_lock lock{ Lock() };
            return Memory::SettingAt(PageOf(a_form), a_place);
        }

        // Pending Changed() readers waiting for a ForcePageReset PageBuilt instead of firing a duplicate SetPage.
        // Guarded by Lock().
        std::map<RE::FormID, std::vector<std::function<void()>>> g_pendingRead;

        void Changed(RE::FormID a_form, std::optional<Setting> a_option, ChangeInfo a_info)
        {
            if (!a_option) {
                return;
            }
            const auto            sessionGen = g_sessionGen.load();
            RE::VMHandle          handle = 0;
            std::string           page;
            int                   index = -1;
            bool                  updatedInPlace = false;
            bool                  skipRebuild = a_option->type == Type::kText;
            std::function<void()> read;
            const auto menuIndexChanged = [](const Option& a_opt, const Setting& a_base, const ChangeInfo& a_change) {
                if (a_opt.type != Type::kMenu || !a_change.number) {
                    return false;
                }
                const bool idxDiffers = !std::isfinite(a_base.number) || std::fabs(*a_change.number - a_base.number) > 0.5f;
                if (!idxDiffers) {
                    return false;
                }
                if (a_opt.strValue.empty()) {
                    return true;
                }
                return a_change.textFallback && Memory::StringsMatch(a_opt.strValue, *a_change.textFallback, TranslateSV);
            };
            {
                const std::scoped_lock lock{ Lock() };
                if (a_info.nonRecordable || (!a_info.hasSeq && IsHelperNonRecordable(a_form, a_info.place))) {
                    return;
                }
                const auto* entry = Find(a_form);
                if (!entry || IsExcluded(entry->modName, entry->file)) {
                    return;
                }
                handle = entry->handle;
                if (IsHelperForm(a_form)) {
                    skipRebuild = true;
                }
                const auto seq = PageSeqLocked(a_form);
                const bool waitBuild = a_info.hasSeq && (seq.resets != a_info.preResets) && (seq.builds == a_info.preBuilds);
                const auto& currentPage = PageOf(a_form);
                page = currentPage.Name();
                index = currentPage.Number() - 1;
                if (const int place = Memory::Find(currentPage, *a_option); place >= 0) {
                    if (const auto* now = currentPage.At(place)) {
                        bool same = Memory::AsRemembered(*now, *a_option, TranslateSV);
                        if (same && menuIndexChanged(*now, *a_option, a_info)) {
                            same = false;
                        }
                        updatedInPlace = !same;
                    }
                }
                // Read from the page as it is: the option found again and its value now.
                read = [a_form, option = *a_option, a_info, sessionGen, waitBuild, menuIndexChanged] {
                    if (sessionGen != g_sessionGen.load()) {
                        return;
                    }
                    std::optional<Setting> setting;
                    std::string            name;
                    std::string            file;
                    bool                   unchanged = false;
                    {
                        const std::scoped_lock innerLock{ Lock() };
                        const auto*            innerEntry = Find(a_form);
                        if (!innerEntry) {
                            return;
                        }
                        name = innerEntry->modName;
                        file = innerEntry->file;
                        if (IsExcluded(name, file)) {
                            return;
                        }
                        if (a_info.hasSeq && option.type == Type::kText && PageSeqLocked(a_form).messages != a_info.preMessages) {
                            return;  // action button triggered ShowMessage
                        }
                        const auto& builtPage = PageOf(a_form);
                        int         place = Memory::Find(builtPage, option);
                        if (place < 0 && !waitBuild && a_info.place >= 0 && option.state.empty()) {
                            if (const auto* fallback = builtPage.At(a_info.place);
                                fallback && fallback->added && fallback->type == option.type && fallback->state.empty()) {
                                place = a_info.place;
                            }
                        }
                        if (place >= 0) {
                            if (const auto* current = builtPage.At(place)) {
                                unchanged = Memory::AsRemembered(*current, option, TranslateSV);
                                if (unchanged && menuIndexChanged(*current, option, a_info)) {
                                    unchanged = false;
                                }
                                if (!unchanged) {
                                    setting = Memory::SettingAt(builtPage, place);
                                    if (setting && current->type == Type::kMenu) {
                                        if (a_info.number) {
                                            setting->number = *a_info.number;
                                        }
                                        const int menuIdx = a_info.number
                                                                ? Memory::SafeRoundInt32(*a_info.number).value_or(-1)
                                                                : Memory::SafeRoundInt32(setting->number).value_or(-1);
                                        (void)Memory::BackfillMenuText(*setting, menuIdx, a_info.textFallback.value_or(""), current->strValue);
                                    } else if (setting && a_info.number) {
                                        setting->number = *a_info.number;
                                    }
                                }
                            }
                        }
                    }
                    if (unchanged) {
                        return;  // value did not change (action button, cancelled dialog, or declined keymap conflict)
                    }
                    if (!setting) {
                        SKSE::log::info("[mcm] memory: {}: \"{}\" is not on its page once built again: not remembered", name, option.label);
                        return;
                    }
                    SKSE::GetTaskInterface()->AddTask([sessionGen, name = std::move(name), file = std::move(file), setting = std::move(*setting)]() mutable {
                        if (sessionGen != g_sessionGen.load()) {
                            return;
                        }
                        Load();
                        DropFailures(name, file, &setting);
                        DropRestored(name, file, &setting);
                        g_profile.Remember(name, file, std::move(setting));
                        SaveProfile();
                        Tell();
                    });
                };
                if (waitBuild && !updatedInPlace && Memory::SamePage(page, a_option->page) && Showing(a_form)) {
                    g_pendingRead[a_form].push_back(std::move(read));
                    return;
                }
            }
            if (updatedInPlace || skipRebuild || !Memory::SamePage(page, a_option->page) || !Showing(a_form) ||
                !CallMethod(handle, kClass, "SetPage", RE::MakeFunctionArguments(std::string{ page }, static_cast<std::int32_t>(index)),
                    [read](const RE::BSScript::Variable&) { read(); })) {
                read();
            }
        }

        void OnPageBuilt(RE::FormID a_form)
        {
            std::vector<std::function<void()>> readers;
            {
                const std::scoped_lock lock{ Lock() };
                if (const auto it = g_pendingRead.find(a_form); it != g_pendingRead.end()) {
                    readers = std::move(it->second);
                    g_pendingRead.erase(it);
                }
            }
            for (const auto& read : readers) {
                read();
            }
        }

        void FlushPending(RE::FormID a_form)
        {
            OnPageBuilt(a_form);
        }

        void ClearPending(RE::FormID a_form)
        {
            const std::scoped_lock lock{ Lock() };
            g_pendingRead.erase(a_form);
        }

        void Registered()
        {
            g_registeredAt = Now();
        }

        void MenuOpened()
        {
            if (ShownForm()) {
                return;
            }
            StartWaiting("the menu has opened before the restore");
        }

        void NewGame()
        {
            ++g_sessionGen;
            if (g_restoring) {
                ++g_generation;
                g_restoring = false;
                g_run = {};
                SKSE::log::info("[mcm] memory: a new game started: the restore stops");
            }
            {
                const std::scoped_lock lock{ Lock() };
                g_pendingRead.clear();
            }
            g_failures.clear();
            g_restored.clear();
            g_last.reset();
            g_autoDone.clear();
            g_autoLoad = false;
            if (g_autoRestore.load() == Memory::AutoRestore::kManual) {
                g_auto = false;
                SKSE::log::info("[mcm] memory: auto-restore skipped on new game (manual only)");
                return;
            }
            g_autoAt = Now();
            g_registeredAt = Now();
            g_auto = true;
        }

        // Ends any restore under way on kPreLoadGame without arming the countdown yet (loading screens can take
        // longer than the restore wait window).
        void GameLoading()
        {
            ++g_sessionGen;
            if (g_restoring) {
                ++g_generation;
                g_restoring = false;
                g_run = {};
                SKSE::log::info("[mcm] memory: a save is loading: the restore stops");
            }
            {
                const std::scoped_lock lock{ Lock() };
                g_pendingRead.clear();
            }
            g_failures.clear();
            g_restored.clear();
            g_last.reset();
            g_autoDone.clear();
            g_autoLoad = false;
            g_auto = false;
        }

        // Called on kPostLoadGame: the save gets the memory's settings once its menus have registered again, as a new
        // game does, unless auto-restore is set to new game only or manual.
        void GameLoaded()
        {
            const auto mode = g_autoRestore.load();
            if (mode != Memory::AutoRestore::kBoth) {
                g_autoDone.clear();
                g_autoLoad = false;
                g_auto = false;
                SKSE::log::info("[mcm] memory: auto-restore skipped on save load (mode: {})", Memory::AutoRestoreKey(mode));
                return;
            }
            NewGame();
            g_autoLoad = true;
        }

        bool OnMessage(std::string_view a_what, std::string_view a_rest)
        {
            if (!a_what.starts_with("memory")) {
                return false;
            }
            Load();
            const auto entryOf = [&](std::string_view a_id) -> std::optional<Entry> {
                const auto id = ParseInt(a_id);
                if (!id || *id < 0) {
                    return std::nullopt;
                }
                const std::scoped_lock lock{ Lock() };
                const auto&            entries = Entries();
                return static_cast<std::size_t>(*id) < entries.size() ? std::optional<Entry>{ entries[static_cast<std::size_t>(*id)] } : std::nullopt;
            };
            const auto forgetByOutcome = [&](Memory::Outcome a_target) {
                if (g_restoring) {
                    return;
                }
                const auto matchesTarget = [&](std::string_view a_name, std::string_view a_file, const Setting& a_setting) {
                    const auto* f = FailureOf(a_name, a_file, a_setting);
                    return f && f->outcome == a_target;
                };
                if (a_rest.empty()) {
                    const auto removed = g_profile.ForgetAllMatching([&](const Memory::ModMemory& mod, const Setting& s) {
                        return matchesTarget(mod.name, mod.file, s);
                    });
                    std::erase_if(g_failures, [&](const Failure& f) {
                        if (f.outcome == a_target) {
                            DropRestored(f.name, f.file, &f.setting);
                            return true;
                        }
                        return false;
                    });
                    if (removed > 0) {
                        SaveProfile();
                    }
                } else if (const auto entry = entryOf(a_rest)) {
                    const auto removed = g_profile.ForgetMatching(entry->modName, entry->file, [&](const Setting& s) {
                        return matchesTarget(entry->modName, entry->file, s);
                    });
                    std::erase_if(g_failures, [&](const Failure& f) {
                        if (FailureOfMod(f, entry->modName, entry->file) && f.outcome == a_target) {
                            DropRestored(f.name, f.file, &f.setting);
                            return true;
                        }
                        return false;
                    });
                    if (removed > 0) {
                        SaveProfile();
                    }
                    SendRemembered(Remembered(a_rest, *entry));
                }
            };
            if (a_what == "memoryRestore") {
                if (a_rest.empty()) {
                    Start(JobsFor(nullptr));
                } else if (const auto entry = entryOf(a_rest)) {
                    const std::set<RE::FormID> only{ entry->form };
                    Start(JobsFor(&only));
                }
            } else if (a_what == "memoryRetryFailed") {
                std::set<RE::FormID> only;
                bool                 hasFilter = false;
                if (!a_rest.empty()) {
                    const auto entry = entryOf(a_rest);
                    if (!entry) {
                        Tell();
                        return true;
                    }
                    only.insert(entry->form);
                    hasFilter = true;
                }
                std::deque<Job> jobs;
                {
                    const std::scoped_lock lock{ Lock() };
                    for (const auto& entry : Entries()) {
                        if (!entry.form || !entry.handle || (hasFilter && !only.contains(entry.form))) {
                            continue;
                        }
                        if (IsExcluded(entry.modName, entry.file)) {
                            continue;
                        }
                        const auto* mod = g_profile.Of(entry.modName, entry.file);
                        if (!mod || mod->settings.empty()) {
                            continue;
                        }
                        std::vector<Setting> retry;
                        for (const auto& s : mod->settings) {
                            if (FailureOf(entry.modName, entry.file, s) != nullptr) {
                                retry.push_back(s);
                            }
                        }
                        if (!retry.empty()) {
                            jobs.push_back({ entry.form, entry.handle, entry.modName, entry.file, entry.pages, std::move(retry) });
                        }
                    }
                }
                Start(std::move(jobs));
            } else if (a_what == "memoryForget") {
                if (const auto entry = entryOf(a_rest); entry && !g_restoring && g_profile.Forget(entry->modName, entry->file)) {
                    DropFailures(entry->modName, entry->file);
                    DropRestored(entry->modName, entry->file);
                    SaveProfile();
                }
            } else if (a_what == "memoryForgetUnavailable") {
                forgetByOutcome(Memory::Outcome::kUnavailable);
            } else if (a_what == "memoryForgetFailed") {
                forgetByOutcome(Memory::Outcome::kFailed);
            } else if (a_what == "memorySettings") {
                if (const auto entry = entryOf(a_rest)) {
                    SendRemembered(Remembered(a_rest, *entry));
                }
                return true;
            } else if (a_what == "memoryForgetSetting") {
                const auto bar = a_rest.find('|');
                const auto id = a_rest.substr(0, bar);
                const auto indexOpt = bar != std::string_view::npos ? ParseSize(a_rest.substr(bar + 1)) : std::nullopt;
                if (const auto entry = entryOf(id); entry && indexOpt && !g_restoring) {
                    const auto  index = *indexOpt;
                    const auto* mod = g_profile.Of(entry->modName, entry->file);
                    if (mod && index < mod->settings.size()) {
                        const auto setting = mod->settings[index];
                        if (g_profile.ForgetSetting(entry->modName, entry->file, index)) {
                            DropFailures(entry->modName, entry->file, &setting);
                            DropRestored(entry->modName, entry->file, &setting);
                            SaveProfile();
                        }
                    }
                    SendRemembered(Remembered(id, *entry));
                }
            } else if (a_what == "memoryClear") {
                if (!g_restoring) {
                    g_profile.Clear();
                    g_failures.clear();
                    g_restored.clear();
                    SaveProfile();
                }
            } else if (a_what == "memoryProfile") {
                const std::string name{ a_rest };
                if (Memory::ValidProfileName(name) && !g_restoring && name != g_active) {
                    g_failures.clear();
                    g_restored.clear();
                    g_active = name;
                    g_profile = Memory::Profile::FromJson(ReadJson(FileOf(g_active)).value_or(Json{}));
                    SaveProfile();
                    SaveActive();
                }
            } else if (a_what == "memoryExclude") {
                if (const auto entry = entryOf(a_rest); entry && !g_restoring) {
                    bool changed = false;
                    {
                        const std::scoped_lock lock{ g_exclusionsLock };
                        changed = g_exclusions.Exclude(entry->modName, entry->file);
                    }
                    if (changed) {
                        SaveExclusions();
                    }
                    DropFailures(entry->modName, entry->file);
                    DropRestored(entry->modName, entry->file);
                    SKSE::log::info("[mcm] memory: excluded {} ({})", entry->modName, entry->file);
                }
            } else if (a_what == "memoryInclude") {
                if (const auto entry = entryOf(a_rest); entry && !g_restoring) {
                    bool changed = false;
                    {
                        const std::scoped_lock lock{ g_exclusionsLock };
                        changed = g_exclusions.Include(entry->modName, entry->file);
                    }
                    if (changed) {
                        SaveExclusions();
                    }
                    SKSE::log::info("[mcm] memory: included {} ({})", entry->modName, entry->file);
                }
            } else if (a_what == "memoryDelete") {
                const std::string name{ a_rest };
                if (Memory::ValidProfileName(name) && name != kDefault && !g_restoring) {
                    std::error_code error;
                    std::filesystem::remove(FileOf(name), error);
                    if (name == g_active) {
                        g_failures.clear();
                        g_restored.clear();
                        g_active = kDefault;
                        g_profile = Memory::Profile::FromJson(ReadJson(FileOf(g_active)).value_or(Json{}));
                        SaveActive();
                    }
                }
            }
            Tell();
            return true;
        }
    }
}
