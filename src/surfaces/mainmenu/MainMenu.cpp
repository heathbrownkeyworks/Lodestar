#include <filesystem>
#include <fstream>

#include "surfaces/mainmenu/MainMenu.h"

#include "core/Compat.h"
#include "core/Frame.h"
#include "core/GfxJson.h"
#include "core/Host.h"
#include "core/MenuShell.h"
#include "core/MovieCalls.h"
#include "core/SettingsFile.h"
#include "core/Takeover.h"
#include "surfaces/loading/Loading.h"
#include "surfaces/mainmenu/Atmosphere.h"
#include "surfaces/mainmenu/Entries.h"
#include "surfaces/mainmenu/MistRules.h"
#include "surfaces/saves/Listing.h"
#include "surfaces/saves/Saves.h"

// The main menu: the game's entries, continuing, a new game, quitting and the list of saves, through the
// callbacks the game's movie calls.
//
// What is known of the movie is read from the two main menus installed with the game this was built for
// (startmenu.swf of Untarnished UI and of Dear Diary Dark Mode, both the game's own AE movie restyled), and the
// names of the game's calls are in SkyrimSE.exe 1.6.1170 beside each other. None of it has run under Lodestar:
// every step is logged.
//   The game sets the movie up with sendMenuProperties(may quit, has a save, the version, is a console); the
//     movie then fills its list of entries (MainList.entryList: { text, index, disabled }).
//   Continue: the movie calls CONTINUE; the game answers ConfirmContinue(the question); on a yes the movie
//     fades out, calling fadeOutStarted as the fade starts and ContinueLastSavedGame as it ends.
//   New: NEW, ConfirmNewGame, and StartNewGame the same way.
//   Quit: the movie asks by itself, and calls QuitToDesktop on a yes.
//   Load: the movie asks for the characters first (PopulateCharacterList) and for a character's saves when
//     one is chosen; from there on its panel of saves is the Journal's (surfaces/saves/Listing.h). A save is
//     loaded as a game is continued: fadeOutStarted, then LoadGame(the row).
//   Delete: DeleteSave, and DoDeleteSaveUISanityCheck when the list is left empty, which the game answers
//     with OnDeleteSaveUISanityCheck(has a recent save, may load): the movie then shuts Continue and Load.
//
// The page asks the player, so the movie's own questions are not put: while the page has the menu, what the
// game tells the movie about a question or the list of saves is kept from the movie, which stays at its
// entries, where it is when the menu goes back to the game.
namespace Lodestar::MainMenu
{
    namespace
    {
        // The movie's own names (the game's movie's, which the installed replacements keep), on the object
        // that answers sendMenuProperties: its list of entries, the state it is in, and the function its list
        // calls for a chosen entry.
        constexpr const char* kMovieList = "MainList";
        constexpr const char* kMovieState = "strCurrentState";
        constexpr const char* kMoviePress = "onMainButtonPress";

        // How long after fadeOutStarted the game is told what to do. The movie tells it at the end of its
        // fade, which is nine frames of a movie of sixty a second in both installed movies.
        constexpr auto kFade = std::chrono::milliseconds(200);

        // What the game tells the movie, by the names the game calls (core/MovieCalls.h).
        enum class Told : std::size_t
        {
            kProperties,
            kContinue,
            kNew,
            kSanity,
            kBatch,
            kCharacters,
            kMayLoad,
            kScreenshot,
            kLoadCancelled,
        };

        struct Heard
        {
            const char* name;  // the game's
            const char* kept;  // where the movie's own function is kept while Lodestar's has its place
        };

        // In the order of Told.
        constexpr Heard kHeard[] = {
            { "sendMenuProperties", "LodestarMainMenuProperties" },
            { "ConfirmContinue", "LodestarMainMenuConfirmContinue" },
            { "ConfirmNewGame", "LodestarMainMenuConfirmNewGame" },
            { "OnDeleteSaveUISanityCheck", "LodestarMainMenuSanityCheck" },
            { "onSaveLoadBatchComplete", "LodestarMainMenuBatchComplete" },
            { "onFillCharacterListComplete", "LodestarMainMenuCharacterList" },
            { "ConfirmOKToLoad", "LodestarMainMenuConfirmOKToLoad" },
            { "ScreenshotReady", "LodestarMainMenuScreenshotReady" },
            { "OnSaveDataEventLoadCANCEL", "LodestarMainMenuLoadCancel" },
        };

        // What the page asked the game for and the game has yet to agree to.
        enum class Pending
        {
            kNothing,
            kContinue,
            kNew,
        };

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
            bool       Adopt() override;
            void       OnClosed() override;
        };

        Core::Shadow    g_shadow{ RE::MainMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "mainmenu", g_shadow, g_client, Core::MenuShell::Pad::kActions, nullptr, false, true };

        // The list of saves in the main menu's movie.
        class SavesMenu final : public Saves::Menu
        {
        public:
            Core::Shadow& Shadow() override { return g_shadow; }
            bool          Panel(RE::GFxValue& a_panel) override;
            void          Say(Core::Json a_message) override { g_shell.Update(a_message); }
            void          HandBack(std::string_view a_why) override;
        };

        SavesMenu      g_savesMenu;
        Saves::Listing g_saves{ g_savesMenu, "[mainmenu] saves" };

        // A main menu has been built since the surface last looked: what is known of the last one is forgotten.
        std::atomic_bool g_built{ false };

        // A main menu has been built and its page has yet to come up. The first is built before Lodestar starts.
        std::atomic_bool g_fresh{ true };

        // Counts the main menus built, for what is done a moment later to the menu it was asked of.
        std::atomic<std::uint32_t> g_menus{ 0 };

