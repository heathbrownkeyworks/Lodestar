#include "core/MenuShell.h"

#include <unordered_set>

#include "core/Frame.h"
#include "core/InputMap.h"
#include "core/MenuShellRules.h"
#include "core/OStim.h"
#include "core/OStimRules.h"

namespace Lodestar::Core
{
    namespace
    {
        // A page message on its way from Magelight's page thread to the game thread.
        struct Posted
        {
            MenuShell*  shell;
            std::string message;
        };

        // Does the page have to get out of this menu's way? Interactive menus expect the player's keys, which
        // the page holds while it is up: Skills, Items, Dialogue, Crafting, a message box. Mods like Skyrim
        // Souls RE strip kPausesGame from menus, so we check all input/cursor/context flags and menu input
        // contexts rather than kPausesGame alone. Magelight's own menus and HUD-like overlays take none.
        bool TakesInput(const RE::BSFixedString& a_name)
        {
            const std::string_view name = a_name.c_str() ? a_name.c_str() : "";
            if (name.starts_with("Magelight")) {
                return false;
            }
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(a_name) : nullptr;
            if (!menu) {
                return false;
            }
            return MenuShellRules::TakesInput(name, menu->menuFlags.underlying(),
                static_cast<std::uint32_t>(menu->inputContext.underlying()));
        }

        // The shell whose page asked for the keyboard last and has not given it up. Guarded by g_holderLock
        // together with RequestUIMode / CancelUIModeRequest / ReleaseUIMode so an outgoing shell cannot cancel
        // or release UI mode after another shell has already claimed it.
        std::mutex g_holderLock;
        MenuShell* g_holder = nullptr;

        // Tracks shells with an active deferred Adopt() retry timer so retries never pile up.
        std::mutex                           g_adoptRetryLock;
        std::unordered_set<const MenuShell*> g_adoptRetries;

        // Every already-open input-taking menu that blocks a newly opening menu a_own from taking focus (Console,
        // or a modal dialog over a non-modal menu). Normal parent menus underneath a_own (TweenMenu depth 0 under
        // InventoryMenu/MagicMenu depth 0, DialogueMenu depth 3 under BarterMenu/ContainerMenu depth 0, JournalMenu
        // depth 5 under MCM) are excluded.
        std::vector<RE::BSFixedString> AllBlockingOpen(std::string_view a_own)
        {
            std::vector<RE::BSFixedString> found;
            auto*                          ui = RE::UI::GetSingleton();
            if (!ui) {
                return found;
            }
            const auto own = ui->GetMenu(a_own);
            for (const auto& [name, entry] : ui->menuMap) {
                const std::string_view menu = name.c_str() ? name.c_str() : "";
                if (!entry.menu || menu == a_own || !ui->IsMenuOpen(menu) || !TakesInput(name)) {
                    continue;
                }
                if (own && !MenuShellRules::BlocksOpening(entry.menu->depthPriority, entry.menu->Modal(), own->depthPriority, own->Modal())) {
                    continue;
                }
                found.push_back(name);
            }
            return found;
        }

        // Every open input-taking menu stacked strictly above a_own (for Adopt() on MainMenu/Console).
        std::vector<RE::BSFixedString> AllStrictlyAbove(std::string_view a_own)
        {
            std::vector<RE::BSFixedString> found;
            auto*                          ui = RE::UI::GetSingleton();
            if (!ui) {
                return found;
            }
            const auto own = ui->GetMenu(a_own);
            for (const auto& [name, entry] : ui->menuMap) {
                const std::string_view menu = name.c_str() ? name.c_str() : "";
                if (!entry.menu || menu == a_own || !ui->IsMenuOpen(menu) || !TakesInput(name)) {
                    continue;
                }
                if (own && !MenuShellRules::IsStrictlyAbove(own->depthPriority, own->Modal(), entry.menu->depthPriority, entry.menu->Modal())) {
                    continue;
                }
                found.push_back(name);
            }
            return found;
        }

        // The name of an open menu strictly above a_own; empty when there is none.
        std::string OpenAbove(std::string_view a_own)
        {
            const auto found = AllStrictlyAbove(a_own);
            return found.empty() ? std::string{} : std::string{ found.front().c_str() ? found.front().c_str() : "" };
        }

        // Idle budget before Magelight releases a closed menu view's GPU render target and page tiles (~45-50 MB
        // at 1440p). Unopened views already cost 0 VRAM without prepaint; opened views release VRAM once idle.
        std::uint32_t HibernateMs(std::string_view a_view, bool a_adopts)
        {
            if (a_adopts) {
                return 15'000;  // mainmenu: unneeded once in the world
            }
            constexpr std::string_view kFrequent[] = {
                "hub", "inventory", "magic", "favorites", "container", "dialogue", "journal", "message"
            };
            if (std::ranges::find(kFrequent, a_view) != std::end(kFrequent)) {
                return 120'000;  // stay instant during active town/looting loops; release VRAM while exploring
            }
            return 30'000;  // occasional/rare menus (racemenu, mcm, crafting, barter, cheats, bestiary, ...)
        }

