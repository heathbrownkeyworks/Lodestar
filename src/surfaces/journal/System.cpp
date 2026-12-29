#include "surfaces/journal/Tabs.h"

#include "core/Frame.h"
#include "core/Host.h"
#include "core/MovieCalls.h"
#include "core/SettingsFile.h"
#include "surfaces/mcm/Mcm.h"
#include "surfaces/saves/Listing.h"

#include <chrono>

// The Journal's system tab: the tab's own list, saving, loading and quitting through the callbacks the game's
// movie calls, and the way back to the game's own Journal for what the page does not do itself (the mod
// configuration panel the movie hosts, settings, controls and help).
//
// Saves. The game fills a list of the movie's own, a batch at a time, and tells the movie after each batch
// (onSaveLoadBatchComplete); the movie then puts the row for a new save first when the list is to save in. The
// numbers the game takes for a save are rows of that list as the movie leaves it, so the tab has the game fill
// the movie's list, lets the movie do with it what it does, and sends the page that list row for row: a row
// of the page is the row of the movie's list, and its number is what the movie would send. The list itself is
// surfaces/saves/Listing.h, which the main menu has too.
namespace Lodestar::Journal::System
{
    namespace
    {
        // Where the game's movie keeps its Journal, the function of it that opens the mod configuration
        // panel, the tab it is on, the pages of its tabs, and the panel with the list of saves (the names are
        // the vanilla movie's, which the installed replacements keep).
        constexpr const char* kMovieMenu = "_root.QuestJournalFader.Menu_mc";
        constexpr const char* kMovieConfig = "ConfigPanelOpen";
        constexpr const char* kMovieTab = "iCurrentTab";
        constexpr const char* kMovieTabsDisabled = "bTabsDisabled";
        constexpr const char* kMoviePages = "PageArray";
        constexpr const char* kMoviePanel = "_root.QuestJournalFader.Menu_mc.SystemFader.Page_mc.SaveLoadListHolder";

        // The system tab, by the number the game and its movie know it by.
        constexpr double kSystemTab = 2.0;

        // What the game tells the movie on this tab, by the names the game calls (core/MovieCalls.h).
        enum class Told : std::size_t
        {
            kBatch,
            kCharacters,
            kMayLoad,
            kBackOut,
            kLoadCancelled,
            kSaveCancelled,
            kSaved,
            kButtons,
            kPermissions,
            kHide,
            kShow,
            kScreenshot,
        };

        struct Heard
        {
            const char* name;    // the game's
            const char* kept;    // where the movie's own function is kept while Lodestar's has its place
            bool        needed;  // saving and loading cannot be the page's without it
        };

        // In the order of Told.
        constexpr Heard kHeard[] = {
            { "onSaveLoadBatchComplete", "LodestarSystemBatchComplete", true },
            { "onFillCharacterListComplete", "LodestarSystemCharacterList", true },
            { "ConfirmOKToLoad", "LodestarSystemConfirmOKToLoad", true },
            { "BackOutFromLoadGame", "LodestarSystemBackOutFromLoadGame", true },
            { "OnSaveDataEventLoadCANCEL", "LodestarSystemLoadCancel", false },
            { "OnSaveDataEventSaveCANCEL", "LodestarSystemSaveCancel", false },
            { "OnSaveDataEventSaveSUCCESS", "LodestarSystemSaveSuccess", false },
            { "RefreshSystemButtons", "LodestarSystemRefreshButtons", false },
            { "UpdatePermissions", "LodestarSystemUpdatePermissions", false },
            { "HideMenu", "LodestarSystemHideMenu", false },
            { "ShowMenu", "LodestarSystemShowMenu", false },
            { "ScreenshotReady", "LodestarSystemScreenshotReady", false },
        };