        // The open menu was given to the game, and is the game's own until it is built again.
        std::atomic_bool g_given{ false };
        // A fade-out to load/start a game is in progress: ignore duplicate page requests until a new menu builds.
        std::atomic_bool g_leaving{ false };
        // Theme-matched boot & main-menu snow/atmosphere (replaces vanilla MistMenu fog from boot frame 0 through
        // Main Menu, restoring vanilla mist for in-game Loading Screens). All mistModel NiAVObject culling transitions
        // and native D3D11 draws are owned exclusively by MistPostDisplayThunk on the render thread.
        std::mutex                           g_mistLock;
        MistState                            g_mistState;
        std::atomic_bool                     g_mistSinkActive{ false };
        std::atomic_bool                     g_mistHooked{ false };
        std::atomic_bool                     g_mistLoggedHide{ false };
        std::atomic_bool                     g_nativeNotified{ false };
        std::atomic_bool                     g_playedSinceMainMenu{ false };
        REL::Relocation<void(RE::MistMenu*)> g_origPostDisplay;

        void CullGeometryOnly(RE::NiAVObject* a_obj, bool a_culled)
        {
            if (!a_obj) {
                return;
            }
            if (a_obj->AsGeometry()) {
                a_obj->SetAppCulled(a_culled);
                return;
            }
            if (auto* node = a_obj->AsNode()) {
                for (const auto& child : node->GetChildren()) {
                    if (child) {
                        CullGeometryOnly(child.get(), a_culled);
                    }
                }
            }
        }

        struct MistDrawFlags
        {
            bool replaceMist = false;
            bool drawWallpaper = false;
        };

        MistDrawFlags QueryMistDrawFlags()
        {
            const std::scoped_lock lock{ g_mistLock };
            g_mistState.given = g_given.load(std::memory_order_relaxed);
            return { g_mistState.ShouldReplaceMist(), g_mistState.ShouldDrawWallpaper() };
        }

        std::atomic_bool g_mistCulledByUs{ false };

        void MistPostDisplayThunk(RE::MistMenu* a_this)
        {
            if (a_this) {
                auto&               data = a_this->GetRuntimeData();
                const MistDrawFlags flags = QueryMistDrawFlags();
                if (flags.replaceMist) {
                    if (!g_mistLoggedHide.exchange(true)) {
                        SKSE::log::info("[mainmenu] MistMenu::PostDisplay replacing vanilla mist with snow atmosphere (showMist={}, showLoadScreen={}, mistModel={})",
                            data.showMist, data.showLoadScreen, data.mistModel != nullptr);
                    }
                    const bool savedShowMist = data.showMist;
                    data.showMist = false;
                    if (data.mistModel) {
                        data.mistModel->SetAppCulled(true);
                        CullGeometryOnly(data.mistModel.get(), true);
                        g_mistCulledByUs = true;
                    }
                    g_origPostDisplay(a_this);
                    data.showMist = savedShowMist;
                    Atmosphere::SetYielded(g_shell.Yielded());
                    if (Atmosphere::Draw(flags.drawWallpaper, true) && !g_nativeNotified.exchange(true)) {
                        if (auto* tasks = SKSE::GetTaskInterface()) {
                            tasks->AddTask([] { g_shell.Update({ { "nativeAtmosphere", true } }); });
                        }
                    }
                    return;
                }
                if (flags.drawWallpaper) {
                    // Draw opaque rotating wallpaper beneath vanilla mist when Snow & atmosphere is off.
                    Atmosphere::Draw(true, false);
                }
                if (data.mistModel && g_mistCulledByUs.exchange(false)) {
                    data.mistModel->SetAppCulled(false);
                    CullGeometryOnly(data.mistModel.get(), false);
                }
            }
            g_origPostDisplay(a_this);
        }