        // What the page is sent, for the log: short cap so large menu payloads never bloat logs.
        std::string_view Logged(std::string_view a_text)
        {
            constexpr std::size_t kMost = 1024;
            return a_text.size() > kMost ? a_text.substr(0, kMost) : a_text;
        }
    }

    bool MenuShell::Start()
    {
        const auto* api = Host::Api();
        if (!_view) {
            // Over-menus (Console, MessageBox) live on Layer::Popup so they always composite above every
            // HUD view (such as Map's bottom bar) and every regular Panel menu.
            const auto layer = _over ? MAGELIGHT_API::Layer::Popup : MAGELIGHT_API::Layer::Panel;
            const auto view = Host::CreateView(_viewName, layer, { .fullscreen = true },
                { .ready = OnReady, .uiModeLeft = OnUiModeLeft, .menusHidden = OnMenusHidden, .focusDenied = OnFocusDenied, .user = this }, _page);
            if (!view) {
                return false;
            }
            api->RegisterJSListenerEx(view, "menu", OnPageThread, this);
            // Menu pages render empty while hidden ({#if up} / data-ls-down), so prepainting them only pins
            // fullscreen GPU render targets and tiles (~1.3 GB across 26 views at 1440p) for blank frames.
            // Hibernating idle closed views returns that VRAM once a menu is no longer in use.
            api->SetViewHibernate(view, HibernateMs(_viewName, _adopts));
            // The main menu's page, and the message box's for the main menu's questions, load and draw at the
            // main menu, before any game is loaded: Magelight starts Ultralight there for a view marked so.
            // Every other view waits for the first frame in the world.
            if ((_adopts || _over) && api->QueryCapability("mainMenu") == 1) {
                _mainMenuPage = api->SetViewMainMenu(view, true) == MAGELIGHT_API::Result::Ok;
            }

            // The pad as keys (the d-pad and left stick are the arrows, A is Enter, B is Escape), or as actions
            // the page's own gamepad helper hands it, every button among them.
            MAGELIGHT_API::GamepadConfig pad{};
            pad.size = sizeof(pad);
            pad.enabled = true;
            pad.style = _pad == Pad::kActions ? MAGELIGHT_API::kGamepadStyleNavigation : MAGELIGHT_API::kGamepadStyleKeys;
            api->SetViewGamepad(view, &pad);

            _view = view;
        }
        RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(this);
        return true;
    }

    void MenuShell::Stop()
    {
        RE::UI::GetSingleton()->RemoveEventSink<RE::MenuOpenCloseEvent>(this);
        const std::scoped_lock lock{ _lock };
        LeavePage(State::kClosed);
        _above.clear();
    }

    void MenuShell::ShowPage()
    {
        const std::scoped_lock lock{ _lock };
        if (OStim::IsSceneRunning() && !OStimRules::AllowedWindowDuringScene(_viewName, _shadow.Menu())) {
            LeavePage(State::kClosed);
            _above.clear();
            if (!OStimRules::ShouldSuppressMenuDuringScene(_shadow.Menu())) {
                _shadow.Reveal();
            }
            return;
        }
        if (!Host::MenusShowing()) {
            LeavePage(State::kClosed);
            _above.clear();
            _shadow.Reveal();
            return;
        }
        const auto*            api = Host::Api();
        _state = State::kPage;
        if (_shadow.HideAgain()) {
            SKSE::log::debug("[{}] the game had shown its own {} again: hidden again", _viewName, _shadow.Menu());
        }
        const Json keys = InputMap::MenuKeys();
        const Json state = _client.State();
        // A client (e.g. Tutorial or MessageBox) may have called GiveBack() inside State() when the movie
        // had nothing readable to show: stop before raising the view or requesting UI mode.
        if (_state != State::kPage) {
            return;
        }
        const Json message{ { "open", ++_opens }, { "keys", keys }, { "state", state } };

        // The page that comes up is the menu in front: above a page that stays drawn under it (StayUnder),
        // whichever view was made first.
        api->RaiseView(_view);
        Host::ShowView(_view, true);
        // Send theme ahead of show so a view waking from hibernation applies theme/scale before its first paint.
        Host::SendTheme(_view);
        // Game text can hold bytes that are not UTF-8, which dump() would otherwise throw on.
        const std::string text = message.dump(-1, ' ', false, Json::error_handler_t::replace);
        api->InteropCall(_view, "show", text.c_str());
        if (spdlog::should_log(spdlog::level::debug)) {
            SKSE::log::debug("[{}] show {}", _viewName, Logged(text));
        }
        // Another Lodestar page may have given the keyboard up a moment ago, for this menu or as this page
        // comes back: if the host has not let go of it yet, it stays with Lodestar and passes to this view.
        MAGELIGHT_API::Result result{};
        {
            const std::scoped_lock holderLock{ g_holderLock };
            result = Host::RequestUIMode(_view, RequestFlags());
            if (result == MAGELIGHT_API::Result::Ok) {
                g_holder = this;
            }
        }
        if (spdlog::should_log(spdlog::level::debug)) {
            SKSE::log::debug("[{}] open #{}: page shown {:.1f} ms after the menu was built, menu keys {}", _viewName, _opens,
                _shadow.MsSinceBuilt(), keys.dump());
        }

        if (result != MAGELIGHT_API::Result::Ok) {
            SKSE::log::warn("[{}] the host would not take the UI mode request ({}): the game's own {} is shown", _viewName,
                static_cast<int>(result), _shadow.Menu());
            LeavePage(State::kClosed);
            _shadow.Reveal();
        }
    }

