#pragma once

#include "core/Host.h"

namespace Lodestar::Core
{
    // A click-through view on the HUD layer for one thing the game would draw on its HUD: shown while it has
    // something to draw and hidden when it has not, so an idle one costs nothing.
    //
    // What the game shows reaches a surface on whichever thread the game shows it, so Show, Hide and Ready
    // are for any thread. Make it a static of the surface.
    class HudView
    {
    public:
        // The page is Data\Magelight\Lodestar\views\<a_name>\index.html. When a_hibernateMs is non-zero,
        // Magelight releases the view's GPU render target and page tiles after it stays hidden that long.
        HudView(const char* a_name, const MAGELIGHT_API::MagelightMod::ViewOpts& a_options, std::uint32_t a_hibernateMs = 0) :
            _name(a_name), _options(a_options), _hibernateMs(a_hibernateMs)
        {}

        // Creates the view, hidden, the first time it is called. False when the host refused it. Game thread.
        bool Create();

        // Has a_heard called with what the page sends on a_channel, on Magelight's page thread. Once for each
        // channel, after Create. Game thread.
        void Listen(const char* a_channel, MAGELIGHT_API::JsListenerFn4 a_heard);

        // Has a_callback called on the game thread whenever the page finishes mounting. Set before Create or Wake.
        void OnReadyDo(void (*a_callback)());

        // Has a_callback called on the game thread whenever ToggleMenus (`tm`) hides or restores menus.
        void OnMenusHiddenDo(void (*a_callback)(bool));

        // Brings an unready view to the front of Magelight's staggered page loader by showing it empty until it
        // mounts (same mechanism as MenuShell). No-op once Ready() or already woken.
        void Wake();

        // The page has mounted: Show would reach it.
        [[nodiscard]] bool Ready() const;

        // The host's id of the view, for the host's own calls about it. 0 before Create.
        [[nodiscard]] MAGELIGHT_API::ViewId Id() const;

        // Sends the page a_text on a_channel and shows the view if it is hidden. False when the page cannot
        // draw it (no view, or its page has not mounted): the caller then leaves the drawing to the game.
        // What was sent last is sent again if the host replaces the page while the view is shown.
        bool Show(const char* a_channel, std::string a_text);

        // Like Show, but when the view exists and is not yet mounted (e.g. deferred or hibernated), queues
        // the payload and wakes the view immediately so OnReady displays it without falling back to vanilla.
        bool ShowOrWake(const char* a_channel, std::string a_text);

        // Sends the shown page a_text on a_channel, without keeping it to send again and without showing the
        // view: a word for the page about what it already shows. False when the view is not shown.
        bool Send(const char* a_channel, const char* a_text);

        // Hides the view, and sends the page an empty text on the last channel so nothing stale is on it
        // when it is shown again.
        void Hide();

    private:
        static void OnReady(MAGELIGHT_API::ViewId, void* a_view);
        static void OnMenusHidden(bool a_hidden, void* a_view);

        const char*                                 _name;
        const MAGELIGHT_API::MagelightMod::ViewOpts _options;
        std::uint32_t                               _hibernateMs = 0;

        mutable std::mutex                  _lock;
        const MAGELIGHT_API::MagelightApi4* _api = nullptr;
        MAGELIGHT_API::ViewId               _view = 0;
        bool                                _ready = false;  // the page has mounted
        bool                                _shown = false;
        bool                                _woken = false;  // shown empty to load ahead of the stagger queue
        void                              (*_onReady)() = nullptr;
        void                              (*_onMenusHidden)(bool) = nullptr;
        const char*                         _channel = nullptr;  // of what the page shows now
        std::string                         _text;
    };
}