        void EnsureMistHookInstalled(const char* a_when)
        {
            if (REL::Module::IsVR()) {
                return;
            }
            if (!g_mistHooked.exchange(true)) {
                REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_MistMenu[0] };
                g_origPostDisplay = vtable.write_vfunc(0x6, MistPostDisplayThunk);
                bool enabled = false;
                bool atmosphere = false;
                bool wallpapers = false;
                {
                    const std::scoped_lock lock{ g_mistLock };
                    enabled = g_mistState.surfaceEnabled;
                    atmosphere = g_mistState.atmosphere;
                    wallpapers = g_mistState.wallpapers;
                }
                SKSE::log::info("[mainmenu] installed {} MistMenu::PostDisplay hook (enabled={}, atmosphere={}, wallpapers={})", a_when,
                    enabled, atmosphere, wallpapers);
            }
        }

        // Fires synchronously on Main Menu / Loading Menu transitions, updating g_mistState read by
        // MistPostDisplayThunk on the render thread (never mutates MistMenu::mistModel directly).
        class MistMenuSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->menuName == RE::LoadingMenu::MENU_NAME) {
                    const std::scoped_lock lock{ g_mistLock };
                    g_mistState.OnLoadingMenu(a_event->opening);
                } else if (a_event->menuName == RE::MainMenu::MENU_NAME) {
                    bool wantWallpapers = false;
                    {
                        const std::scoped_lock lock{ g_mistLock };
                        g_mistState.OnMainMenu(a_event->opening);
                        wantWallpapers = g_mistState.surfaceEnabled && g_mistState.wallpapers;
                    }
                    if (a_event->opening) {
                        if (g_playedSinceMainMenu.exchange(false, std::memory_order_relaxed) && wantWallpapers) {
                            Atmosphere::SelectNextWallpaper();
                        }
                    } else {
                        Atmosphere::SetDimmed(false);
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        MistMenuSink g_mistSink;

        // Reads core.theme and mainmenu.enabled / mainmenu.atmosphere / mainmenu.wallpapers directly from
        // Lodestar.json and Lodestar.User.json during SKSEPluginLoad (long before SettingsFile starts at kDataLoaded)
        // so the rotating wallpaper and themed snow atmosphere are active from boot frame 0.
        void ReadEarlyAtmosphereSetting()
        {
            wchar_t exe[1024]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, static_cast<std::uint32_t>(std::size(exe)));
            const auto  plugins = std::filesystem::path(exe).parent_path() / L"Data" / L"SKSE" / L"Plugins";
            bool        enabled = true;
            bool        atmosphere = true;
            bool        wallpapers = true;
            std::string theme = "skyrim";
            const auto  apply = [&](const std::filesystem::path& a_path) {
                std::ifstream in(a_path);
                if (!in) {
                    return;
                }
                const auto parsed = Core::Json::parse(in, nullptr, false, true);
                if (!parsed.is_object()) {
                    return;
                }
                if (const auto core = parsed.find("core"); core != parsed.end() && core->is_object()) {
                    if (const auto th = core->find("theme"); th != core->end() && th->is_string()) {
                        theme = th->get<std::string>();
                    }
                }
                if (const auto it = parsed.find("mainmenu"); it != parsed.end() && it->is_object()) {
                    if (const auto en = it->find("enabled"); en != it->end() && en->is_boolean()) {
                        enabled = en->get<bool>();
                    }
                    if (const auto at = it->find("atmosphere"); at != it->end() && at->is_boolean()) {
                        atmosphere = at->get<bool>();
                    }
                    if (const auto wp = it->find("wallpapers"); wp != it->end() && wp->is_boolean()) {
                        wallpapers = wp->get<bool>();
                    }
                }
            };
            apply(plugins / L"Lodestar.json");
            apply(plugins / L"Lodestar.User.json");
            Atmosphere::SetTheme(theme);
            const std::scoped_lock lock{ g_mistLock };
            g_mistState.surfaceEnabled = enabled;
            g_mistState.atmosphere = atmosphere;
            g_mistState.wallpapers = wallpapers;
        }

        bool ReadAtmosphere(const Core::Json& a_settings)
        {
            if (a_settings.is_object()) {
                if (const auto it = a_settings.find("atmosphere"); it != a_settings.end() && it->is_boolean()) {
                    return it->get<bool>();
                }
            }
            return true;
        }

        bool ReadWallpapers(const Core::Json& a_settings)
        {
            if (a_settings.is_object()) {
                if (const auto it = a_settings.find("wallpapers"); it != a_settings.end() && it->is_boolean()) {
                    return it->get<bool>();
                }
            }
            return true;
        }

        std::atomic<Pending> g_pending{ Pending::kNothing };

        // What to pick once the game finishes PopulateCharacterList.
        enum class PickKind : std::uint8_t
        {
            kNone,
            kCharacter,
            kAll,
        };

        std::atomic<PickKind>      g_pickKind{ PickKind::kNone };
        std::atomic<std::uint32_t> g_pickId{ 0 };
        std::atomic_bool           g_hasPickId{ false };

        // The movie's answers to the game that are listened to, in the order of Told, and whether all are.
        std::atomic_bool g_tapped[std::size(kHeard)]{};
        std::atomic_bool g_all{ false };

        // What follows is read as the page comes up, which can be on the engine's input thread.
        std::mutex                   g_lock;
        std::string                  g_version;               // as the game gave it to the movie
        Core::Json                   g_last;                  // the save Continue loads (Saves::Last)
        std::uint32_t                g_lastCharacter = 0;     // whose it is
        bool                         g_lastHasCharacter = false;
        bool                         g_stale = true;          // it has to be looked for again
        Core::Json                   g_lastGameCharacters;    // last raw PopulateCharacterList rows
        std::optional<std::uint32_t> g_activeCharacter;       // std::nullopt = "all"

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        RE::GFxMovieView* Movie()
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(RE::MainMenu::MENU_NAME) : nullptr;
            return menu ? menu->uiMovie.get() : nullptr;
        }

        bool Listens(Told a_what)
        {
            return g_tapped[std::to_underlying(a_what)];
        }

        // The list of saves can be the page's.
        bool ListsSaves()
        {
            return Listens(Told::kBatch) && Listens(Told::kCharacters) && Listens(Told::kMayLoad);
        }

        void Sound(const char* a_sound)
        {
            const RE::GFxValue sound[]{ RE::GFxValue{ a_sound } };
            g_shadow.Call("PlaySound", sound);
        }

        // The page asked for what cannot be done: it stops waiting.
        void Refuse(std::string_view a_why)
        {
            SKSE::log::debug("[mainmenu] not done: {}", a_why);
            g_shell.Update({ { "idle", true } });
        }

        // The save Continue loads, and in a_character whose it is.
        Core::Json Last(std::uint32_t* a_character = nullptr, bool* a_hasCharacter = nullptr)
        {
            const std::scoped_lock lock{ g_lock };
            if (g_stale) {
                g_last = Saves::Last(g_lastCharacter, 320, &g_lastHasCharacter);
                g_stale = false;
            }
            if (a_character) {
                *a_character = g_lastCharacter;
            }
            if (a_hasCharacter) {
                *a_hasCharacter = g_lastHasCharacter;
            }
            return g_last;
        }

        void Stale()
        {
            Saves::Invalidate();
            const std::scoped_lock lock{ g_lock };
            g_stale = true;
        }

        // The game's version as the game gave it to the movie, and until it has, as the game's file has it.
        std::string Version()
        {
            {
                const std::scoped_lock lock{ g_lock };
                if (!g_version.empty()) {
                    return g_version;
                }
            }
            return REL::Module::get().version().string(".");
        }

        // The object of the movie that is its main menu: the one that answers sendMenuProperties.
        bool MovieMenu(RE::GFxValue& a_start)
        {
            auto*                    movie = Movie();
            Core::MovieCalls::Answer answer;
            if (!movie || !Core::MovieCalls::Find(*movie, kHeard[std::to_underlying(Told::kProperties)].name, answer)) {
                return false;
            }
            a_start = answer.on;
            return true;
        }

        // And its list of entries.
        bool MovieList(RE::GFxValue& a_start, RE::GFxValue& a_entries)
        {
            RE::GFxValue list;
            return MovieMenu(a_start) && a_start.GetMember(kMovieList, &list) && list.IsObject() && list.GetMember("entryList", &a_entries) &&
                   a_entries.IsArray();
        }

        // The id of the entry in row a_row of the movie's list, and its text there.
        std::string Id(const RE::GFxValue& a_entries, std::uint32_t a_row, std::string* a_text = nullptr, bool* a_disabled = nullptr)
        {
            RE::GFxValue entry;
            RE::GFxValue text;
            RE::GFxValue disabled;
            if (!a_entries.GetElement(a_row, &entry) || !entry.IsObject()) {
                return {};
            }
            const std::string words = entry.GetMember("text", &text) && text.IsString() ? text.GetString() : "";
            if (a_text) {
                *a_text = words;
            }
            if (a_disabled) {
                *a_disabled = entry.GetMember("disabled", &disabled) && disabled.IsBool() && disabled.GetBool();
            }
            const auto id = IdOf(words);
            return id.empty() ? std::format("entry-{}", a_row) : id;
        }

        // An entry for the page: { "id", "text", "disabled", "game" }. One of the page's own is the game's
        // ("game") while the movie's answers it needs cannot be listened to.
        Core::Json Entry(std::string_view a_id, const std::string& a_text, bool a_disabled)
        {
            const bool  mine = a_id == "continue" ? Listens(Told::kContinue) : a_id == "new" ? Listens(Told::kNew) : a_id == "load" ? ListsSaves() : Own(a_id);
            std::string words;
            // The text is a key of the game's translations.
            if (!a_text.starts_with('$')) {
                words = a_text;
            } else if (!SKSE::Translation::Translate(a_text, words) || words.empty() || words == a_text) {
                words = a_text.substr(1);
            }
            return { { "id", a_id }, { "text", words }, { "disabled", a_disabled }, { "game", !mine } };
        }

        // The menu's entries: the movie's list as the movie has it now. Before the game has set the movie up,
        // or with a movie whose list is not where Lodestar looks, the four entries the game's movie always
        // has on a PC, with Continue and Load shut when there is no save.
        Core::Json Entries()
        {
            Core::Json   entries = Core::Json::array();
            RE::GFxValue start;
            RE::GFxValue list;
            if (MovieList(start, list)) {
                for (std::uint32_t row = 0; row < list.GetArraySize(); ++row) {
                    std::string text;
                    bool        disabled = false;
                    if (const auto id = Id(list, row, &text, &disabled); !id.empty()) {
                        entries.push_back(Entry(id, text, disabled));
                    }
                }
            }
            if (entries.empty()) {
                const bool none = Last().is_null();
                entries = Core::Json::array({ Entry("continue", "", none), Entry("new", "", false), Entry("load", "", none), Entry("quit", "", false) });
                SKSE::log::debug("[mainmenu] the movie has no entries where Lodestar looks, or none yet: the page gets {}", Text(entries));
            }
            return entries;
        }

        // What is known of the main menu before this one is forgotten.
        void Fresh()
        {
            if (g_built.exchange(false)) {
                g_saves.Reset();
                g_pending = Pending::kNothing;
                g_pickKind = PickKind::kNone;
                g_pickId = 0;
                g_hasPickId = false;
                g_given = false;
                g_leaving = false;
                Atmosphere::SetDimmed(false);
            }
        }

        // The open menu is the game's own from here on, at its entries.
        void GiveBack(std::string_view a_why)
        {
            SKSE::log::info("[mainmenu] the game's own main menu is shown, until the game builds it again: {}", a_why);
            g_given = true;
            g_leaving = false;
            g_pending = Pending::kNothing;
            g_pickKind = PickKind::kNone;
            g_pickId = 0;
            g_hasPickId = false;
            g_saves.Reset();
            Atmosphere::SetDimmed(false);
            g_shell.GiveBack();
        }

        bool SavesMenu::Panel(RE::GFxValue& a_panel)
        {
            // The panel is the object that answers the game about its list.
            auto*                    movie = Movie();
            Core::MovieCalls::Answer answer;
            if (!movie || !Core::MovieCalls::Find(*movie, kHeard[std::to_underlying(Told::kBatch)].name, answer)) {
                return false;
            }
            a_panel = answer.on;
            return true;
        }

        void SavesMenu::HandBack(std::string_view a_why)
        {
            GiveBack(a_why);
        }

        // The game is told the menu is fading out, and what to do once the movie's fade would be over, as the
        // movie tells it (FadeOutAndCall). A loading screen follows, which ends the menu.
        // Not seen running: that the game needs no more of the movie than these two calls, a fade apart.
        void Leave(const char* a_callback, const char* a_sound, std::optional<std::uint32_t> a_row)
        {
            if (g_leaving.exchange(true)) {
                return;
            }
            if (a_sound) {
                Sound(a_sound);
            }
            const bool started = g_shadow.Call("fadeOutStarted");
            SKSE::log::debug("[mainmenu] fadeOutStarted(){}, and {}({}) {} ms on", started ? "" : " could not be called", a_callback,
                a_row ? std::to_string(*a_row) : std::string{}, kFade.count());
            if (!started) {
                g_leaving = false;
                g_shell.Update({ { "idle", true } });
                return;
            }
            // The keyboard goes back to the game before it is told to load: Magelight gives the game its controls
            // back when the page lets go, and a load started while they are off brings the game up without them
            // (no Escape, no activate, no map).
            g_shell.LendKeys();
            Core::Frame::After(kFade, [callback = a_callback, row = a_row, menu = g_menus.load()] {
                if (g_menus != menu || !g_leaving) {
                    return;  // another main menu by now, or cancelled during the fade
                }
                std::vector<RE::GFxValue> values;
                if (row) {
                    values.emplace_back(static_cast<double>(*row));
                }
                const bool called = g_shadow.Call(callback, values);
                SKSE::log::debug("[mainmenu] {}({}){}", callback, row ? std::to_string(*row) : std::string{},
                    called ? "" : " could not be called: the main menu is not open");
                if (!called) {
                    g_leaving = false;
                    g_shell.TakeKeys();
                    g_shell.Update({ { "idle", true } });
                }
            });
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

        // The page has the menu and does itself what the movie's function would: the movie's is not run.
        bool Instead(Told a_what)
        {
            switch (a_what) {
            case Told::kBatch:
            case Told::kCharacters:
            case Told::kMayLoad:
            case Told::kScreenshot:
                return true;
            case Told::kContinue:
                return g_pending == Pending::kContinue;
            case Told::kNew:
                return g_pending == Pending::kNew;
            default:
                return false;
            }
        }

        // The game called the movie: the thread the game calls it on. a_page: the page has the menu. a_instead:
        // and the movie's own function was not run.
        void Hear(Told a_what, const RE::GFxFunctionHandler::Params& a_params, bool a_page, bool a_instead)
        {
            SKSE::log::debug("[mainmenu] the game calls {}({}){}", kHeard[std::to_underlying(a_what)].name, Values(a_params),
                a_instead ? ": kept from the movie" : "");
            Fresh();
            switch (a_what) {
            case Told::kProperties:
                // (may the player quit, is there a save, the game's version, is this a console). The movie
                // has made its list of entries from it. Sent whether the page is up or not: it is dropped
                // when not, and the page is shown the same when it comes up.
                if (a_params.argCount > 2 && a_params.args[2].IsString()) {
                    const std::scoped_lock lock{ g_lock };
                    g_version = a_params.args[2].GetString();
                }
                Stale();
                SKSE::GetTaskInterface()->AddTask([] { g_shell.Update({ { "entries", Entries() }, { "last", Last() }, { "version", Version() } }); });
                break;
            case Told::kSanity:
                // (is there a save to continue from, may a save be loaded). The movie has shut its entries.
                Stale();
                SKSE::GetTaskInterface()->AddTask([] { g_shell.Update({ { "entries", Entries() }, { "last", Last() } }); });
                break;
            case Told::kContinue:
            case Told::kNew:
                // The game agrees to what the page asked for, and the player has said yes to the page.
                // A new game's loading screen has no character to show: the loading overlay is told, page or
                // movie.
                if (a_what == Told::kNew) {
                    Loading::NewGame();
                }
                if (a_instead) {
                    g_pending = Pending::kNothing;
                    const bool resume = a_what == Told::kContinue;
                    SKSE::GetTaskInterface()->AddTask(
                        [resume] { Leave(resume ? "ContinueLastSavedGame" : "StartNewGame", resume ? "UIMenuOK" : "UIStartNewGame", std::nullopt); });
                }
                break;
            case Told::kBatch:
                if (a_page) {
                    g_saves.OnBatch(a_params);
                }
                break;
            case Told::kCharacters:
                if (!a_page) {
                    break;
                }
                {
                    const auto kind = g_pickKind.exchange(PickKind::kNone);
                    const auto wantedId = g_pickId.exchange(0);
                    const bool hasWantedId = g_hasPickId.exchange(false);
                    if (kind != PickKind::kNone) {
                        SKSE::GetTaskInterface()->AddTask([kind, wantedId, hasWantedId] {
                            const auto gameRows = g_saves.SnapshotRows();
                            {
                                const std::scoped_lock lock{ g_lock };
                                g_lastGameCharacters = gameRows;
                            }
                            Core::Json sidebar = Saves::BuildCharacterSidebar(gameRows, Saves::CharacterStats());
                            if (kind == PickKind::kAll) {
                                sidebar["selected"] = "all";
                                {
                                    const std::scoped_lock lock{ g_lock };
                                    g_activeCharacter = std::nullopt;
                                }
                                g_shell.Update({ { "characterList", std::move(sidebar) } });
                                g_saves.PickAll();
                                return;
                            }
                            std::optional<std::uint32_t> picked;
                            if (hasWantedId && g_saves.Pick(wantedId)) {
                                picked = wantedId;
                            } else if (sidebar.contains("items") && sidebar["items"].is_array() && !sidebar["items"].empty()) {
                                const auto firstId = sidebar["items"][0]["id"].get<std::uint32_t>();
                                if (g_saves.Pick(firstId)) {
                                    picked = firstId;
                                }
                            }
                            if (picked) {
                                sidebar["selected"] = *picked;
                                {
                                    const std::scoped_lock lock{ g_lock };
                                    g_activeCharacter = *picked;
                                }
                                g_shell.Update({ { "characterList", std::move(sidebar) } });
                            } else {
                                sidebar["selected"] = "all";
                                {
                                    const std::scoped_lock lock{ g_lock };
                                    g_activeCharacter = std::nullopt;
                                }
                                g_shell.Update({ { "characterList", std::move(sidebar) } });
                                g_saves.PickAll();
                            }
                        });
                    } else {
                        g_saves.OnCharacters();
                    }
                }
                break;
            case Told::kMayLoad:
                if (a_page) {
                    g_saves.OnMayLoad();
                }
                break;
            case Told::kScreenshot:
                if (a_page) {
                    g_saves.OnRead();
                }
                break;
            case Told::kLoadCancelled:
                g_leaving = false;
                if (a_page) {
                    SKSE::GetTaskInterface()->AddTask([] {
                        g_shell.TakeKeys();
                        g_saves.OnCancelled();
                    });
                }
                break;
            }
        }

        // Stands in for the function of the movie that answers one of the game's calls. The movie's own runs
        // first, unless the page does what it would (Instead): the menu is the page's while its movie is hidden.
        class Tap : public RE::GFxFunctionHandler
        {
        public:
            explicit Tap(Told a_what) :
                _what(a_what)
            {}

            void Call(Params& a_params) override
            {
                const bool page = g_shadow.Hidden();
                const bool instead = page && Instead(_what);
                if (!instead && a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kHeard[std::to_underlying(_what)].kept, a_params.retVal, a_params.args, a_params.argCount);
                }
                Hear(_what, a_params, page, instead);
            }

        private:
            Told _what;
        };

        std::mutex                                                      g_tapLock;
        std::array<RE::GPtr<RE::GFxFunctionHandler>, std::size(kHeard)> g_taps;  // made at the first menu built

        // Puts Lodestar's functions where the movie's answer the game. What the movie does not answer yet is
        // tried again as the page comes up and when it asks for something, and an entry that needs it is the
        // game's own until then (Entry). True when more is listened to than before. a_says: say in the log what
        // is missing.
        bool Listen(RE::GFxMovieView& a_movie, bool a_says)
        {
            const std::scoped_lock lock{ g_tapLock };
            bool                   more = false;
            bool                   all = true;
            for (std::size_t i = 0; i < std::size(kHeard); ++i) {
                if (!g_taps[i]) {
                    g_taps[i] = RE::make_gptr<Tap>(static_cast<Told>(i));
                }
                const bool tapped = Core::MovieCalls::Tap(a_movie, kHeard[i].name, kHeard[i].kept, *g_taps[i]);
                more = more || (tapped && !g_tapped[i]);
                all = all && tapped;
                g_tapped[i] = tapped;
                if (!tapped && a_says) {
                    SKSE::log::debug("[mainmenu] the movie has nothing that answers {} where Lodestar can listen", kHeard[i].name);
                }
            }
            g_all = all;
            return more;
        }

        // The engine's menu thread, with the menu just built.
        // The page is ready, or will be in a moment at the main menu: the game's movie is never seen.
        bool Wants(RE::IMenu& a_built)
        {
            if (!(g_shell.Ready() || g_shell.LoadsAtMainMenu()) || !a_built.uiMovie) {
                return false;
            }
            Listen(*a_built.uiMovie, false);
            return true;
        }

        RE::IMenu* Build()
        {
            g_built = true;
            g_fresh = true;
            g_all = false;
            ++g_menus;
            Stale();
            return g_shadow.Build();
        }

        // "continue", "new": the player said yes to the page. The game is asked as the movie asks it when the
        // entry is chosen, and answers ConfirmContinue or ConfirmNewGame (Hear), at once or after a message
        // of its own: then the game is left.
        void Ask(Pending a_what)
        {
            const bool resume = a_what == Pending::kContinue;
            if (!Listens(resume ? Told::kContinue : Told::kNew)) {
                Refuse("the game's answer cannot be listened to");
                return;
            }
            g_pending = a_what;
            SKSE::log::debug("[mainmenu] {}(): the game is to answer {}", resume ? "CONTINUE" : "NEW", resume ? "ConfirmContinue" : "ConfirmNewGame");
            g_shadow.Call(resume ? "CONTINUE" : "NEW");
        }

        // "saves|load": the list of saves. The movie asks for the characters first, and so the game is asked;
        // the page's list starts on the saves of the character played last, so those are asked for as soon
        // as the characters have come (Hear), and the page gets the characters only when that character is
        // not among them.
        void ListSaves()
        {
            if (!ListsSaves()) {
                Refuse("the movie's answers about saves cannot be listened to");
                return;
            }
            const auto list = g_saves.Open(false);
            if (!list) {
                Refuse("the list of saves cannot be asked for");
                return;
            }
            std::uint32_t character = 0;
            bool          hasCharacter = false;
            Last(&character, &hasCharacter);
            g_pickId = character;
            g_hasPickId = hasCharacter;
            g_pickKind = hasCharacter ? PickKind::kCharacter : PickKind::kAll;
            SKSE::log::debug("[mainmenu] PopulateCharacterList(the movie's list, {}); the last save is of the character with the id {} (present={})", (*list)[1].GetNumber(),
                character, hasCharacter);
            g_shadow.Call("PopulateCharacterList", *list);
        }

        // "delete|<row>": the save is deleted, and the save Continue loads may be another now. When the list
        // is left empty the game is asked what is left to continue from and to load, as the movie asks, and
        // its answer is the page's new entries (Hear).
        void Delete(std::uint32_t a_row)
        {
            const auto left = g_saves.Delete(a_row);
            if (!left) {
                return;
            }
            Stale();
            Core::Json                   cachedRows;
            std::optional<std::uint32_t> active;
            {
                const std::scoped_lock lock{ g_lock };
                cachedRows = g_lastGameCharacters;
                active = g_activeCharacter;
            }
            Core::Json sidebar = Saves::BuildCharacterSidebar(cachedRows, Saves::CharacterStats(), true);
            bool       stillPresent = false;
            if (active && sidebar.contains("items") && sidebar["items"].is_array()) {
                for (const auto& item : sidebar["items"]) {
                    if (item.contains("id") && item["id"].is_number() && item["id"].get<std::uint32_t>() == *active) {
                        stillPresent = true;
                        break;
                    }
                }
            }
            if (active && stillPresent) {
                sidebar["selected"] = *active;
            } else {
                sidebar["selected"] = "all";
                const std::scoped_lock lock{ g_lock };
                g_activeCharacter = std::nullopt;
            }
            g_shell.Update({ { "entries", Entries() }, { "last", Last() }, { "characterList", std::move(sidebar) } });
            if (*left == 0) {
                SKSE::log::debug("[mainmenu] DoDeleteSaveUISanityCheck(): the list of saves is empty");
                g_shadow.Call("DoDeleteSaveUISanityCheck");
            }
        }

        // "game|<id>": an entry that is a menu or a panel of the game's own. The movie is told the entry was
        // chosen as its own list tells it. For a menu that pauses the game the page steps aside and comes back
        // when it closes; for anything else the main menu is the game's own from here on.
        void Game(std::string_view a_id)
        {
            RE::GFxValue  start;
            RE::GFxValue  list;
            RE::GFxValue  entry;
            std::uint32_t row = 0;
            bool          found = false;
            if (MovieList(start, list)) {
                for (std::uint32_t i = 0; i < list.GetArraySize() && !found; ++i) {
                    if (Id(list, i) == a_id && list.GetElement(i, &entry)) {
                        found = true;
                        row = i;
                    }
                }
            }
            if (found && StepsAside(a_id)) {
                SKSE::log::debug("[mainmenu] the game's own '{}' is asked for: the page steps aside", a_id);
                g_shell.StepAside();
            } else {
                GiveBack(std::format("the page asked for the game's own '{}'", a_id));
            }
            auto* movie = Movie();
            if (!found || !movie) {
                SKSE::log::warn("[mainmenu] the movie's list has no entry '{}': nothing is chosen in it", a_id);
                return;
            }
            RE::GFxValue event;
            movie->CreateObject(&event);
            event.SetMember("entry", entry);
            event.SetMember("index", RE::GFxValue{ static_cast<double>(row) });
            if (!start.Invoke(kMoviePress, nullptr, &event, 1)) {
                SKSE::log::warn("[mainmenu] the movie has no {} to tell of the chosen entry", kMoviePress);
            }
        }

        // Read as the page comes up, which is on the engine's input thread when the menu opens: the movie, the
        // names of the saves' files and what the taps have left.
        Core::Json Client::State()
        {
            if (auto* movie = Movie(); movie && !g_all) {
                Listen(*movie, true);
            }
            const bool fresh = g_fresh.exchange(false);
            if (!fresh) {
                // Resuming after stepping aside (e.g. a declined missing-content prompt on LoadGame/Continue):
                // clear any leave in progress so the page's requests are handled again.
                g_leaving = false;
            } else {
                Atmosphere::SetDimmed(false);
            }
            bool atmosphereOn = true;
            {
                const std::scoped_lock lock{ g_mistLock };
                atmosphereOn = g_mistState.atmosphere;
            }
            const bool nativeAtmo = Atmosphere::Active();
            if (nativeAtmo) {
                g_nativeNotified = true;
            }
            Core::Json state{ { "entries", Entries() }, { "last", Last() }, { "version", Version() }, { "resumed", !fresh },
                { "mayLoad", fresh ? -1 : g_saves.MayLoad() }, { "atmosphere", atmosphereOn },
                { "nativeAtmosphere", nativeAtmo }, { "warnings", Core::Compat::WarningsJson() }, { "yielded", false } };
            SKSE::log::debug("[mainmenu] shown: entries {}, {}, version '{}', resumed {}, may load {}", Text(state["entries"]),
                state["last"].is_null() ? "no last save" : "a last save", state["version"].get_ref<const std::string&>(), !fresh,
                state["mayLoad"].get<std::int32_t>());
            return state;
        }

        // What the page sends, and what it gets on "update" (docs/contracts/mainmenu.md):
        //   "continue", "new"   the player said yes: the game is asked, and left when it agrees
        //   "quit"              the player said yes: QuitToDesktop, as the movie calls it
        //   "game|<id>"         an entry of the game's own
        //   "saves|load"        the list of saves: { "saves" }, a batch at a time
        //   "characters", "character|<row>", "character|all", "list", "detail|<row>", "ask|<row>", "noload",
        //   "stop"              the list's (surfaces/saves/Listing.h)
        //   "load|<row>"        the player said yes: the game is left for the save
        //   "delete|<row>"      the player said yes: { "idle" }, { "saves" } and { "entries", "last" }
        // { "idle" } tells the page that what it waits for will not come, { "entries", "last", "version" }
        // that the game has set its movie up anew.
        void Client::OnPage(std::string_view a_message)
        {
            auto* movie = Movie();
            if (!movie || g_leaving) {
                return;
            }
            Fresh();
            if (!g_all && Listen(*movie, false)) {
                g_shell.Update({ { "entries", Entries() } });
            }
            const auto bar = a_message.find('|');
            const auto what = a_message.substr(0, bar);
            const auto rest = bar == std::string_view::npos ? std::string_view{} : a_message.substr(bar + 1);
            const auto row = Saves::Number(rest);
            // Whatever the page asks for now, it no longer waits for the game to agree to what it asked before.
            g_pending = Pending::kNothing;
            if (what == "continue") {
                Ask(Pending::kContinue);
            } else if (what == "new") {
                Ask(Pending::kNew);
            } else if (what == "quit") {
                Core::SettingsFile::Flush();
                SKSE::log::debug("[mainmenu] QuitToDesktop()");
                Sound("UIMenuOK");
                g_shadow.Call("QuitToDesktop");
            } else if (what == "game") {
                Game(rest);
            } else if (what == "saves" && rest == "load") {
                Atmosphere::SetDimmed(true);
                ListSaves();
            } else if (what == "characters") {
                g_pickKind = PickKind::kNone;
                g_pickId = 0;
                g_hasPickId = false;
                g_saves.Characters();
            } else if (what == "character" && rest == "all") {
                g_pickId = 0;
                g_hasPickId = false;
                g_pickKind = PickKind::kAll;
                g_saves.Characters();
            } else if (what == "character" && rest.starts_with("id|")) {
                if (const auto id = Saves::Number(rest.substr(3))) {
                    g_pickId = *id;
                    g_hasPickId = true;
                    g_pickKind = PickKind::kCharacter;
                    g_saves.Characters();
                }
            } else if (what == "character" && row) {
                g_saves.Character(row);
            } else if (what == "list") {
                g_saves.Again();
            } else if (what == "detail" && row) {
                g_saves.Detail(*row);
            } else if (what == "ask" && row) {
                g_saves.AskLoad(*row);
            } else if (what == "load" && row) {
                if (g_saves.Load(*row)) {
                    Leave("LoadGame", nullptr, row);
                }
            } else if (what == "noload") {
                g_saves.Forget();
            } else if (what == "delete" && row) {
                Delete(*row);
            } else if (what == "stop") {
                g_pickKind = PickKind::kNone;
                g_pickId = 0;
                g_hasPickId = false;
                Atmosphere::SetDimmed(false);
                g_saves.Stop();
            } else if (what == "yield") {
                g_shell.YieldForOverlays();
            }
        }

        // The page lost the keyboard with the menu still open. Nothing but a game starting ends the main menu:
        // a loading screen closes it, and without one the shell brings the page back.
        void Client::Close()
        {
            SKSE::log::debug("[mainmenu] the page lost the keyboard: the main menu stays open");
        }

        void Client::OnClosed()
        {
            Atmosphere::SetDimmed(false);
        }

        // The page is about to take over a main menu that is open as the game's own. Not one the page gave to
        // the game, and not one the player is in a part of.
        bool Client::Adopt()
        {
            Fresh();
            auto* movie = Movie();
            if (!movie || g_given) {
                return false;
            }
            RE::GFxValue start;
            RE::GFxValue state;
            if (MovieMenu(start) && start.GetMember(kMovieState, &state) && state.IsString() && !AtEntries(state.GetString())) {
                SKSE::log::debug("[mainmenu] the game's own main menu is in its state '{}', not at its entries: left alone", state.GetString());
                return false;
            }
            Listen(*movie, true);
            Stale();
            return true;
        }

        // Magelight UI 1.11.1+ composites main-menu pages in the game's UI pass so Theo's Render Pipeline shows them.
        // Older Magelight hosts bypassed the UI pass at the main menu and drew at Present, where TRP discards them.
        bool HostBlocksMainMenuUnderTrp(const MAGELIGHT_API::MagelightApi4* a_api)
        {
            if (!REX::W32::GetModuleHandleW(L"TheosRenderPipeline.dll")) {
                return false;
            }
            return !a_api || a_api->hostVersionNumber < MAGELIGHT_API::PackVersion(1, 11, 1);
        }

        class MainMenuSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "mainmenu"; }
            Core::Json       Defaults() const override { return { { "atmosphere", true }, { "wallpapers", true } }; }
            Core::Json       Panel() const override
            {
                using Core::Json;
                const Json atmosphere{ { "key", "atmosphere" }, { "label", "Snow & atmosphere" } };
                const Json wallpapers{ { "key", "wallpapers" }, { "label", "Rotating backgrounds" } };
                return { { "title", "Main menu" }, { "fields", Json::array({ atmosphere, wallpapers }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                const bool atmo = ReadAtmosphere(a_settings);
                const bool wall = ReadWallpapers(a_settings);
                {
                    const std::scoped_lock lock{ g_mistLock };
                    g_mistState.surfaceEnabled = true;
                    g_mistState.atmosphere = atmo;
                    g_mistState.wallpapers = wall;
                }
                if (REL::Module::IsVR()) {
                    {
                        const std::scoped_lock lock{ g_mistLock };
                        g_mistState.DisableSurface();
                    }
                    SKSE::log::info("[mainmenu] not on VR: its menus are laid out differently and are not covered yet");
                    return false;
                }
                if (const auto* api = Core::Host::Api(); HostBlocksMainMenuUnderTrp(api)) {
                    {
                        const std::scoped_lock lock{ g_mistLock };
                        g_mistState.DisableSurface();
                    }
                    SKSE::log::info(
                        "[mainmenu] Theo's Render Pipeline requires Magelight UI 1.11.1+ for main-menu UI-pass compositing (host is {}): the main menu is left to the game",
                        api && api->hostVersion ? api->hostVersion : "unknown");
                    return false;
                }
                g_shell.SetYieldable(true);
                if (!g_shell.Start()) {
                    const std::scoped_lock lock{ g_mistLock };
                    g_mistState.DisableSurface();
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    {
                        const std::scoped_lock lock{ g_mistLock };
                        g_mistState.DisableSurface();
                    }
                    g_shell.Stop();
                    return false;
                }
                if (wall && !Atmosphere::HasWallpaper()) {
                    Atmosphere::SelectNextWallpaper();
                }
                if (atmo || wall) {
                    if (auto* ui = RE::UI::GetSingleton()) {
                        const bool mainOpen = ui->IsMenuOpen(RE::MainMenu::MENU_NAME);
                        const bool loadingOpen = ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
                        const std::scoped_lock lock{ g_mistLock };
                        g_mistState.SyncOpenMenus(mainOpen, loadingOpen);
                    }
                    EnsureMistHookInstalled("lazy");
                }
                // The main menu is open by now when the game has just started. It is taken over here when the
                // page is ready already (the surface was switched on again), and otherwise when it is.
                g_shell.Adopt();
                return true;
            }

            // Switched off with the menu open: the page goes and the game's own menu comes into view.
            void Disable() override
            {
                {
                    const std::scoped_lock lock{ g_mistLock };
                    g_mistState.DisableSurface();
                }
                Atmosphere::SetDimmed(false);
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json& a_settings) override
            {
                const bool nextAtmo = ReadAtmosphere(a_settings);
                const bool nextWall = ReadWallpapers(a_settings);
                if (nextWall && !Atmosphere::HasWallpaper()) {
                    Atmosphere::SelectNextWallpaper();
                }
                if (nextAtmo || nextWall) {
                    EnsureMistHookInstalled("lazy");
                }
                bool prevAtmo = false;
                {
                    const std::scoped_lock lock{ g_mistLock };
                    prevAtmo = g_mistState.atmosphere;
                    g_mistState.atmosphere = nextAtmo;
                    g_mistState.wallpapers = nextWall;
                }
                if (nextAtmo != prevAtmo) {
                    g_shell.Update({ { "atmosphere", nextAtmo }, { "nativeAtmosphere", Atmosphere::Active() } });
                }
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<MainMenuSurface>();
    }

    void InstallEarlyMistHook()
    {
        if (REL::Module::IsVR()) {
            return;
        }
        ReadEarlyAtmosphereSetting();
        bool wantHook = false;
        bool wantWallpapers = false;
        {
            const std::scoped_lock lock{ g_mistLock };
            g_mistState.BeginBoot();
            wantHook = g_mistState.WantsMistHook();
            wantWallpapers = g_mistState.surfaceEnabled && g_mistState.wallpapers;
        }
        if (wantWallpapers) {
            Atmosphere::SelectNextWallpaper();
        }
        if (!wantHook) {
            return;
        }
        EnsureMistHookInstalled("early");
    }

    void SetTheme(std::string_view a_theme)
    {
        Atmosphere::SetTheme(a_theme);
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type == SKSE::MessagingInterface::kPostLoad) {
            if (HostBlocksMainMenuUnderTrp(MAGELIGHT_API::RequestApi4())) {
                const std::scoped_lock lock{ g_mistLock };
                g_mistState.DisableSurface();
            }
        } else if (a_type == SKSE::MessagingInterface::kInputLoaded) {
            if (auto* ui = RE::UI::GetSingleton()) {
                const bool mainOpen = ui->IsMenuOpen(RE::MainMenu::MENU_NAME);
                const bool loadingOpen = ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
                {
                    const std::scoped_lock lock{ g_mistLock };
                    g_mistState.SyncOpenMenus(mainOpen, loadingOpen);
                }
                if (!g_mistSinkActive.exchange(true)) {
                    ui->AddEventSink(&g_mistSink);
                }
            }
        } else if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame ||
                   a_type == SKSE::MessagingInterface::kPostLoadGame) {
            if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
                g_playedSinceMainMenu.store(true, std::memory_order_relaxed);
            }
            const std::scoped_lock lock{ g_mistLock };
            g_mistState.OnGameLoadOrNew();
        }
    }

    void OnHostFailed()
    {
        const std::scoped_lock lock{ g_mistLock };
        g_mistState.DisableSurface();
    }
}