        // What the game marks as shut when asked (SetSaveDisabled), in the order the movie hands it the
        // entries of its list.
        enum Shut : std::size_t
        {
            kQuickSave,
            kSave,
            kLoad,
            kSettings,
            kControls,
            kQuit,
            kShutTotal
        };

        // The tab's list of saves in the Journal's movie.
        class SavesMenu final : public Saves::Menu
        {
        public:
            Core::Shadow& Shadow() override { return Journal::Menu(); }
            bool          Panel(RE::GFxValue& a_panel) override;
            void          Say(Core::Json a_message) override;
            void          HandBack(std::string_view a_why) override;
        };

        SavesMenu      g_savesMenu;
        Saves::Listing g_saves{ g_savesMenu, "[journal] system" };

        // What the game last marked as shut, and whether it has for this Journal.
        std::atomic_bool g_shut[kShutTotal]{};
        std::atomic_bool g_marked{ false };

        // A Journal has been built since the tab last looked: what is known of the last one is forgotten.
        std::atomic_bool g_built{ false };

        // Counts the Journals built. Every message to the page has it, so the page can tell a new Journal
        // from the one it was in before it stepped aside.
        std::atomic<std::uint32_t> g_menus{ 0 };

        // The movie's answers to the game are listened to: those saving and loading need, and all of them.
        std::atomic_bool g_needed{ false };
        std::atomic_bool g_all{ false };

        // A SaveGame call has been started and has not yet completed or been cancelled.
        std::atomic_bool g_savePending{ false };

        constexpr std::uint32_t kMagelightHeld = 0x22F;
        constexpr auto          kControlWaitMax = std::chrono::milliseconds(500);
        constexpr auto          kControlPoll = std::chrono::milliseconds(16);
        constexpr auto          kSaveCloseFallback = std::chrono::milliseconds(150);

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // To the page, now. Game thread.
        void Say(Core::Json a_message)
        {
            a_message["menu"] = g_menus.load();
            Tell("system", std::move(a_message));
        }

        // The page asked for what cannot be done: it stops waiting.
        void Refuse(std::string_view a_why)
        {
            SKSE::log::debug("[journal] system: not done: {}", a_why);
            Say({ { "idle", true } });
        }

        void Sound(const char* a_sound)
        {
            const RE::GFxValue sound[]{ RE::GFxValue{ a_sound } };
            Menu().Call("PlaySound", sound);
        }

        bool SavesMenu::Panel(RE::GFxValue& a_panel)
        {
            auto* movie = Movie();
            return movie && movie->GetVariable(&a_panel, kMoviePanel);
        }

        // The movie's Journal when it has the function that opens the mod configuration panel.
        bool FindConfig(RE::GFxValue& a_menu)
        {
            auto*        movie = Movie();
            RE::GFxValue open;
            return movie && movie->GetVariable(&a_menu, kMovieMenu) && a_menu.IsObject() && a_menu.GetMember(kMovieConfig, &open) &&
                   !open.IsUndefined() && !open.IsNull();
        }

        // The game is asked what is shut as the movie asks it, with entries to mark: quick save, save, load,
        // settings, controls, quit, and whether the game asked for the list to be done again (a_refresh). The
        // movie opens Quit again unless the game asked.
        // Asked when the game has the movie ask (Hear), there and then, so the answer is the one the movie
        // gets: asked later, with the page up, the game marks Load as shut when it is not.
        void Mark(bool a_refresh)
        {
            auto* movie = Movie();
            if (!movie) {
                return;
            }
            RE::GFxValue marks[kShutTotal + 1];
            for (std::size_t i = 0; i < kShutTotal; ++i) {
                movie->CreateObject(&marks[i]);
            }
            marks[kShutTotal] = a_refresh;
            Menu().Call("SetSaveDisabled", marks);
            for (std::size_t i = 0; i < kShutTotal; ++i) {
                RE::GFxValue shut;
                g_shut[i] = marks[i].IsObject() && marks[i].GetMember("disabled", &shut) && shut.IsBool() && shut.GetBool();
            }
            g_shut[kQuit] = g_shut[kQuit] && a_refresh;
            g_marked = true;
            SKSE::log::debug("[journal] system: SetSaveDisabled(refresh {}) marks quick save {}, save {}, load {}, settings {}, controls {}, quit {}",
                a_refresh, g_shut[kQuickSave].load(), g_shut[kSave].load(), g_shut[kLoad].load(), g_shut[kSettings].load(), g_shut[kControls].load(),
                g_shut[kQuit].load());
        }

