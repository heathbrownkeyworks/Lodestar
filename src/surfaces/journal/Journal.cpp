#include "surfaces/journal/Journal.h"

#include "core/InputMap.h"
#include "core/MovieCalls.h"
#include "surfaces/journal/Tabs.h"

namespace Lodestar::Journal
{
    namespace
    {
        // The tabs, by the numbers the game and its movie know them by.
        constexpr std::string_view kTabs[] = { "quests", "stats", "system" };

        // Where the game's movie keeps the tab it is on and whether the game has shut the other tabs (the
        // names are the vanilla movie's, which the installed replacements keep).
        constexpr const char* kMovieTab = "_root.QuestJournalFader.Menu_mc.iCurrentTab";
        constexpr const char* kMovieTabsDisabled = "_root.QuestJournalFader.Menu_mc.bTabsDisabled";

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
            void       OnClosed() override { LodestarSettings::Cancel(); }
        };

        Core::Shadow    g_shadow{ RE::JournalMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "journal", g_shadow, g_client, Core::MenuShell::Pad::kActions };

        // The tab the page is on.
        std::atomic<std::uint32_t> g_tab{ 0 };

        // A Journal has been built and its page has yet to come up: the tab is the game's to say.
        std::atomic_bool g_fresh{ false };

        // The key that opens the Journal says its tab: Escape (the game's "Pause") opens it on System, and J
        // or the pad's Start (its "Journal") on Quests. Opened any other way (the tween menu, a mod), it is on
        // the tab the game opens it on.
        enum class Opener : std::uint8_t
        {
            kOther,
            kJournal,
            kPause,
        };

        // A press counts as the one that opened the Journal when the Journal is built this soon after it.
        constexpr std::int64_t kOpenedWithinMs = 1000;