    // The menu of a shell that opens over others opened a moment ago: every shell has heard of it by now.
    void MenuShell::ShowLate()
    {
        const std::scoped_lock lock{ _lock };
        auto*                  ui = RE::UI::GetSingleton();
        if (_state == State::kClosed && _shadow.Hidden() && ui && ui->IsMenuOpen(_shadow.Menu())) {
            if (auto above = AllBlockingOpen(_shadow.Menu()); !above.empty()) {
                _above = std::move(above);
                _state = State::kAside;
                return;
            }
            ShowPage();
        }
    }

    void MenuShell::GiveBack()
    {
        const std::scoped_lock lock{ _lock };
        LeavePage(State::kClosed);
        _shadow.Reveal();
    }

    void MenuShell::Adopt()
    {
        const std::scoped_lock lock{ _lock };
        if (OStim::IsSceneRunning() && !OStimRules::AllowedWindowDuringScene(_viewName, _shadow.Menu())) {
            return;
        }
        if (!_ready && _shadow.Adoptable()) {
            // The page loads at the main menu as soon as Magelight has started its renderer there, a moment
            // after the menu is first presented, and takes the menu over then.
            SKSE::log::debug("[{}] {} is open as the game's own and the page has not loaded yet: it waits for its page", _viewName,
                _shadow.Menu());
            return;
        }
        if (!_ready || !_view || _state != State::kClosed || _adopting || !_shadow.Adoptable()) {
            return;
        }
        if (const auto above = OpenAbove(_shadow.Menu()); !above.empty()) {
            SKSE::log::debug("[{}] {} is open as the game's own under {}: left alone until that closes", _viewName, _shadow.Menu(), above);
            return;
        }
        if (Host::ExternalUIModeActive()) {
            SKSE::log::debug("[{}] another Magelight mod holds UI mode: deferring adopt of {}", _viewName, _shadow.Menu());
            bool schedule = false;
            {
                const std::scoped_lock retryLock{ g_adoptRetryLock };
                schedule = g_adoptRetries.insert(this).second;
            }
            if (schedule) {
                Frame::After(std::chrono::milliseconds(250), [this] {
                    {
                        const std::scoped_lock retryLock{ g_adoptRetryLock };
                        g_adoptRetries.erase(this);
                    }
                    const std::scoped_lock retryShellLock{ _lock };
                    if (!_ready || !_view || _state != State::kClosed || _adopting || !_shadow.Adoptable()) {
                        return;
                    }
                    Adopt();
                });
            }
            return;
        }
        if (!_client.Adopt()) {
            return;
        }
        SKSE::log::info("[{}] {} is open as the game's own: the page comes up in front of it, and the game's is hidden once the page has painted",
            _viewName, _shadow.Menu());
        // Set before the page is shown: its answer comes on another thread.
        _adopting = _opens + 1;
        ShowPage();
        if (_state != State::kPage) {
            _adopting = 0;  // the host would not give the page the keyboard, and ShowPage has said so
            return;
        }

        const auto open = _opens;
        Frame::After(std::chrono::seconds(3), [this, open] {
            const std::scoped_lock lock{ _lock };
            auto                   expected = open;
            if (!_adopting.compare_exchange_strong(expected, 0)) {
                return;  // painted, or given up already
            }
            SKSE::log::warn("[{}] the page has not painted three seconds on: the game's own {} stays", _viewName, _shadow.Menu());
            if (_opens == open && _state != State::kClosed) {
                LeavePage(State::kClosed);
                _above.clear();
            }
        });
    }

