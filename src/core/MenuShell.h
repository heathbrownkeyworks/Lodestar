#pragma once

#include <chrono>

#include "core/Frame.h"
#include "core/Host.h"
#include "core/Settings.h"
#include "core/Takeover.h"

namespace Lodestar::Core
{
    // The menu shell (docs/design/01-surface-map.md, section 4): what every Lodestar menu page needs around it.
    // It puts the page in front of a shadowed engine menu when that menu opens, gives it the keyboard and the
    // pad, and takes both back when the menu closes. Escape, the pad's B and load screens end it through the
    // host. When the host will not give the page the keyboard, the game's own menu is shown instead.
    //
    // Channels: "show" to the page, each time it comes up, with all it needs to draw from nothing:
    //   { "open": <count>, "keys": <InputMap::MenuKeys>, "state": <Client::State> }
    // "update" to the page: whatever the client sends while the page is up (Update).
    // "hide" to the page, with no text: its menu closed. The page draws nothing until its next "show".
    // "menu" from the page: "painted|<count>" two frames after a show, "close", and anything else for the client.
    //
    // Make it a static of the surface. Three threads come through it: the game thread, the thread the engine's
    // input job runs on (menu events) and Magelight's page thread (the page's messages).
    class MenuShell final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
    {
    public:
        // The surface's side. Called with the shell's lock held, on the game thread unless it says otherwise.
        class Client
        {
        public:
            // What the page draws from. Also called on the engine's input thread: no game state that thread
            // may not read.
            [[nodiscard]] virtual Json State() { return Json::object(); }

            // A message from the page that is not the shell's own.
            virtual void OnPage(std::string_view a_message) = 0;

            // Close the engine menu: the player left the page.
            virtual void Close() = 0;

            // The shadowed engine menu closed or was hidden via ToggleMenus (`tm`). Override to release any
            // auxiliary state (such as ControlMap::AllowTextInput) that must not outlive an external close.
            virtual void OnClosed() {}

            // Only for a shell made with a_adopts: the page is about to come up in front of a menu that is
            // open as the game's own (MenuShell::Adopt). The client gets the menu ready as its Shadow's WantsFn
            // would have when the menu was built. False keeps the menu the game's.
            [[nodiscard]] virtual bool Adopt() { return true; }

        protected:
            ~Client() = default;
        };

        // How the page gets the pad.
        enum class Pad
        {
            kKeys,     // typed as keys: the d-pad and left stick are the arrows, A is Enter, B is Escape
            kActions,  // as actions, for a page that needs the buttons no key stands for (X, Y, the shoulders)
        };

        // a_page names the page's folder when it is not the view's own name: menus that share a page.
        // a_over is for a menu that opens over other menus (the message box): the pages of those step aside
        // when it opens, and its own comes up on the game thread once they have, so the keyboard passes from
        // them to it whatever order the shells hear of the menu in. Its Client::State is then only ever
        // called on the game thread.
        // a_adopts is for a menu the game can have open before its page can be shown (the main menu, which is
        // up before Lodestar starts): the shell then takes the open menu over once the page is ready (Adopt).
        // Every other shell leaves a menu that opened as the game's own alone until it closes.
        // The pages of shells made with a_over or a_adopts load and draw at the main menu as well.
        MenuShell(const char* a_view, Shadow& a_shadow, Client& a_client, Pad a_pad = Pad::kKeys, const char* a_page = nullptr,
            bool a_over = false, bool a_adopts = false) :
            _viewName(a_view), _page(a_page), _shadow(a_shadow), _client(a_client), _pad(a_pad), _over(a_over), _adopts(a_adopts)
        {}

        // Creates the page's view (once) and starts listening for menus. Game thread. False when the host
        // refused the view.
        bool Start();

        // Stops listening and takes the page down. An open menu stays open: reveal it or close it. Game thread.
        void Stop();

        // The page has mounted and can be shown. Any thread: this is what a Shadow's WantsFn asks.
        [[nodiscard]] bool Ready() const { return _ready; }

        // The page loads and draws at the main menu (Start marked the view so), so a menu built before the
        // page is ready can be hidden at once: the page comes up as soon as it is ready. Any thread.
        [[nodiscard]] bool LoadsAtMainMenu() const { return _mainMenuPage; }

        // The client is about to have the game open a menu above this one: the page gives up the keyboard and
        // hides first. If no menu has opened two seconds later, the page comes back. (A menu that opens above
        // the page unasked gets the same treatment when it opens.) Game thread.
        void StepAside();

        // When a_menu opens above the page (the level-up menu above the skills), the page stays drawn under it
        // and gives up only the keyboard, as it does under any other menu that opens above while it is there.
        // If a_active is supplied, the page stays drawn only while that overlay menu is actively shadowed.
        // It comes back when they have all closed. Set before Start.
        void StayUnder(std::string_view a_menu, bool (*a_active)() = nullptr)
        {
            _stayUnder = a_menu;
            _stayUnderActive = a_active;
        }

        // If the page is currently drawn under an overlay (State::kUnder) that has fallen back to the game's own
        // menu, hide the page (State::kAside) while keeping _above so ComeBack() still runs once it closes.
        void StepAsideFromUnder();

        // Marks a shell (MainMenu) as yieldable to external mod overlays (Community Shaders, ENB, SkyrimNet
        // and other Magelight UI mods): requests UI mode with NoTextEntry + PassPolledKeys, yields automatically
        // on FocusDenied, and supports YieldForOverlays(). Set before Start.
        void SetYieldable(bool a_yieldable) { _yieldable = a_yieldable; }