        // Asked by Lodestar (the movie had not asked), the game marks Load as shut from a save's loading until
        // the next save is made, with its list of saves filled (120 of them) or not; the game's own Journal has
        // Load open then. Load is open: the list of saves, when asked for, is the game's.
        void OpenLoad()
        {
            if (g_shut[kLoad].exchange(false)) {
                SKSE::log::debug("[journal] system: Load is open: the game marks it as shut when Lodestar asks, which it is not");
            }
        }

        // The tab's list, with what the game last marked as shut. Each entry is { "id", "disabled", "game" }:
        // "game" for what the game's own Journal does. Game thread.
        Core::Json Entries()
        {
            if (!Movie()) {
                return Core::Json::array();
            }
            if (!g_marked) {
                SKSE::log::warn("[journal] system: the game has not had the movie ask what is shut: asked now, which may mark Load as shut");
                Mark(false);
                OpenLoad();
            }
            const bool   own = g_needed;
            RE::GFxValue menu;
            Core::Json   entries = Core::Json::array();
            entries.push_back({ { "id", "save" }, { "disabled", g_shut[kSave].load() }, { "game", !own } });
            entries.push_back({ { "id", "load" }, { "disabled", g_shut[kLoad].load() }, { "game", !own } });
            entries.push_back({ { "id", "settings" }, { "disabled", g_shut[kSettings].load() }, { "game", !Settings::Own() } });
            entries.push_back({ { "id", "lodestar" }, { "disabled", false }, { "game", false } });
            // Lodestar's own when its SKI_ConfigBase runs the mods' menus; SkyUI's, in the game's movie, otherwise.
            if (Mcm::Own()) {
                entries.push_back({ { "id", "mcm" }, { "disabled", false }, { "game", false } });
            } else if (FindConfig(menu)) {
                entries.push_back({ { "id", "mcm" }, { "disabled", false }, { "game", true } });
            }
            entries.push_back({ { "id", "controls" }, { "disabled", g_shut[kControls].load() }, { "game", !Controls::Own() } });
            entries.push_back({ { "id", "help" }, { "disabled", false }, { "game", !Help::Own() } });
            entries.push_back({ { "id", "about" }, { "disabled", false }, { "game", false } });
            entries.push_back({ { "id", "quit" }, { "disabled", g_shut[kQuit].load() }, { "game", false } });
            SKSE::log::debug("[journal] system: the list: {}", Text(entries));
            return entries;
        }

        // The open Journal is the game's own from here on.
        void GiveBack(std::string_view a_why)
        {
            SKSE::log::debug("[journal] system: the game's own Journal is shown: {}", a_why);
            g_savePending = false;
            g_saves.Reset();
            Shell().GiveBack();
        }

