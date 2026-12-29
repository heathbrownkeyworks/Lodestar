#pragma once

#include <optional>
#include <utility>

#include "MagelightUI_Mod.h"
#include "core/Settings.h"

// Lodestar's one registration with Magelight UI, and what every Lodestar page is told by Core.
// Everything here is for the game thread.
//
// A channel name goes one way only. The host hands a message sent with InteropCall on a name the plugin
// listens on (RegisterJSListenerEx) to no handler the page subscribed, so it is lost without an error.
// Core's own names: "core" from the page (its "ready") and "layout" from it (the room its parts take, kept for
// Layouts), "theme" to the page.
namespace Lodestar::Core::Host
{
    // Finds Magelight UI and registers Lodestar with it. False, with the reason logged, when it is missing
    // or too old: no surface can run then. Call once, at kDataLoaded.
    bool Acquire();

    // The host's functions. Null until Acquire succeeded.
    [[nodiscard]] const MAGELIGHT_API::MagelightApi4* Api();

    // Lodestar's id with the host, for the calls that take one. 0 until Acquire succeeded.
    [[nodiscard]] MAGELIGHT_API::ModId Id();

    // What a view's owner hears, on the game thread. Either may be null.
    struct ViewEvents
    {
        // The view's page has mounted: after the first load, and again whenever the host replaced the page.
        // The page has just been sent the theme; send it its state.
        void (*ready)(MAGELIGHT_API::ViewId a_view, void* a_user) = nullptr;

        // The view no longer has UI mode. a_refused: it never had it, the host turned the request down.
        // Otherwise every way out: Escape, the pad's B, a load screen, and Lodestar's own release.
        void (*uiModeLeft)(MAGELIGHT_API::ViewId a_view, bool a_refused, void* a_user) = nullptr;

        // The game's menus were hidden or shown via ToggleMenus (console `tm`, RE::UI::IsShowingMenus).
        // Delivered on the game thread on each transition.
        void (*menusHidden)(bool a_hidden, void* a_user) = nullptr;

        // Another Magelight mod asked for UI mode while this view held it (Event::FocusDenied).
        // Delivered on the game thread.
        void (*focusDenied)(MAGELIGHT_API::ViewId a_view, const char* a_requester, void* a_user) = nullptr;

        void* user = nullptr;
    };

    // True while the game is drawing menus (false while ToggleMenus / `tm` is hiding all UI).
    [[nodiscard]] bool MenusShowing();

    // Sets a view's desired visibility. While MenusShowing() is false (`tm`), the host view stays hidden
    // until menus are shown again. Any thread.
    void ShowView(MAGELIGHT_API::ViewId a_view, bool a_show);

    // Checks RE::UI::IsShowingMenus() and immediately hides or restores Lodestar views on transitions.
    // Game thread.
    void SyncMenusVisible();

    // Centralized UI-mode ownership shared by MenuShell and standalone interactive views (such as Map::Finder).
    // RequestUIMode tracks the active owner and suppresses stale async UIModeExited callbacks from prior releases;
    // ReleaseUIMode only releases if a_view is still the current owner so a closing view cannot drop another
    // view's active UI mode.
    [[nodiscard]] MAGELIGHT_API::Result RequestUIMode(MAGELIGHT_API::ViewId a_view, std::uint32_t a_flags);
    void                                ReleaseUIMode(MAGELIGHT_API::ViewId a_view);
    [[nodiscard]] MAGELIGHT_API::ViewId UIModeOwner();
    // True when a view belonging to another Magelight mod (not Lodestar) currently holds UI mode.
    [[nodiscard]] bool ExternalUIModeActive();
    // True when the Magelight host supports kUIModeFlagPassPolledKeys (1.8.0+).
    [[nodiscard]] bool SupportsPolledKeys();

    // Creates the view whose page is Data\Magelight\Lodestar\views\<a_name>\index.html. 0, with the reason
    // logged, when the host refused it. a_page names the page's folder when it is not the view's own name:
    // several views can show one page.
    MAGELIGHT_API::ViewId CreateView(const char* a_name, MAGELIGHT_API::Layer a_layer,
        const MAGELIGHT_API::MagelightMod::ViewOpts& a_options, const ViewEvents& a_events, const char* a_page = nullptr);

    // The last "layout" message each view's page sent (docs/contracts/widgets.md): the room its parts take, a
    // JSON array as text, by the view's name. Views that have sent none are not in it. Any thread.
    [[nodiscard]] std::map<std::string, std::string, std::less<>> Layouts();

    // Counts the layout messages that changed what Layouts returns, so a reader can tell it has something new.
    // Any thread.
    [[nodiscard]] std::uint64_t LayoutsChanged();

    // Sends the current theme, UI scale, HUD shifts and session token to a_view (e.g. before showing a
    // view that may be waking from hibernation, so theme/scale land ahead of the first show message).
    void SendTheme(MAGELIGHT_API::ViewId a_view);

    // The theme every page draws in. Pages already up are told at once.
    void SetTheme(std::string a_theme);

    // The UI scale every page draws at (Core::kUiScale). Pages already up are told at once.
    void SetScale(double a_scale);

    // How far the player has moved each of Lodestar's HUD parts from where its page puts it, in full units, by
    // the part's name as its layout names it (docs/contracts/widgets.md, "Parts"): a JSON object of name to
    // [dx, dy]. Sent to every page with the theme, as "shift". Pages already up are told at once if it changed.
    void SetShifts(Json a_shifts);

    // The shift of the part a_name, or nullopt when it has none: for a part its page does not move itself (the
    // compass, whose view the plugin moves).
    [[nodiscard]] std::optional<std::pair<double, double>> ShiftOf(std::string_view a_name);

    // Counts the changes SetShifts made, so a reader can tell it has something new.
    [[nodiscard]] std::uint64_t ShiftsChanged();
}
