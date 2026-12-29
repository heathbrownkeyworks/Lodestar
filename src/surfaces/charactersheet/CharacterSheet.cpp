#include "surfaces/charactersheet/CharacterSheet.h"

#include <fstream>
#include <sstream>

#include "core/Frame.h"
#include "core/MenuShell.h"
#include "core/OStim.h"
#include "core/Takeover.h"
#include "surfaces/charactersheet/Model.h"

namespace Lodestar::CharacterSheet
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        constexpr auto kStats = "ShowStats";
        constexpr auto kFactions = "ShowFactions";
        constexpr auto kInventoryPanel = "ShowStatsInventory";

        // Lodestar's own menu, with no movie, modal: the page stands in front of it, as UIExtensions' does. It opens
        // once a sheet menu has been read, so the page never comes up empty whatever order the engine does its work in,
        // and it stays through the moment between the two screens.
        constexpr auto kOwnMenu = "Lodestar Character Sheet";

        // Where the mod's movies keep their text: every field and list is under this clip.
        constexpr auto kRoot = "_root.rootObj";

        // How long after a menu is built the plugin waits to read it: the mod fills its movie as the menu is made, and
        // the engine has finished with it two frames on.
        constexpr auto kSettle = std::chrono::milliseconds(40);

        // How long it waits for a menu to have something in it, for its own menu to come up, and between the two
        // screens before its own menu goes.
        constexpr auto kReadWait = std::chrono::seconds(3);
        constexpr auto kOpenWait = std::chrono::seconds(3);
        constexpr auto kGap = std::chrono::seconds(1);

        // The panel is read again this often (frames) while it is open.
        constexpr std::uint64_t kPanelEvery = 15;

        constexpr std::size_t Index(Screen a_screen)
        {
            return static_cast<std::size_t>(a_screen);
        }

        // ---- Reading the mod's movies ----

        std::string TextAt(RE::GFxMovieView& a_movie, std::string_view a_field)
        {
            RE::GFxValue value;
            const auto   path = std::format("{}.{}.text", kRoot, a_field);
            if (a_movie.GetVariable(&value, path.c_str()) && value.IsString() && value.GetString()) {
                return value.GetString();
            }
            return {};
        }

        std::string MemberText(const RE::GFxValue& a_object, const char* a_member)
        {
            RE::GFxValue value;
            if (!a_object.GetMember(a_member, &value)) {
                return {};
            }
            if (value.IsString()) {
                return value.GetString() ? value.GetString() : "";
            }
            if (value.IsNumber()) {
                return std::format("{}", value.GetNumber());
            }
            return {};
        }

        // The elements of a list's dataProvider. Nullopt when the movie has no such array.
        std::optional<std::vector<Element>> ListAt(RE::GFxMovieView& a_movie, std::string_view a_field)
        {
            RE::GFxValue provider;
            const auto   path = std::format("{}.{}.dataProvider", kRoot, a_field);
            if (!a_movie.GetVariable(&provider, path.c_str()) || !provider.IsArray()) {
                return std::nullopt;
            }
            std::vector<Element> rows;
            const auto           count = provider.GetArraySize();
            rows.reserve(count);
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue element;
                if (!provider.GetElement(i, &element) || !element.IsObject()) {
                    continue;
                }
                rows.push_back({ MemberText(element, "displayName"), MemberText(element, "displayValue"), MemberText(element, "iconKey") });
            }
            return rows;
        }

        // The columns of a movie. The number of lists the movie had.
        std::size_t ReadColumns(RE::GFxMovieView& a_movie, std::span<const ColumnPath> a_paths, std::vector<Column>& a_out)
        {
            std::size_t found = 0;
            for (const auto& path : a_paths) {
                Column column{ std::string{ path.id }, TextAt(a_movie, path.header), {} };
                if (auto rows = ListAt(a_movie, path.list)) {
                    column.rows = std::move(*rows);
                    ++found;
                } else {
                    SKSE::log::debug("[charactersheet] the movie has no {} list", path.list);
                }
                a_out.push_back(std::move(column));
            }
            return found;
        }

        // What a sheet menu's movie holds. False when it held no list at all: not the movie that was expected.
        bool ReadScreen(RE::IMenu& a_menu, Screen a_screen, Reading& a_out)
        {
            auto* movie = a_menu.uiMovie.get();
            if (!movie) {
                return false;
            }
            a_out = {};
            a_out.screen = a_screen;
            const auto found = ReadColumns(*movie, Columns(a_screen), a_out.columns);
            if (a_screen == Screen::kStats) {
                for (const auto& path : Facts()) {
                    a_out.facts.push_back({ std::string{ path.id }, TextAt(*movie, path.label), TextAt(*movie, path.value) });
                }
            }
            return found > 0;
        }

        // ---- The panel's view ----

        // The panel's own view: the same page as the sheet's, click-through and in the panel layer so that it can be
        // raised over Lodestar's inventory and magic pages. Shown with a `panel` message and hidden with an empty one.
        // Game thread (the host's ready call comes there too).
        class PanelView
        {
        public:
            bool Create()
            {
                const std::scoped_lock lock{ _lock };
                if (_view) {
                    return true;
                }
                const auto view = Core::Host::CreateView("charactersheet-panel", MAGELIGHT_API::Layer::Panel, { .fullscreen = true, .clickThrough = true },
                    { .ready = OnReady, .user = this }, "charactersheet");
                if (!view) {
                    return false;
                }
                _api = Core::Host::Api();
                _view = view;
                _api->SetViewHibernate(view, 30'000);
                return true;
            }

            [[nodiscard]] bool Ready() const
            {
                const std::scoped_lock lock{ _lock };
                return _view && _ready;
            }

            void Show(const std::string& a_text)
            {
                const MAGELIGHT_API::MagelightApi4* api = nullptr;
                MAGELIGHT_API::ViewId               view = 0;
                bool                                firstShow = false;
                {
                    const std::scoped_lock lock{ _lock };
                    if (!_view || !_ready || !_api) {
                        return;
                    }
                    api = _api;
                    view = _view;
                    _text = a_text;
                    firstShow = !_shown;
                    _shown = true;
                }
                if (firstShow) {
                    Core::Host::SendTheme(view);
                }
                api->InteropCall(view, "panel", a_text.c_str());
                if (firstShow) {
                    api->RaiseView(view);
                    Core::Host::ShowView(view, true);
                }
            }

            void Hide()
            {
                const MAGELIGHT_API::MagelightApi4* api = nullptr;
                MAGELIGHT_API::ViewId               view = 0;
                {
                    const std::scoped_lock lock{ _lock };
                    if (!_shown || !_view || !_api) {
                        return;
                    }
                    api = _api;
                    view = _view;
                    _text.clear();
                    _shown = false;
                }
                api->InteropCall(view, "panel", "");
                Core::Host::ShowView(view, false);
            }

        private:
            static void OnReady(MAGELIGHT_API::ViewId, void* a_self)
            {
                auto&                               self = *static_cast<PanelView*>(a_self);
                const MAGELIGHT_API::MagelightApi4* api = nullptr;
                MAGELIGHT_API::ViewId               view = 0;
                std::string                         text;
                {
                    const std::scoped_lock lock{ self._lock };
                    self._ready = true;
                    if (self._shown && !self._text.empty() && self._api && self._view) {
                        api = self._api;
                        view = self._view;
                        text = self._text;
                    }
                }
                if (api && view) {
                    api->InteropCall(view, "panel", text.c_str());
                }
            }

            mutable std::mutex                  _lock;
            const MAGELIGHT_API::MagelightApi4* _api = nullptr;
            MAGELIGHT_API::ViewId               _view = 0;
            bool                                _ready = false;
            bool                                _shown = false;
            std::string                         _text;
        };

        // ---- The page and the menus ----

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        class OwnMenu final : public RE::IMenu
        {
        public:
            OwnMenu() { menuFlags.set(Flag::kModal); }

            RE::UI_MESSAGE_RESULTS ProcessMessage(RE::UIMessage& a_message) override
            {
                const auto type = *a_message.type;
                if (type == RE::UI_MESSAGE_TYPE::kShow || type == RE::UI_MESSAGE_TYPE::kHide) {
                    return RE::UI_MESSAGE_RESULTS::kHandled;
                }
                return IMenu::ProcessMessage(a_message);
            }

            static RE::IMenu* Create() { return new OwnMenu(); }
        };

        Core::Shadow    g_stats{ kStats };
        Core::Shadow    g_factions{ kFactions };
        Core::Shadow    g_panelMenu{ kInventoryPanel };
        Core::Shadow    g_own{ kOwnMenu };  // the page's
        Client          g_client;
        Core::MenuShell g_shell{ "charactersheet", g_own, g_client, Core::MenuShell::Pad::kActions, nullptr, true };
        PanelView       g_panel;
        bool            g_registered = false;  // Lodestar's menu is in the engine's table
        bool            g_installed = false;   // the shadows are in the engine's table

        // Written on the thread the engine builds menus on (Wants), the one it tells of menus on, and the game thread:
        // under the lock. The shell's lock may be held when it is taken, never the other way round.
        struct Sheet
        {
            bool              open = false;     // the engine has the menu open
            bool              pending = false;  // built hidden, not yet read
            Clock::time_point built;
        };

        std::mutex                            g_lock;
        std::array<Sheet, 2>                  g_sheets;
        std::optional<Reading>                g_current;  // the screen read last
        std::vector<std::vector<std::string>> g_closeKeys;
        std::uint32_t                         g_serial = 0;
        bool                                  g_ownOpen = false;
        bool                                  g_ownAsked = false;
        bool                                  g_ownHiding = false;
        Clock::time_point                     g_ownAskedAt;
        Clock::time_point                     g_noSheetSince;
        std::optional<Clock::time_point>      g_closeAskedAt;  // the page asked for a close that has not taken the sheet away
        bool                                  g_panelOpen = false;
        Clock::time_point                     g_panelBuilt;
        std::string                           g_panelSent;
        std::uint64_t                         g_frame = 0;
        std::uint64_t                         g_panelReadAt = 0;

        Core::Shadow& ShadowOf(Screen a_screen)
        {
            return a_screen == Screen::kStats ? g_stats : g_factions;
        }

        const char* MenuOf(Screen a_screen)
        {
            return a_screen == Screen::kStats ? kStats : kFactions;
        }

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        void Hide(const char* a_menu)
        {
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(a_menu, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        }

        // Nothing is open, or nothing Lodestar draws. Under the lock.
        void Forget()
        {
            for (auto& sheet : g_sheets) {
                sheet = {};
            }
            g_current.reset();
            g_ownOpen = false;
            g_ownAsked = false;
            g_ownHiding = false;
            g_closeAskedAt.reset();
        }

        // The mod's own sheet answers for itself from here on: the movies come into view and Lodestar's menu closes.
        // Game thread, no lock held.
        void GiveBack(std::string_view a_why)
        {
            {
                const std::scoped_lock lock{ g_lock };
                g_current.reset();
                g_ownAsked = false;
                for (auto& sheet : g_sheets) {
                    sheet.pending = false;
                }
            }
            SKSE::log::info("[charactersheet] {}: the mod's own sheet is shown", a_why);
            g_stats.Reveal();
            g_factions.Reveal();
            Hide(kOwnMenu);
        }

        // The engine has a menu by this name in its table.
        bool HasMenu(RE::UI& a_ui, const char* a_name)
        {
            return a_ui.menuMap.find(RE::BSFixedString{ a_name }) != a_ui.menuMap.end();
        }

        // ---- The shadows ----

        bool WantsSheet(Screen a_screen, RE::IMenu& a_built)
        {
            if (Core::OStim::IsSceneRunning() || !a_built.uiMovie || !g_shell.Ready()) {
                return false;
            }
            const std::scoped_lock lock{ g_lock };
            auto&                  sheet = g_sheets[Index(a_screen)];
            sheet.pending = true;
            sheet.built = Clock::now();
            return true;
        }

        bool WantsStats(RE::IMenu& a_built) { return WantsSheet(Screen::kStats, a_built); }
        bool WantsFactions(RE::IMenu& a_built) { return WantsSheet(Screen::kFactions, a_built); }

        // The panel's movie is hidden only when its own view can draw it: else the mod's panel draws as it always did.
        bool WantsPanel(RE::IMenu&)
        {
            return !Core::OStim::IsSceneRunning() && g_panel.Ready();
        }

        bool WantsOwn(RE::IMenu&)
        {
            return !Core::OStim::IsSceneRunning() && g_shell.Ready();
        }

        RE::IMenu* BuildStats() { return g_stats.Build(); }
        RE::IMenu* BuildFactions() { return g_factions.Build(); }
        RE::IMenu* BuildPanel() { return g_panelMenu.Build(); }
        RE::IMenu* BuildOwn() { return g_own.Build(); }

        class Events final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                const std::string_view name = a_event && a_event->menuName.c_str() ? a_event->menuName.c_str() : "";
                if (name == kStats || name == kFactions) {
                    OnSheet(name == kStats ? Screen::kStats : Screen::kFactions, a_event->opening);
                } else if (name == kOwnMenu) {
                    const std::scoped_lock lock{ g_lock };
                    g_ownOpen = a_event->opening;
                    g_ownAsked = a_event->opening ? g_ownAsked : false;
                    g_ownHiding = false;
                } else if (name == kInventoryPanel) {
                    OnPanel(a_event->opening);
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            static void OnSheet(Screen a_screen, bool a_opening)
            {
                const std::scoped_lock lock{ g_lock };
                auto&                  sheet = g_sheets[Index(a_screen)];
                sheet.open = a_opening;
                if (a_opening) {
                    // The game's own: no page for it, so nothing is read.
                    if (!ShadowOf(a_screen).Hidden()) {
                        sheet.pending = false;
                    }
                    return;
                }
                sheet.pending = false;
                if (!g_sheets[0].open && !g_sheets[1].open) {
                    g_noSheetSince = Clock::now();
                }
            }

            static void OnPanel(bool a_opening)
            {
                const bool ours = a_opening && g_panelMenu.Hidden() && !Core::OStim::IsSceneRunning();
                {
                    const std::scoped_lock lock{ g_lock };
                    g_panelOpen = ours;
                    g_panelBuilt = Clock::now();
                    g_panelSent.clear();
                    g_panelReadAt = 0;
                }
                if (!ours) {
                    g_panel.Hide();
                }
            }
        };

        Events g_events;

        // ---- Once a frame ----

        class Tick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                if (!g_installed) {
                    TryInstall();
                    return;
                }
                ReadSheets();
                WatchClose();
                WatchOwnMenu();
                ReadPanel();
            }

        private:
            // The mod registers its menus at the same message the surfaces start at, in no set order: the shadows go
            // in once they are there.
            static void TryInstall()
            {
                if ((++g_frame % 30) != 1) {
                    return;
                }
                auto* ui = RE::UI::GetSingleton();
                if (!ui || !HasMenu(*ui, kStats) || !HasMenu(*ui, kFactions)) {
                    return;
                }
                if (!g_stats.Install(&BuildStats, &WantsStats) || !g_factions.Install(&BuildFactions, &WantsFactions)) {
                    return;
                }
                // The panel is optional: a copy of the mod without it still has its sheet.
                if (HasMenu(*ui, kInventoryPanel)) {
                    g_panelMenu.Install(&BuildPanel, &WantsPanel);
                }
                g_installed = true;
                SKSE::log::info("[charactersheet] the mod's menus are there: ShowStats, ShowFactions{} are shadowed",
                    HasMenu(*ui, kInventoryPanel) ? " and ShowStatsInventory" : "");
            }

            // A sheet menu has been built and has settled: its movie is read, and the page comes up (or is updated).
            static void ReadSheets()
            {
                for (const auto screen : { Screen::kStats, Screen::kFactions }) {
                    Clock::time_point built;
                    {
                        const std::scoped_lock lock{ g_lock };
                        const auto&            sheet = g_sheets[Index(screen)];
                        if (!sheet.pending || !sheet.open || Clock::now() - sheet.built < kSettle) {
                            continue;
                        }
                        built = sheet.built;
                    }
                    auto*      ui = RE::UI::GetSingleton();
                    const auto menu = ui ? ui->GetMenu(MenuOf(screen)) : nullptr;
                    if (!menu) {
                        continue;
                    }
                    Reading reading;
                    if (!ReadScreen(*menu, screen, reading)) {
                        if (Clock::now() - built > kReadWait) {
                            GiveBack("the mod's movie held no list");
                        }
                        continue;
                    }
                    std::size_t rows = 0;
                    for (const auto& column : reading.columns) {
                        rows += column.rows.size();
                    }
                    SKSE::log::debug("[charactersheet] read {}: {} columns, {} rows, {} facts", MenuOf(screen), reading.columns.size(), rows, reading.facts.size());

                    bool        update = false;
                    bool        open = false;
                    Core::Json  state;
                    {
                        const std::scoped_lock lock{ g_lock };
                        g_sheets[Index(screen)].pending = false;
                        g_current = reading;
                        update = g_ownOpen && !g_ownHiding;
                        open = !g_ownOpen && !g_ownAsked;
                        if (update) {
                            state = SheetState(reading, ++g_serial, g_closeKeys);
                        } else if (open) {
                            g_ownAsked = true;
                            g_ownAskedAt = Clock::now();
                        }
                    }
                    if (update) {
                        g_shell.Update(state);
                    } else if (open) {
                        if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                            queue->AddMessage(kOwnMenu, RE::UI_MESSAGE_TYPE::kShow, nullptr);
                        }
                    }
                }
            }

            // A close that has not taken the sheet away a second later is done as the mod's own close() does it: the
            // mod hears no key while the page has the keyboard, and its CloseMenu may not be there (a version of it that
            // lacks the callback, or a menu rebuilt under it). Tried again each second until the sheet is gone.
            static void WatchClose()
            {
                const char* stuck[2]{};
                {
                    const std::scoped_lock lock{ g_lock };
                    if (!g_closeAskedAt) {
                        return;
                    }
                    if (!g_sheets[0].open && !g_sheets[1].open) {
                        g_closeAskedAt.reset();
                        return;
                    }
                    const auto now = Clock::now();
                    if (now - *g_closeAskedAt <= kGap) {
                        return;
                    }
                    g_closeAskedAt = now;
                    stuck[0] = g_sheets[0].open ? kStats : nullptr;
                    stuck[1] = g_sheets[1].open ? kFactions : nullptr;
                }
                for (const char* menu : stuck) {
                    if (menu) {
                        SKSE::log::warn("[charactersheet] the last close did not take {} away: hidden as the mod hides it", menu);
                        Hide(menu);
                    }
                }
            }

            // Lodestar's own menu is asked for and does not come, or stays with no sheet menu open: it goes.
            static void WatchOwnMenu()
            {
                enum class Act
                {
                    kNothing,
                    kGiveBack,
                    kClose
                };
                Act act = Act::kNothing;
                {
                    const std::scoped_lock lock{ g_lock };
                    const auto             now = Clock::now();
                    if (g_ownAsked && !g_ownOpen && now - g_ownAskedAt > kOpenWait) {
                        act = Act::kGiveBack;
                    } else if (g_ownOpen && !g_ownHiding && !g_sheets[0].open && !g_sheets[1].open && now - g_noSheetSince > kGap) {
                        g_ownHiding = true;
                        act = Act::kClose;
                    }
                }
                if (act == Act::kGiveBack) {
                    GiveBack("the page did not come up");
                } else if (act == Act::kClose) {
                    SKSE::log::debug("[charactersheet] neither sheet menu is open: Lodestar's menu closes");
                    Hide(kOwnMenu);
                }
            }

            // The panel over the inventory: read every so often while it is open, and sent when it differs.
            static void ReadPanel()
            {
                if (!g_panelMenu.Hidden() || Core::OStim::IsSceneRunning()) {
                    bool wasSent = false;
                    {
                        const std::scoped_lock lock{ g_lock };
                        wasSent = !g_panelSent.empty();
                        g_panelSent.clear();
                    }
                    if (wasSent) {
                        g_panel.Hide();
                    }
                    return;
                }
                {
                    const std::scoped_lock lock{ g_lock };
                    ++g_frame;
                    if (!g_panelOpen || !g_panel.Ready() || Clock::now() - g_panelBuilt < kSettle || (g_panelReadAt && g_frame - g_panelReadAt < kPanelEvery)) {
                        return;
                    }
                    g_panelReadAt = g_frame;
                }
                auto*      ui = RE::UI::GetSingleton();
                const auto menu = ui ? ui->GetMenu(kInventoryPanel) : nullptr;
                if (!menu || !menu->uiMovie) {
                    return;
                }
                std::vector<Column> columns;
                if (ReadColumns(*menu->uiMovie, PanelColumns(), columns) == 0) {
                    return;
                }
                const auto message = PanelMessage(columns);
                if (message.is_null()) {
                    return;
                }
                const std::string text = Text(message);
                {
                    const std::scoped_lock lock{ g_lock };
                    if (text == g_panelSent) {
                        return;
                    }
                    g_panelSent = text;
                }
                SKSE::log::debug("[charactersheet] the panel: {} bytes sent", text.size());
                g_panel.Show(text);
            }
        };

        Tick g_tick;

        // ---- The page ----

        // The sheet as read last, with a new serial. Game thread, as the shell opens over others.
        Core::Json Client::State()
        {
            const std::scoped_lock lock{ g_lock };
            const Reading          reading = g_current.value_or(Reading{});
            return SheetState(reading, ++g_serial, g_closeKeys);
        }

        // "screen|<serial>|<target>": the other screen, through the open movie's own button.
        void Client::OnPage(std::string_view a_message)
        {
            const auto request = ParseRequest(a_message);
            if (!request) {
                SKSE::log::debug("[charactersheet] the page said what is not understood: \"{}\"", a_message);
                return;
            }
            Screen from = Screen::kStats;
            {
                const std::scoped_lock lock{ g_lock };
                if (!g_current) {
                    return;
                }
                from = g_current->screen;
                if (request->serial != g_serial || request->target == from) {
                    SKSE::log::debug("[charactersheet] a request for a screen that is shown already, or for a state the page no longer has: ignored");
                    return;
                }
            }
            const auto callback = CallbackToOther(from);
            if (!ShadowOf(from).Call(std::string{ callback }.c_str())) {
                SKSE::log::warn("[charactersheet] {} is not open: {} was not called", MenuOf(from), callback);
                return;
            }
            SKSE::log::debug("[charactersheet] {} called on {}: the mod changes menus", callback, MenuOf(from));
        }

        // The player left the page: the mod's own close, on whichever sheet menu is open, and Lodestar's menu with it.
        // The mod hears no key while the page has the keyboard, so every way the mod closes is done here; the tick tries
        // again with its own hide if the sheet is still there a second later (WatchClose).
        void Client::Close()
        {
            g_stats.Call("CloseMenu");
            g_factions.Call("CloseMenu");
            {
                const std::scoped_lock lock{ g_lock };
                g_closeAskedAt = Clock::now();
            }
            Hide(kOwnMenu);
        }

        // The mod's input file: its open and close keys, which the page closes on as well.
        std::vector<std::vector<std::string>> ReadCloseKeys()
        {
            std::ifstream file{ R"(Data\SKSE\Plugins\SkyrimCharacterSheet\SkyrimCharacterSheet_Input.json)", std::ios::binary };
            if (!file) {
                return {};
            }
            std::stringstream text;
            text << file.rdbuf();
            return CloseKeys(text.str());
        }

        class CharacterSheetSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "charactersheet"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Skyrim Character Sheet" } }; }

            bool Enable(const Core::Json&) override
            {
                auto* ui = RE::UI::GetSingleton();
                if (!ui) {
                    return false;
                }
                if (!g_registered) {
                    ui->Register(kOwnMenu, &OwnMenu::Create);
                    g_registered = true;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_own.Install(&BuildOwn, &WantsOwn)) {
                    g_shell.Stop();
                    return false;
                }
                if (!g_panel.Create()) {
                    SKSE::log::warn("[charactersheet] the panel's view was refused: the mod's panel over the inventory draws as its own");
                }
                {
                    const std::scoped_lock lock{ g_lock };
                    g_closeKeys = ReadCloseKeys();
                }
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_events);
                Core::Frame::Use(g_tick);
                return true;
            }

            // Switched off with a sheet up: the page goes and the mod's movies come into view.
            void Disable() override
            {
                Core::Frame::Unuse(g_tick);
                RE::UI::GetSingleton()->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_events);
                g_shell.Stop();
                bool open = false;
                {
                    const std::scoped_lock lock{ g_lock };
                    open = g_ownOpen || g_ownAsked;
                    Forget();
                    g_panelOpen = false;
                    g_panelSent.clear();
                }
                g_panel.Hide();
                if (open) {
                    Hide(kOwnMenu);
                }
                if (g_installed) {
                    g_stats.Remove();
                    g_factions.Remove();
                    g_panelMenu.Remove();
                    g_installed = false;
                }
                g_own.Remove();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<CharacterSheetSurface>();
    }
}
