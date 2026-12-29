#pragma once

// The takeover service (docs/design/01-surface-map.md, sections 1.3 and 6.1). One mechanism so far, "shadow":
// the game's own menu opens as usual but hidden, and a Lodestar page stands in front of it and drives it
// through the callbacks its movie would have called. The engine keeps doing the pausing, the menu stack and
// the open and close events other mods listen for.
namespace Lodestar::Core
{
    // One engine menu Lodestar shadows. Make it a static of the surface that owns the menu: once another
    // plugin has put its own builder on top of Lodestar's, the engine can reach this object for good.
    class Shadow
    {
    public:
        // Asked each time the engine builds the menu, on the thread it builds it on (its input job's, not the
        // main thread), with the menu just built: hide this one? Atomics, Magelight calls and what the engine
        // has just put in the menu only.
        using WantsFn = bool (*)(RE::IMenu& a_built);

        explicit constexpr Shadow(std::string_view a_menu) :
            _menu(a_menu)
        {}

        // Puts a_builder in the engine's menu table in place of the game's. a_builder is a plain function of
        // the surface's that returns this object's Build(): the engine's table holds a bare function pointer.
        // Game thread. False when the engine has no such menu.
        bool Install(RE::UI::Create_t* a_builder, WantsFn a_wants);

        // Gives the table back the game's builder, and shows the game's menu again if it is open and hidden.
        // If another plugin's builder sits on top by now, Lodestar's stays and only passes the call through.
        // Game thread.
        void Remove();

        // What the surface's builder returns. The thread the engine builds menus on.
        [[nodiscard]] RE::IMenu* Build();

        [[nodiscard]] std::string_view Menu() const { return _menu; }

        // The menu built last was hidden for a page.
        [[nodiscard]] bool Hidden() const { return _hidden; }

        // Milliseconds since the engine last built the menu, for the open timings.
        [[nodiscard]] double MsSinceBuilt() const;

        // Shows the game's own movie again: the menu is the vanilla one from here on.
        void Reveal();

        // Hides the movie again if the engine has shown it since: the Dialogue Menu shows its own when a menu
        // opened from it (the trade window) closes. True when it had been shown. Game thread.
        // Does nothing while the surface holds the movie shown (HoldShown).
        bool HideAgain();

        // The surface shows part of the movie on purpose while a_held (the character menu's Sculpt, where only
        // the movie can draw skee's head picture): HideAgain leaves it alone. Any thread.
        void               HoldShown(bool a_held) { _heldShown = a_held; }
        [[nodiscard]] bool HeldShown() const { return _heldShown; }

        // Re-evaluates Wants() and hides the movie when a kAlwaysOpen menu (such as Console) opens again without
        // RE::UI calling Build(). Normal menus return false so Build()'s decision stands.
        [[nodiscard]] bool OnReopen();

        // Calls one of the callbacks the menu's movie calls on the engine, with a_arguments as the movie would
        // pass them. False when the menu is not open.
        bool Call(const char* a_callback, std::span<const RE::GFxValue> a_arguments = {});

        // The menu is open with its movie in view while this is installed: it was built before Install (the
        // main menu, which the game opens before any plugin is told its data is loaded), or Wants said no
        // when it was built. Game thread.
        [[nodiscard]] bool Adoptable() const;

        // Hides the movie of a menu that is Adoptable, as Build would have: the menu is a page's from here on,
        // as if it had been built hidden. False, and nothing done, when it is not Adoptable. Game thread.
        bool Adopt();

    private:
        bool HideIfWanted(RE::IMenu& a_menu);

        std::string_view          _menu;
        RE::UI::Create_t*         _builder = nullptr;   // Lodestar's
        RE::UI::Create_t*         _original = nullptr;  // the one it replaced
        WantsFn                   _wants = nullptr;
        std::atomic_bool          _active{ false };
        std::atomic_bool          _hidden{ false };
        std::atomic_bool          _heldShown{ false };
        std::atomic<std::int64_t> _builtUs{ 0 };
    };
}