    // The page of a show that is taking an open menu over has painted: the game's movie is hidden now, and the
    // menu is the page's as if it had been built hidden. Game thread.
    void MenuShell::Adopted()
    {
        const std::scoped_lock lock{ _lock };
        const auto             open = _adopting.exchange(0);
        if (!open) {
            return;
        }
        if (_state == State::kPage && _opens == open && _shadow.Adopt()) {
            SKSE::log::debug("[{}] open #{}: the page has painted, and the game's own {} is hidden", _viewName, open, _shadow.Menu());
            return;
        }
        // The page went down before it painted (a menu opened above it, the host took the keyboard back) or the
        // menu has closed: with its movie in view the menu is the game's own, and the shell keeps out.
        SKSE::log::warn("[{}] open #{}: the page painted after it was taken down: {} stays the game's own", _viewName, open, _shadow.Menu());
        if (_opens == open && _state != State::kClosed) {
            LeavePage(State::kClosed);
            _above.clear();
        }
    }

    void MenuShell::LendKeys()
    {
        const std::scoped_lock lock{ _lock };
        if (_state == State::kPage) {
            _state = State::kLent;
            GiveUpKeys();
        }
    }

    void MenuShell::TakeKeys()
    {
        const std::scoped_lock lock{ _lock };
        if (_state != State::kLent) {
            return;
        }
        _state = State::kPage;
        MAGELIGHT_API::Result result{};
        {
            const std::scoped_lock holderLock{ g_holderLock };
            result = Host::RequestUIMode(_view, RequestFlags());
            if (result == MAGELIGHT_API::Result::Ok) {
                g_holder = this;
            }
        }
        if (result != MAGELIGHT_API::Result::Ok) {
            SKSE::log::warn("[{}] the host would not give the page the keyboard back ({}): the game's own {} is shown", _viewName,
                static_cast<int>(result), _shadow.Menu());
            LeavePage(State::kClosed);
            _shadow.Reveal();
        }
    }

    // Hides the page, if it is up (or shown empty while waiting to mount), and gives up the keyboard if it has it.
    void MenuShell::LeavePage(State a_next)
    {
        const std::scoped_lock lock{ _lock };
        const State            prev = _state;
        const bool             up = prev == State::kPage;
        const bool             drawn = prev == State::kLent || prev == State::kUnder || prev == State::kYielded;
        if (prev == State::kYielded) {
            StopYieldWatch();
        }
        _state = a_next;
        if (a_next == State::kClosed) {
            _adopting = 0;
        }
        if (up) {
            GiveUpKeys();
        }
        if (up || drawn || (a_next == State::kClosed && _view)) {
            Host::ShowView(_view, false);
        }
        if (a_next == State::kClosed && prev != State::kClosed) {
            if (_ready && _view) {
                if (const auto* api = Host::Api()) {
                    // The page draws nothing until its next show, which then starts from an empty page: the view
                    // is painted while hidden (data-ls-down), pausing animations so no stale frame flashes on reopen.
                    api->InteropCall(_view, "hide", "");
                }
            }
            _client.OnClosed();
        }
    }

    // Gives up the keyboard unless another shell's page (or standalone view) has it by now.
    void MenuShell::GiveUpKeys()
    {
        const std::scoped_lock holderLock{ g_holderLock };
        if (g_holder == this) {
            g_holder = nullptr;
        }
        Host::ReleaseUIMode(_view);
    }

    void MenuShell::StepAside()
    {
        const std::scoped_lock lock{ _lock };
        if (_state != State::kPage) {
            return;
        }
        LeavePage(State::kAside);
        ComeBackUnlessAbove();
    }

    void MenuShell::StepAsideFromUnder()
    {
        const std::scoped_lock lock{ _lock };
        if (_state != State::kUnder) {
            return;
        }
        SKSE::log::debug("[{}] overlay is no longer shadowed: stepping aside from under it", _viewName);
        LeavePage(State::kAside);
    }

    // The page is down with its menu open under it, and something is expected to happen to that menu: another
    // opens above it, or it closes. If neither has two seconds on, the page comes back — unless another menu
    // is already open above it or another Lodestar shell already holds UI mode.
    void MenuShell::ComeBackUnlessAbove()
    {
        const auto open = _opens;
        Frame::After(std::chrono::seconds(2), [this, open] {
            const std::scoped_lock lock{ _lock };
            if (_state != State::kAside || !_above.empty() || _opens != open) {
                return;
            }
            if (auto above = AllBlockingOpen(_shadow.Menu()); !above.empty()) {
                SKSE::log::debug("[{}] two seconds on, {} is open above {}: staying aside", _viewName,
                    above.front().c_str() ? above.front().c_str() : "", _shadow.Menu());
                _above = std::move(above);
                return;
            }
            {
                const std::scoped_lock holderLock{ g_holderLock };
                const auto             owner = Host::UIModeOwner();
                if ((g_holder && g_holder != this) || (owner != 0 && owner != _view) || Host::ExternalUIModeActive()) {
                    SKSE::log::debug("[{}] two seconds on, another view already holds UI mode: waiting again", _viewName);
                    if (g_holder && g_holder != this) {
                        const RE::BSFixedString other{ g_holder->_shadow.Menu() };
                        auto*                   ui = RE::UI::GetSingleton();
                        if (ui && ui->IsMenuOpen(other) && std::ranges::find(_above, other) == _above.end()) {
                            _above.push_back(other);
                            return;
                        }
                    }
                    ComeBackUnlessAbove();
                    return;
                }
            }
            SKSE::log::warn("[{}] the menu is still open with nothing above it two seconds on: back to the page", _viewName);
            ComeBack();
        });
    }