        // The game's own Journal, on its system tab, for what the page does not do itself. The movie is put
        // on the tab as the game puts it on a tab when the Journal opens (RestoreSavedSettings), after the
        // page of the tab it was on has been ended as the movie ends it when the player changes tabs.
        void HandBack(std::string_view a_why)
        {
            auto* movie = Movie();
            if (!movie) {
                return;
            }
            GiveBack(a_why);
            RE::GFxValue menu;
            RE::GFxValue tab;
            RE::GFxValue shut;
            RE::GFxValue pages;
            RE::GFxValue page;
            if (!movie->GetVariable(&menu, kMovieMenu) || !menu.IsObject() || !menu.GetMember(kMovieTab, &tab) || !tab.IsNumber()) {
                SKSE::log::warn("[journal] system: the movie's tab is not where Lodestar looks: the game's Journal stays on the tab it has");
                return;
            }
            if (tab.GetNumber() == kSystemTab) {
                return;
            }
            if (menu.GetMember(kMoviePages, &pages) && pages.IsArray() && tab.GetNumber() >= 0.0 && tab.GetNumber() < pages.GetArraySize() &&
                pages.GetElement(static_cast<std::uint32_t>(tab.GetNumber()), &page) && page.IsObject()) {
                page.Invoke("endPage");
            }
            const bool         disabled = menu.GetMember(kMovieTabsDisabled, &shut) && shut.IsBool() && shut.GetBool();
            const RE::GFxValue to[]{ RE::GFxValue{ kSystemTab }, RE::GFxValue{ disabled } };
            if (!Core::MovieCalls::Invoke(*movie, "RestoreSavedSettings", to)) {
                SKSE::log::warn("[journal] system: the movie has nothing that answers RestoreSavedSettings: the game's Journal stays on the tab it has");
            }
        }

        // The mod configuration panel the game's movie hosts: the Journal goes back to the movie, and the
        // movie opens its panel.
        void Config()
        {
            RE::GFxValue menu;
            if (!FindConfig(menu)) {
                SKSE::log::warn("[journal] system: the movie has no {}.{}: nothing is opened", kMovieMenu, kMovieConfig);
                Say({ { "idle", true } });
                return;
            }
            GiveBack("the movie's mod configuration panel was asked for");
            if (!menu.Invoke(kMovieConfig)) {
                SKSE::log::warn("[journal] system: {}.{} could not be called", kMovieMenu, kMovieConfig);
            }
        }

        void SavesMenu::Say(Core::Json a_message)
        {
            System::Say(std::move(a_message));
        }

        void SavesMenu::HandBack(std::string_view a_why)
        {
            System::HandBack(a_why);
        }

        std::string Values(const RE::GFxFunctionHandler::Params& a_params)
        {
            std::string values;
            for (std::uint32_t i = 0; i < a_params.argCount; ++i) {
                const auto& value = a_params.args[i];
                values += i ? ", " : "";
                values += value.IsBool() ? std::string{ value.GetBool() ? "true" : "false" } :
                          value.IsNumber() ? std::format("{}", value.GetNumber()) :
                          value.IsString() ? std::string{ value.GetString() } :
                                             std::string{ "?" };
            }
            return values;
        }

        // What is known of the Journal before this one is forgotten. Game thread.
        void Fresh()
        {
            if (g_built.exchange(false)) {
                g_savePending = false;
                g_saves.Reset();
                g_marked = false;
                for (auto& shut : g_shut) {
                    shut = false;
                }
            }
        }

        // Closes the Journal and clears the save list once SaveGame has completed (either via
        // OnSaveDataEventSaveSUCCESS or after the post-save fallback tick on PC). Game thread.
        void FinishSave(std::uint32_t a_menuGen)
        {
            if (!g_savePending.exchange(false)) {
                return;
            }
            if (g_menus.load() != a_menuGen) {
                return;
            }
            g_saves.Reset();
            RE::GFxValue close[3];
            close[0] = kSystemTab;
            Quests::Selected(close[1], close[2]);
            Menu().Call("CloseMenu", close);
        }