        // The last of the two keys pressed in play and when, and the one the Journal being opened was opened by.
        std::atomic<Opener>       g_pressed{ Opener::kOther };
        std::atomic<std::int64_t> g_pressedMs{ 0 };
        std::atomic<Opener>       g_openedBy{ Opener::kOther };

        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        // Hears every key and pad button, and keeps the press of the two that open the Journal from play.
        class OpenKeys final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                const auto* map = RE::ControlMap::GetSingleton();
                const auto* events = RE::UserEvents::GetSingleton();
                auto*       ui = RE::UI::GetSingleton();
                if (!map || !events || !ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::JournalMenu::MENU_NAME)) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                for (const auto* event = a_events ? *a_events : nullptr; event; event = event->next) {
                    const auto* button = event->AsButtonEvent();
                    if (!button || !button->IsDown()) {
                        continue;
                    }
                    const auto device = button->GetDevice();
                    const auto code = button->GetIDCode();
                    Opener     opener = Opener::kOther;
                    if (code == map->GetMappedKey(events->journal, device)) {
                        opener = Opener::kJournal;
                    } else if (code == map->GetMappedKey(events->pause, device)) {
                        opener = Opener::kPause;
                    }
                    if (opener != Opener::kOther) {
                        g_pressed = opener;
                        g_pressedMs = NowMs();
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        OpenKeys g_openKeys;

        bool Wants(RE::IMenu& a_built)
        {
            if (!g_shell.Ready() || !a_built.uiMovie) {
                return false;
            }
            Quests::Built(*a_built.uiMovie);
            Stats::Built(*a_built.uiMovie);
            System::Built(*a_built.uiMovie);
            g_openedBy = NowMs() - g_pressedMs.load() <= kOpenedWithinMs ? g_pressed.load() : Opener::kOther;
            g_pressed = Opener::kOther;
            g_fresh = true;
            return true;
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        // The tab the Journal opens on (System for Escape, Quests for the Journal key, and otherwise the one
        // the game opened it on), whether the other tabs are shut, and the key that closes the Journal as it
        // opened it. A page that comes back up, after a message of the game's, is on the tab the player left
        // it on. Read on the engine's input thread: the movie and the control map only.
        Core::Json Client::State()
        {
            const bool   fresh = g_fresh.exchange(false);
            Core::Json   state{ { "tab", fresh ? 0 : g_tab.load() }, { "tabsDisabled", false }, { "closeKeys", Core::Json::array() } };
            RE::GFxValue value;
            if (auto* movie = Movie()) {
                bool tabsDisabled = false;
                if (movie->GetVariable(&value, kMovieTabsDisabled) && value.IsBool()) {
                    tabsDisabled = value.GetBool();
                    state["tabsDisabled"] = tabsDisabled;
                }
                const auto opener = g_openedBy.load();
                if (fresh && !tabsDisabled && opener == Opener::kPause) {
                    state["tab"] = 2;
                } else if (fresh && !tabsDisabled && opener == Opener::kJournal) {
                    state["tab"] = 0;
                } else if (fresh && movie->GetVariable(&value, kMovieTab) && value.IsNumber() && value.GetNumber() >= 0.0 &&
                           value.GetNumber() < static_cast<double>(std::size(kTabs))) {
                    state["tab"] = static_cast<std::uint32_t>(value.GetNumber());
                }
            }
            if (const auto* events = RE::UserEvents::GetSingleton()) {
                state["closeKeys"] = Core::InputMap::Keys(RE::UserEvents::INPUT_CONTEXT_ID::kGameplay, events->journal);
            }
            g_tab = state["tab"].get<std::uint32_t>();
            SKSE::log::debug("[journal] shown: {}", state.dump());
            return state;
        }

        // "tab|<0 to 2>": the page went to that tab. "<tab>|<anything>": for that tab's own code.
        void Client::OnPage(std::string_view a_message)
        {
            constexpr std::string_view kTab = "tab|";
            if (a_message.starts_with(kTab)) {
                std::uint32_t tab = 0;
                if (std::from_chars(a_message.data() + kTab.size(), a_message.data() + a_message.size(), tab).ec == std::errc{} &&
                    tab < std::size(kTabs)) {
                    g_tab = tab;
                }
                return;
            }
            const auto bar = a_message.find('|');
            const auto tab = a_message.substr(0, bar);
            const auto rest = bar == std::string_view::npos ? std::string_view{} : a_message.substr(bar + 1);
            if (tab == kTabs[0]) {
                Quests::OnPage(rest);
            } else if (tab == kTabs[1]) {
                Stats::OnPage(rest);
            } else if (tab == kTabs[2]) {
                System::OnPage(rest);
            }
        }

        // CloseMenu, as the movie calls it: the tab the Journal is on and the quest selected, which the game
        // opens the Journal on next time.
        void Client::Close()
        {
            LodestarSettings::Cancel();
            RE::GFxValue values[3];
            values[0] = static_cast<double>(g_tab.load());
            Quests::Selected(values[1], values[2]);
            g_shadow.Call("CloseMenu", values);
        }

        class JournalSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "journal"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            // No panel: its switch would be on its own Lodestar Settings page, where off it takes the page away.

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[journal] not on VR: its menus are laid out differently and are not covered yet");
                    return false;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    g_shell.Stop();
                    return false;
                }
                RE::BSInputDeviceManager::GetSingleton()->AddEventSink(&g_openKeys);
                return true;
            }

            // Switched off with the menu open: the page goes and the game's own menu comes into view.
            void Disable() override
            {
                LodestarSettings::Cancel();
                RE::BSInputDeviceManager::GetSingleton()->RemoveEventSink(&g_openKeys);
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    Core::MenuShell& Shell()
    {
        return g_shell;
    }

    Core::Shadow& Menu()
    {
        return g_shadow;
    }

    RE::GFxMovieView* Movie()
    {
        auto*      ui = RE::UI::GetSingleton();
        const auto menu = ui ? ui->GetMenu(RE::JournalMenu::MENU_NAME) : nullptr;
        return menu ? menu->uiMovie.get() : nullptr;
    }

    bool Ask(const char* a_callback, std::span<const RE::GFxValue> a_arguments, RE::GFxFunctionHandler& a_handler)
    {
        auto*      ui = RE::UI::GetSingleton();
        const auto menu = ui ? ui->GetMenu(RE::JournalMenu::MENU_NAME) : nullptr;
        return menu && Core::MovieCalls::Ask(*menu, a_callback, a_arguments, a_handler);
    }

    void Tell(std::string_view a_tab, Core::Json a_message)
    {
        a_message["tab"] = a_tab;
        g_shell.Update(a_message);
    }

    std::unique_ptr<Core::Surface> MakeSurface(Core::SettingsStore& a_settings)
    {
        LodestarSettings::Use(a_settings);
        return std::make_unique<JournalSurface>();
    }
}