    void MenuShell::Update(const Json& a_message)
    {
        const std::scoped_lock lock{ _lock };
        if (_state == State::kPage) {
            if (_shadow.HideAgain()) {
                SKSE::log::debug("[{}] the game had shown its own {} again with the page up: hidden again", _viewName, _shadow.Menu());
            }
            const std::string text = a_message.dump(-1, ' ', false, Json::error_handler_t::replace);
            Host::Api()->InteropCall(_view, "update", text.c_str());
            SKSE::log::debug("[{}] update {}", _viewName, Logged(text));
        }
    }

    // The menus the page stepped aside for have closed. If the shadowed menu is still open under them, the
    // page comes back.
    void MenuShell::ComeBack()
    {
        const std::scoped_lock lock{ _lock };
        if (OStim::IsSceneRunning() && !OStimRules::AllowedWindowDuringScene(_viewName, _shadow.Menu())) {
            return;
        }
        auto*                  ui = RE::UI::GetSingleton();
        if ((_state == State::kAside || _state == State::kUnder) && _above.empty() && _shadow.Hidden() && ui &&
            ui->IsMenuOpen(_shadow.Menu())) {
            ShowPage();
        }
    }

    RE::BSEventNotifyControl MenuShell::ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
        RE::BSTEventSource<RE::MenuOpenCloseEvent>*)
    {
        if (!a_event) {
            return RE::BSEventNotifyControl::kContinue;
        }
        const std::string_view name = a_event->menuName.c_str() ? a_event->menuName.c_str() : "";
        const std::scoped_lock lock{ _lock };

        if (name == _shadow.Menu()) {
            if (!a_event->opening) {
                SKSE::log::debug("[{}] {} closed", _viewName, name);
                LeavePage(State::kClosed);
                _above.clear();
            } else if (!_shadow.Hidden() && !_shadow.OnReopen()) {
                // The game's own.
            } else if (OStim::IsSceneRunning() && !OStimRules::AllowedWindowDuringScene(_viewName, _shadow.Menu())) {
                // Blocked while an OStim scene is running (Core::OStim suppresses the underlying menu).
            } else {
                // Re-hide immediately if PostCreate / ProcessMessage(kShow) showed the movie again before
                // the shell enters WaitForPage, ShowLate, or kAside.
                if (_shadow.HideAgain()) {
                    SKSE::log::debug("[{}] the game had shown its own {} again on open: hidden again", _viewName, name);
                }
                if (!_ready) {
                    // Hidden before the page was ready (the main menu as the game starts, a conversation in the
                    // first seconds after a load): the page comes up when it is (OnReady). Magelight loads the pages
                    // of hidden views one after another after a load, a page a second or so, and the dialogue page
                    // was twenty seconds in; a view that is shown loads at once. The page draws nothing before its
                    // show, so the view is shown now, empty, to bring its page forward.
                    SKSE::log::debug("[{}] {} opened hidden before its page is ready: its page is loaded now, and comes up when it is",
                        _viewName, name);
                    Host::ShowView(_view, true);
                    WaitForPage();
                } else if (_over) {
                    Host::Api()->PostGameTask([](void* a_shell) { static_cast<MenuShell*>(a_shell)->ShowLate(); }, this);
                } else if (auto above = AllBlockingOpen(_shadow.Menu()); !above.empty()) {
                    SKSE::log::debug("[{}] {} opened under {}: waiting aside", _viewName, name,
                        above.front().c_str() ? above.front().c_str() : "");
                    _above = std::move(above);
                    _state = State::kAside;
                } else {
                    ShowPage();
                }
            }
        } else if (_state != State::kClosed) {
            if (a_event->opening) {
                auto*      ui = RE::UI::GetSingleton();
                const auto own = ui ? ui->GetMenu(_shadow.Menu()) : nullptr;
                const auto other = ui ? ui->GetMenu(a_event->menuName) : nullptr;
                const bool blocked = own && other &&
                    MenuShellRules::BlocksOpening(own->depthPriority, own->Modal(), other->depthPriority, other->Modal());
                if (TakesInput(a_event->menuName) && !blocked) {
                    if (std::ranges::find(_above, a_event->menuName) == _above.end()) {
                        _above.push_back(a_event->menuName);
                    }
                    if (_state == State::kUnder) {
                        // Already under a menu (the level-up menu's question): stays drawn.
                    } else if (_state == State::kPage &&
                               MenuShellRules::ShouldStayUnder(_stayUnder, name, !_stayUnderActive || _stayUnderActive())) {
                        SKSE::log::debug("[{}] {} opened above: the page stays drawn under it, without the keyboard", _viewName, name);
                        _state = State::kUnder;
                        GiveUpKeys();
                    } else {
                        LeavePage(State::kAside);
                    }
                }
            } else if (std::erase(_above, a_event->menuName) && _above.empty()) {
                // Closing an overlapping menu (e.g. Console, Barter, MessageBox) can cause the engine to re-show
                // the underlying movie on this tick before the deferred ComeBack task runs.
                if (_shadow.Hidden() && _shadow.HideAgain()) {
                    SKSE::log::debug("[{}] the game had shown its own {} again as {} closed: hidden again",
                        _viewName, _shadow.Menu(), name);
                }
                // Decided once the message queue has run: the game may be closing the shadowed menu too.
                Host::Api()->PostGameTask([](void* a_shell) { static_cast<MenuShell*>(a_shell)->ComeBack(); }, this);
            }
        } else if (_adopts && !a_event->opening && !_shadow.Hidden()) {
            // Another menu closed while the page is down. If it was open above a menu that is the game's own
            // (a message of the game's at the main menu), that menu can be taken over now.
            Host::Api()->PostGameTask([](void* a_shell) { static_cast<MenuShell*>(a_shell)->Adopt(); }, this);
        }
        return RE::BSEventNotifyControl::kContinue;
    }

    // Game thread (the host posts it there).
    void MenuShell::OnReady(MAGELIGHT_API::ViewId, void* a_shell)
    {
        auto&                  shell = *static_cast<MenuShell*>(a_shell);
        const std::scoped_lock lock{ shell._lock };
        shell._ready = true;
        auto* ui = RE::UI::GetSingleton();
        if (shell._state == State::kClosed && shell._shadow.Hidden() && ui && ui->IsMenuOpen(shell._shadow.Menu())) {
            if (OStim::IsSceneRunning() && !OStimRules::AllowedWindowDuringScene(shell._viewName, shell._shadow.Menu())) {
                Host::ShowView(shell._view, false);
                return;
            }
            auto above = AllBlockingOpen(shell._shadow.Menu());
            {
                const std::scoped_lock holderLock{ g_holderLock };
                if (g_holder && g_holder != &shell) {
                    const RE::BSFixedString holderMenu{ g_holder->_shadow.Menu() };
                    if (ui->IsMenuOpen(holderMenu) && std::ranges::find(above, holderMenu) == above.end()) {
                        above.push_back(holderMenu);
                    }
                }
            }
            if (!above.empty()) {
                SKSE::log::debug("[{}] the page is ready while {} is open above {}: waiting aside", shell._viewName,
                    above.front().c_str() ? above.front().c_str() : "", shell._shadow.Menu());
                Host::ShowView(shell._view, false);
                shell._above = std::move(above);
                shell._state = State::kAside;
            } else {
                SKSE::log::debug("[{}] the page is ready, and {} is open hidden for it: the page comes up", shell._viewName, shell._shadow.Menu());
                shell.ShowPage();
            }
        } else if (shell._adopts) {
            shell.Adopt();
        }
    }

    // A menu that opened hidden before its page was ready is the game's own again if the page is not ready
    // five seconds on. Game thread.
    void MenuShell::WaitForPage()
    {
        const auto open = _opens;
        Frame::After(std::chrono::seconds(5), [this, open] {
            const std::scoped_lock lock{ _lock };
            auto*                  ui = RE::UI::GetSingleton();
            if (_ready || _opens != open || _state != State::kClosed || !_shadow.Hidden() || !ui || !ui->IsMenuOpen(_shadow.Menu())) {
                return;
            }
            SKSE::log::warn("[{}] the page is not ready five seconds on: the game's own {} is shown", _viewName, _shadow.Menu());
            Host::ShowView(_view, false);  // shown empty to load its page (ProcessEvent)
            _shadow.Reveal();
        });
    }

    // Game thread. Every way UI mode ends comes here, the shell's own release too: that one finds the page
    // already left, since the state changes before the release is asked for.
    void MenuShell::OnUiModeLeft(MAGELIGHT_API::ViewId, bool a_refused, void* a_shell)
    {
        auto&                  shell = *static_cast<MenuShell*>(a_shell);
        const std::scoped_lock lock{ shell._lock };
        if (shell._state != State::kPage) {
            return;
        }
        {
            const std::scoped_lock holderLock{ g_holderLock };
            if (g_holder == &shell) {
                g_holder = nullptr;
            }
        }
        if (a_refused) {
            shell._adopting = 0;
            shell.LeavePage(State::kClosed);
            SKSE::log::warn("[{}] the page did not get the keyboard: the game's own {} is shown", shell._viewName, shell._shadow.Menu());
            shell._shadow.Reveal();
        } else {
            Host::ShowView(shell._view, false);
            // Escape, the pad's B or a load screen. The game may ask before it closes the menu (leaving an
            // alchemy lab), and the answer may be no: the page is aside until the menu has closed.
            shell._state = State::kAside;
            SKSE::log::debug("[{}] UI mode ended in the host: closing {}", shell._viewName, shell._shadow.Menu());
            shell._client.Close();
            shell.ComeBackUnlessAbove();
        }
    }

    // Game thread. When ToggleMenus (`tm`) hides all UI, release Magelight UIMode and reveal the native menu
    // (which Skyrim draws completely invisible while still accepting blind Console typing). When `tm` shows
    // menus again, an adopting shell (e.g. Console) seamlessly re-adopts the open menu.
    void MenuShell::OnMenusHidden(bool a_hidden, void* a_shell)
    {
        auto&                  shell = *static_cast<MenuShell*>(a_shell);
        const std::scoped_lock lock{ shell._lock };
        if (a_hidden) {
            auto*      ui = RE::UI::GetSingleton();
            const bool menuOpen = ui && ui->IsMenuOpen(shell._shadow.Menu());
            if (MenuShellRules::ShouldRevealOnMenusHidden(shell._state != State::kClosed, menuOpen, shell._shadow.Hidden())) {
                SKSE::log::debug("[{}] menus hidden (tm): releasing page and handing back {}", shell._viewName, shell._shadow.Menu());
                shell.LeavePage(State::kClosed);
                shell._above.clear();
                shell._shadow.Reveal();
            }
        } else if (shell._adopts) {
            shell.Adopt();
        }
    }

    // Game thread. Another Magelight mod (e.g. SkyrimNet) requested UI mode while this view held it.
    void MenuShell::OnFocusDenied(MAGELIGHT_API::ViewId, const char* a_requester, void* a_shell)
    {
        auto&                  shell = *static_cast<MenuShell*>(a_shell);
        const std::scoped_lock lock{ shell._lock };
        if (!shell._yieldable || shell._state != State::kPage) {
            return;
        }
        SKSE::log::info("[{}] yielding UI mode to '{}'", shell._viewName, a_requester && *a_requester ? a_requester : "another mod");
        shell.EnterYield(true);
    }

    std::uint32_t MenuShell::RequestFlags() const
    {
        return MenuShellRules::UIModeFlags(_yieldable, Host::SupportsPolledKeys());
    }

    void MenuShell::YieldForOverlays()
    {
        const std::scoped_lock lock{ _lock };
        if (!_yieldable || _state != State::kPage) {
            return;
        }
        SKSE::log::info("[{}] yielding UI mode for mod overlays", _viewName);
        EnterYield(false);
    }

    void MenuShell::EnterYield(bool a_forMagelightMod)
    {
        const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        _state = State::kYielded;
        _sawExternalUi = false;
        _yieldHiddenForMod = a_forMagelightMod;
        _yieldResumeQueued.store(false);
        _yieldedAtMs.store(nowMs);
        _yieldListening.store(true);

        // Tell the page it has yielded so it hides its plates and shows only the unobtrusive return banner.
        if (const auto* api = Host::Api(); api && _view) {
            api->InteropCall(_view, "update", "{\"yielded\":true}");
        }
        if (a_forMagelightMod) {
            Host::ShowView(_view, false);
        }
        GiveUpKeys();

        if (!_yieldWatchActive) {
            Frame::Use(_yieldTick);
            _yieldWatchActive = true;
        }
        if (!_yieldSinkActive) {
            _yieldSinkActive = true;
            if (!_yieldSinkRegistered) {
                if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
                    devices->AddEventSink(&_yieldSink);
                    _yieldSinkRegistered = true;
                }
            }
        }
    }

    void MenuShell::StopYieldWatch()
    {
        _yieldListening.store(false);
        _yieldResumeQueued.store(false);
        _yieldHiddenForMod = false;
        _sawExternalUi = false;
        if (_yieldWatchActive) {
            Frame::Unuse(_yieldTick);
            _yieldWatchActive = false;
        }
        if (_yieldSinkActive) {
            _yieldSinkActive = false;
            if (const auto* api = Host::Api()) {
                api->PostGameTask(
                    [](void* a_shell) {
                        auto&                  shell = *static_cast<MenuShell*>(a_shell);
                        const std::scoped_lock lock{ shell._lock };
                        if (!shell._yieldSinkActive && shell._yieldSinkRegistered) {
                            if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
                                devices->RemoveEventSink(&shell._yieldSink);
                            }
                            shell._yieldSinkRegistered = false;
                        }
                    },
                    this);
            } else if (_yieldSinkRegistered) {
                if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
                    devices->RemoveEventSink(&_yieldSink);
                }
                _yieldSinkRegistered = false;
            }
        }
    }

    void MenuShell::OnYieldFrame()
    {
        const std::scoped_lock lock{ _lock };
        if (_state != State::kYielded) {
            StopYieldWatch();
            return;
        }
        auto* ui = RE::UI::GetSingleton();
        if (!ui || !ui->IsMenuOpen(_shadow.Menu()) || !_shadow.Hidden()) {
            LeavePage(State::kClosed);
            return;
        }
        const bool external = Host::ExternalUIModeActive();
        if (external) {
            _sawExternalUi = true;
            _yieldHiddenForMod = true;
            Host::ShowView(_view, false);
            return;
        }
        if (_sawExternalUi) {
            SKSE::log::info("[{}] external Magelight overlay closed: resuming", _viewName);
            ResumeFromYield();
            return;
        }
        if (_yieldHiddenForMod) {
            const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            if (nowMs - _yieldedAtMs.load() >= 350) {
                // The other mod did not queue its RequestUIMode (got Busy on press 1): show the unobtrusive
                // "Mod overlays active" bar while keeping UI mode released so its next hotkey press succeeds.
                _yieldHiddenForMod = false;
                Host::ShowView(_view, true);
            }
        }
    }

    void MenuShell::ResumeFromYield()
    {
        const std::scoped_lock lock{ _lock };
        if (_state != State::kYielded) {
            return;
        }
        StopYieldWatch();
        auto* ui = RE::UI::GetSingleton();
        if (!ui || !ui->IsMenuOpen(_shadow.Menu()) || !_shadow.Hidden()) {
            LeavePage(State::kClosed);
            return;
        }
        if (Host::ExternalUIModeActive()) {
            EnterYield(true);
            return;
        }
        SKSE::log::info("[{}] returning from mod overlays", _viewName);
        ShowPage();
    }

    RE::BSEventNotifyControl MenuShell::YieldResumeSink::ProcessEvent(RE::InputEvent* const* a_event,
        RE::BSTEventSource<RE::InputEvent*>*)
    {
        if (!a_event || !_shell._yieldListening.load() || Host::ExternalUIModeActive()) {
            return RE::BSEventNotifyControl::kContinue;
        }
        const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        if (nowMs - _shell._yieldedAtMs.load() < 300) {
            return RE::BSEventNotifyControl::kContinue;
        }
        for (const RE::InputEvent* event = *a_event; event; event = event->next) {
            const auto* button = event->AsButtonEvent();
            if (!button || !button->IsDown()) {
                continue;
            }
            const auto device = button->GetDevice();
            const bool isKeyboard = device == RE::INPUT_DEVICE::kKeyboard;
            const bool isGamepad = device == RE::INPUT_DEVICE::kGamepad;
            if ((isKeyboard || isGamepad) && MenuShellRules::IsYieldResumeButton(isGamepad, button->GetIDCode())) {
                if (!_shell._yieldResumeQueued.exchange(true)) {
                    if (const auto* api = Host::Api()) {
                        api->PostGameTask([](void* a_shell) { static_cast<MenuShell*>(a_shell)->ResumeFromYield(); }, &_shell);
                    }
                }
                break;
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }

    // Page thread: logging and Magelight calls only.
    void MenuShell::OnPageThread(MAGELIGHT_API::ViewId, const char* a_argument, void* a_shell)
    {
        auto&                  shell = *static_cast<MenuShell*>(a_shell);
        const std::string_view argument = a_argument ? a_argument : "";
        if (argument.starts_with("painted|")) {
            SKSE::log::debug("[{}] open #{}: painted {:.1f} ms after the menu was built", shell._viewName, argument.substr(8),
                shell._shadow.MsSinceBuilt());
            if (const auto adopting = shell._adopting.load(); adopting && argument.substr(8) == std::to_string(adopting)) {
                Host::Api()->PostGameTask([](void* a_adopter) { static_cast<MenuShell*>(a_adopter)->Adopted(); }, &shell);
            }
            return;
        }
        auto* posted = new Posted{ &shell, std::string{ argument } };
        if (Host::Api()->PostGameTask(
                [](void* a_posted) {
                    const std::unique_ptr<Posted> p{ static_cast<Posted*>(a_posted) };
                    p->shell->OnMessage(p->message);
                },
                posted) != MAGELIGHT_API::Result::Ok) {
            delete posted;
        }
    }

    void MenuShell::OnMessage(std::string_view a_message)
    {
        const std::scoped_lock lock{ _lock };
        if (_state != State::kPage) {
            return;  // sent before the page was taken down
        }
        SKSE::log::debug("[{}] the page says \"{}\"", _viewName, a_message);
        if (a_message == "close") {
            _client.Close();
        } else {
            _client.OnPage(a_message);
        }
    }
}