        // The game called the movie, and the movie's own function has run: the thread the game calls it on.
        void Hear(Told a_what, const RE::GFxFunctionHandler::Params& a_params)
        {
            SKSE::log::debug("[journal] system: the game calls {}({})", kHeard[std::to_underlying(a_what)].name, Values(a_params));
            if (!Menu().Hidden()) {
                return;  // the Journal is the game's own
            }
            Fresh();
            switch (a_what) {
            case Told::kBatch:
                g_saves.OnBatch(a_params);
                break;
            case Told::kCharacters:
                g_saves.OnCharacters();
                break;
            case Told::kMayLoad:
                g_saves.OnMayLoad();
                break;
            case Told::kSaveCancelled:
                g_savePending = false;
                SKSE::GetTaskInterface()->AddTask([] {
                    Shell().TakeKeys();
                    g_saves.OnCancelled();
                });
                break;
            case Told::kBackOut:
            case Told::kLoadCancelled:
                SKSE::GetTaskInterface()->AddTask([] {
                    Shell().TakeKeys();
                    g_saves.OnCancelled();
                });
                break;
            case Told::kButtons:
            case Told::kPermissions:
                Mark(a_what == Told::kButtons);
                SKSE::GetTaskInterface()->AddTask([] {
                    if (Menu().Hidden()) {
                        Say({ { "entries", Entries() } });
                    }
                });
                break;
            case Told::kScreenshot:
                g_saves.OnRead();
                break;
            case Told::kSaved:
                if (g_savePending.load()) {
                    const auto menuGen = g_menus.load();
                    SKSE::GetTaskInterface()->AddTask([menuGen] { FinishSave(menuGen); });
                }
                break;
            case Told::kHide:
            case Told::kShow:
                break;
            }
        }