        // Releases Magelight UI mode so external overlays (Community Shaders ImGui, ENB, SkyrimNet, etc.) can
        // open and receive full keyboard/mouse input at the Main Menu. Resumes automatically when another
        // Magelight mod closes, or when the player presses Escape / Gamepad B. Game thread.
        void YieldForOverlays();

        // True while the shell has yielded UI mode to external mod overlays. Safe from any thread.
        [[nodiscard]] bool Yielded() const noexcept { return _yieldListening.load(std::memory_order_relaxed); }

        // Sends the page something more while it is up: an answer to what it asked for. Dropped when the page
        // is not up. Game thread.
        void Update(const Json& a_message);

        // The open menu is the game's own from here on: the page goes and the game's movie comes into view.
        // Game thread.
        void GiveBack();

        // The game is about to read a press itself (a key to bind): the page stays up and gives up the
        // keyboard and the pad, which the host keeps from the game while a page has them. Nothing the page
        // says is heard and nothing is sent to it until TakeKeys. Game thread.
        void LendKeys();

        // The page takes back what LendKeys gave up. Game thread.
        void TakeKeys();

        // Takes over a menu that is open as the game's own (Shadow::Adoptable): the page comes up in front of
        // it as it would have had the shell seen the menu open, and the game's movie is hidden once the page
        // says it has painted, so the game's menu is on screen until the page is. Nothing is done unless the
        // page is ready, the client agrees (Client::Adopt) and no menu that takes the player's keys is open.
        // When the host will not give the page the keyboard, or the page has not painted three seconds on,
        // the page goes down and the menu stays the game's own. A shell made with a_adopts calls this itself
        // when its page becomes ready and when another menu closes; its surface calls it once it has
        // installed its Shadow. Game thread.
        void Adopt();

        RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
            RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override;

    private:
        enum class State
        {
            kClosed,  // the menu is not open, or it is the game's own and the shell keeps out
            kPage,    // the page is up and has the keyboard
            kAside,   // the page is down with the menu still open under it: it stepped aside for a menu that
                      // opened above, or the player left it and the menu has yet to close
            kLent,    // the page is up without the keyboard: the game is reading a press (LendKeys)
            kUnder,   // the page is drawn, without the keyboard, under a menu that opened above (StayUnder)
            kYielded  // the page released UI mode for external mod overlays (Community Shaders, SkyrimNet, etc.)
        };

        class YieldTick final : public Frame::Tick
        {
        public:
            explicit YieldTick(MenuShell& a_shell) : _shell(a_shell) {}
            void OnFrame() override { _shell.OnYieldFrame(); }

        private:
            MenuShell& _shell;
        };

        class YieldResumeSink final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            explicit YieldResumeSink(MenuShell& a_shell) : _shell(a_shell) {}
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event,
                RE::BSTEventSource<RE::InputEvent*>*) override;

        private:
            MenuShell& _shell;
        };

        [[nodiscard]] std::uint32_t RequestFlags() const;
        void        ShowPage();
        void        ShowLate();
        void        LeavePage(State a_next);
        void        GiveUpKeys();
        void        ComeBack();
        void        ComeBackUnlessAbove();
        void        EnterYield(bool a_forMagelightMod);
        void        OnYieldFrame();
        void        ResumeFromYield();
        void        StopYieldWatch();
        void        OnMessage(std::string_view a_message);
        void        Adopted();
        void        WaitForPage();
        static void OnReady(MAGELIGHT_API::ViewId, void* a_shell);
        static void OnUiModeLeft(MAGELIGHT_API::ViewId, bool a_refused, void* a_shell);
        static void OnMenusHidden(bool a_hidden, void* a_shell);
        static void OnFocusDenied(MAGELIGHT_API::ViewId, const char* a_requester, void* a_shell);
        static void OnPageThread(MAGELIGHT_API::ViewId, const char* a_argument, void* a_shell);

        const char* _viewName;
        const char* _page;
        Shadow&     _shadow;
        Client&     _client;
        Pad         _pad;
        bool        _over;
        bool        _adopts;
        bool        _yieldable = false;
        std::string_view _stayUnder;
        bool (*_stayUnderActive)() = nullptr;

        MAGELIGHT_API::ViewId _view = 0;  // game thread, written once in Start
        std::atomic_bool      _ready{ false };
        std::atomic_bool      _mainMenuPage{ false };

        std::recursive_mutex           _lock;  // recursive: a client called under it calls back in
        State                          _state = State::kClosed;
        std::uint32_t                  _opens = 0;
        std::vector<RE::BSFixedString> _above;  // the menus the page stepped aside for that are still open

        YieldTick                             _yieldTick{ *this };
        YieldResumeSink                       _yieldSink{ *this };
        bool                                  _yieldWatchActive = false;
        bool                                  _yieldSinkActive = false;
        bool                                  _yieldSinkRegistered = false;
        bool                                  _yieldHiddenForMod = false;
        bool                                  _sawExternalUi = false;
        std::atomic_bool                      _yieldListening{ false };
        std::atomic_bool                      _yieldResumeQueued{ false };
        std::atomic<std::int64_t>             _yieldedAtMs{ 0 };

        // The count of the show that is taking over an open menu (Adopt) and has yet to paint; 0 when none is.
        std::atomic<std::uint32_t> _adopting{ 0 };
    };
}