        // Stands in for the function of the movie that answers one of the game's calls. The movie's own runs
        // first.
        class Tap : public RE::GFxFunctionHandler
        {
        public:
            explicit Tap(Told a_what) :
                _what(a_what)
            {}

            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kHeard[std::to_underlying(_what)].kept, a_params.retVal, a_params.args, a_params.argCount);
                }
                Hear(_what, a_params);
            }

        private:
            Told _what;
        };

        std::array<RE::GPtr<RE::GFxFunctionHandler>, std::size(kHeard)> g_taps;  // made at the first menu built

        // Puts Lodestar's functions where the movie's answer the game. The movie's parts say what answers as
        // they load, which may be after the menu is built: what is not there yet is tried again when the page
        // asks for the tab (a_late), and saving and loading are the game's own Journal's while it is missing.
        void Listen(RE::GFxMovieView& a_movie, bool a_late)
        {
            bool needed = true;
            bool all = true;
            for (std::size_t i = 0; i < std::size(kHeard); ++i) {
                if (!g_taps[i]) {
                    g_taps[i] = RE::make_gptr<Tap>(static_cast<Told>(i));
                }
                if (Core::MovieCalls::Tap(a_movie, kHeard[i].name, kHeard[i].kept, *g_taps[i])) {
                    continue;
                }
                all = false;
                needed = needed && !kHeard[i].needed;
                if (a_late && kHeard[i].needed) {
                    SKSE::log::warn("[journal] system: the movie has nothing that answers {} where Lodestar can listen: saving and loading are left to the game's own Journal",
                        kHeard[i].name);
                } else {
                    SKSE::log::debug("[journal] system: the movie has nothing that answers {} {}", kHeard[i].name, a_late ? "where Lodestar can listen" : "yet");
                }
            }
            g_needed = needed;
            g_all = all;
        }

        std::optional<std::uint32_t> Number(std::string_view a_text)
        {
            std::uint32_t number = 0;
            const auto    read = std::from_chars(a_text.data(), a_text.data() + a_text.size(), number);
            return read.ec == std::errc{} && read.ptr == a_text.data() + a_text.size() ? std::optional{ number } : std::nullopt;
        }

        // "saves|save", "saves|load": the list of saves of the character being played. The game answers by
        // filling the movie's list and telling the movie (Hear). The movie has the game list that character's
        // saves when it is to save (UseCurrentCharacterFilter) and leaves the game's last choice standing
        // when it is to load, which can be every character's: the page starts on this character's both times,
        // and the other characters' saves are a key away ("characters").
        void List(bool a_saving)
        {
            if (!g_needed) {
                HandBack("the movie's answers about saves cannot be listened to");
                return;
            }
            if (g_shut[a_saving ? kSave : kLoad]) {
                Refuse("the game has it shut");
                return;
            }
            const auto list = g_saves.Open(a_saving);
            if (!list) {
                HandBack("the list of saves cannot be asked for");
                return;
            }
            SKSE::log::debug("[journal] system: UseCurrentCharacterFilter(), {}(the movie's list, {})", a_saving ? "SAVE" : "LOAD", (*list)[1].GetNumber());
            Menu().Call("UseCurrentCharacterFilter");
            Menu().Call(a_saving ? "SAVE" : "LOAD", *list);
        }

        struct SaveRequest
        {
            std::uint32_t                         row = 0;
            std::uint32_t                         menuGen = 0;
            std::chrono::steady_clock::time_point deadline{};
        };

        void WaitControlsThenSave(std::uint32_t a_row, std::uint32_t a_menuGen, std::chrono::steady_clock::time_point a_deadline)
        {
            if (!g_savePending.load() || g_menus.load() != a_menuGen || !Menu().Hidden()) {
                g_savePending = false;
                return;
            }
            const auto* api = Core::Host::Api();
            const bool  uiReleased = !api || api->GetUIModeOwner() == 0;
            bool        controlsRestored = true;
            if (auto* controls = RE::ControlMap::GetSingleton()) {
                std::uint32_t enabled = 0;
                std::uint32_t stored = 0;
                controls->GetControlsState(enabled, stored);
                controlsRestored = (enabled & (kMagelightHeld & ~0x3u)) != 0;
            }
            const bool ready = uiReleased && controlsRestored;
            if (!ready && std::chrono::steady_clock::now() < a_deadline) {
                Core::Frame::After(kControlPoll, [a_row, a_menuGen, a_deadline] { WaitControlsThenSave(a_row, a_menuGen, a_deadline); });
                return;
            }
            if (!ready) {
                SKSE::log::debug("[journal] system: proceeding with SaveGame({}) after control-restore wait timeout (uiReleased={}, controlsRestored={})",
                    a_row, uiReleased, controlsRestored);
            }
            if (!g_saves.Save(a_row)) {
                g_savePending = false;
                Shell().TakeKeys();
                return;
            }
            // If the game does not emit OnSaveDataEventSaveSUCCESS on PC (or cancelled synchronously), finish
            // closing the Journal on a deferred frame tick while keeping the list intact if cancelled.
            if (g_savePending.load()) {
                Core::Frame::After(kSaveCloseFallback, [a_menuGen] { FinishSave(a_menuGen); });
            }
        }

        // "save|<row>": the player chose the new save's row, or said yes to saving over another. SaveGame, and
        // the Journal closes, as the movie does it, once the page has given the keyboard back and Magelight has
        // restored ControlMap flags: the game writes its control switches into the save, and Magelight has them
        // off while a page holds the keyboard.
        void Save(std::uint32_t a_row)
        {
            if (g_savePending.exchange(true)) {
                Refuse("a save is already in progress");
                return;
            }
            const auto menuGen = g_menus.load();
            Shell().LendKeys();
            auto*       req = new SaveRequest{ a_row, menuGen, std::chrono::steady_clock::now() + kControlWaitMax };
            const auto* api = Core::Host::Api();
            if (!api || api->PostGameTask(
                            [](void* a_req) {
                                const std::unique_ptr<SaveRequest> request{ static_cast<SaveRequest*>(a_req) };
                                WaitControlsThenSave(request->row, request->menuGen, request->deadline);
                            },
                            req) != MAGELIGHT_API::Result::Ok) {
                delete req;
                g_savePending = false;
                SKSE::log::warn("[journal] system: PostGameTask failed for SaveGame({}): reclaiming keys", a_row);
                Shell().TakeKeys();
                Say({ { "idle", true } });
            }
        }

        // "load|<row>": the player said yes to loading the save the game said may be loaded. LoadGame, as the
        // movie calls it, once the page has given the keyboard back: Magelight gives the game its controls back
        // on a task of its own, and a load started while they are off brings the game up without them. The
        // load is a task after that one.
        void Load(std::uint32_t a_row)
        {
            if (!g_saves.Load(a_row)) {
                return;
            }
            Shell().LendKeys();
            const auto* api = Core::Host::Api();
            if (!api || api->PostGameTask(
                            [](void* a_row) {
                                const RE::GFxValue which[]{ RE::GFxValue{ static_cast<double>(reinterpret_cast<std::uintptr_t>(a_row)) } };
                                const bool         called = Menu().Call("LoadGame", which);
                                SKSE::log::debug("[journal] LoadGame({}){}", reinterpret_cast<std::uintptr_t>(a_row),
                                    called ? "" : ": the Journal had closed");
                                if (!called) {
                                    Shell().TakeKeys();
                                    Say({ { "idle", true } });
                                }
                            },
                            reinterpret_cast<void*>(static_cast<std::uintptr_t>(a_row))) != MAGELIGHT_API::Result::Ok) {
                SKSE::log::warn("[journal] system: PostGameTask failed for LoadGame({}): reclaiming keys", a_row);
                Shell().TakeKeys();
                Say({ { "idle", true } });
            }
        }

        // Takes the game's answer to RequestIsOnPC: is this a PC.
        class OnPC : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                answered = true;
                onPC = a_params.argCount > 0 && a_params.args[0].IsBool() && a_params.args[0].GetBool();
            }

            bool answered = false;
            bool onPC = false;
        };

        RE::GPtr<OnPC> g_onPC;  // made at the first asking

        // "quitlist": the player chose Quit. The game is asked whether this is a PC, as the movie asks it
        // (RequestIsOnPC): on one the movie offers the main menu and the desktop, elsewhere the main menu
        // alone. The page gets { "quit": { "desktop" } }. Lodestar only runs on a PC, so no answer is a yes.
        void QuitList()
        {
            if (g_shut[kQuit]) {
                Refuse("the game has quitting shut");
                return;
            }
            if (!g_onPC) {
                g_onPC = RE::make_gptr<OnPC>();
            }
            g_onPC->answered = false;
            const bool asked = Journal::Ask("RequestIsOnPC", {}, *g_onPC);
            if (!asked || !g_onPC->answered) {
                SKSE::log::warn("[journal] system: the game did not answer RequestIsOnPC: taken as a PC");
            } else {
                SKSE::log::debug("[journal] system: RequestIsOnPC() is answered {}", g_onPC->onPC);
            }
            Say({ { "quit", { { "desktop", !asked || !g_onPC->answered || g_onPC->onPC } } } });
        }

        // "quit|menu", "quit|desktop": the player said yes to it. QuitToMainMenu or QuitToDesktop, as the
        // movie calls them.
        void Quit(bool a_desktop)
        {
            if (g_shut[kQuit]) {
                Refuse("the game has quitting shut");
                return;
            }
            Core::SettingsFile::Flush();
            SKSE::log::debug("[journal] system: {}()", a_desktop ? "QuitToDesktop" : "QuitToMainMenu");
            Sound("UIMenuOK");
            Menu().Call(a_desktop ? "QuitToDesktop" : "QuitToMainMenu");
        }
    }

    // The engine's menu thread, with the menu just built.
    void Built(RE::GFxMovieView& a_movie)
    {
        g_built = true;
        ++g_menus;
        Listen(a_movie, false);
        Settings::Built(a_movie);
        Controls::Built(a_movie);
        Help::Built(a_movie);
    }

    void TellPage(std::string_view a_page, Core::Json a_message)
    {
        Say({ { std::string{ a_page }, std::move(a_message) } });
    }

    void ToGame(std::string_view a_why)
    {
        HandBack(a_why);
    }

    // What the page's part sends, and what it gets ("menu" comes with everything: the count of Journals built):
    //   "open"              the tab has come up: { "hello", "entries", "asked", "mayLoad" }, the last two the
    //                       save the game is being asked about and the one it said may be loaded, or -1
    //   "saves|save|load"   the list of saves to save in or to load from: { "saves" }, a batch at a time
    //   "list"              the whole list again, for a page that was away
    //   "characters"        the characters in place of the saves: { "saves" }
    //   "character|<row>"   that character's saves, or every character's for "character|all": { "saves" }
    //   "detail|<row>"      what the game knows of that save: { "detail": { "row", ... } } once it has read it
    //   "stop"              the page left the list
    //   "save|<row>"        save in that row (the player chose the new save, or said yes to saving over one)
    //   "ask|<row>"         may that save be loaded: { "mayLoad": <row> } when the game says so
    //   "load|<row>"        load it (the player said yes); "noload" when the player said no
    //   "delete|<row>"      delete that save (the player said yes): { "saves" }, the whole list again
    //   "quitlist"          the ways to quit: { "quit": { "desktop" } }
    //   "quit|menu|desktop" quit (the player said yes)
    //   "mcm"               the movie's mod configuration panel, in the game's own Journal
    //   "settings|...", "lodestar|...", "controls|...", "help|..."  for the tab's pages (Tabs.h): { "<page>": ... }
    //                       is theirs
    //   "game"              the game's own Journal, on its system tab
    // { "idle" } tells the page that what it waits for will not come, { "entries" } alone that the game has
    // changed what is shut.
    void OnPage(std::string_view a_message)
    {
        auto* movie = Movie();
        if (!movie) {
            return;
        }
        Fresh();
        SKSE::log::debug("[journal] system: the page asks {}", a_message);
        const auto bar = a_message.find('|');
        const auto what = a_message.substr(0, bar);
        const auto rest = bar == std::string_view::npos ? std::string_view{} : a_message.substr(bar + 1);
        const auto row = Number(rest);
        if (what == "open") {
            if (!g_all) {
                Listen(*movie, true);
            }
            Say({ { "hello", true }, { "entries", Entries() }, { "asked", g_saves.Asked() }, { "mayLoad", g_saves.MayLoad() }, { "version", PLUGIN_VERSION } });
        } else if (what == "saves" && (rest == "save" || rest == "load")) {
            List(rest == "save");
        } else if (what == "list") {
            g_saves.Again();
        } else if (what == "characters") {
            g_saves.Characters();
        } else if (what == "character" && (row || rest == "all")) {
            g_saves.Character(row);
        } else if (what == "detail" && row) {
            g_saves.Detail(*row);
        } else if (what == "stop") {
            g_saves.Stop();
        } else if (what == "save" && row) {
            Save(*row);
        } else if (what == "ask" && row) {
            g_saves.AskLoad(*row);
        } else if (what == "load" && row) {
            Load(*row);
        } else if (what == "delete" && row) {
            g_saves.Delete(*row);
        } else if (what == "noload") {
            g_saves.Forget();
        } else if (what == "quitlist") {
            QuitList();
        } else if (what == "quit" && (rest == "menu" || rest == "desktop")) {
            Quit(rest == "desktop");
        } else if (what == "mcm") {
            if (Mcm::Own()) {
                Mcm::Open();
            } else {
                Config();
            }
        } else if (what == "settings") {
            Settings::OnPage(rest);
        } else if (what == "lodestar") {
            LodestarSettings::OnPage(rest);
        } else if (what == "controls") {
            Controls::OnPage(rest);
        } else if (what == "help") {
            Help::OnPage(rest);
        } else if (what == "game") {
            HandBack("the page asked for it");
        }
    }
}
