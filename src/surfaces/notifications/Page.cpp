#include <deque>

#include "surfaces/notifications/Page.h"

#include "core/Host.h"

namespace Lodestar::Notifications::Page
{
    namespace
    {
        constexpr std::size_t kMaxPending = 64;

        struct PendingLine
        {
            std::string kind;
            std::string text;
        };

        // Lines reach Push on whichever thread the game shows them, and the page's "idle" arrives on
        // Magelight's page thread, so everything below is guarded. In particular a late "idle" must not hide
        // the view under a line that has just been sent.
        std::mutex                          g_lock;
        const MAGELIGHT_API::MagelightApi4* g_api = nullptr;
        MAGELIGHT_API::ViewId               g_view = 0;
        std::uint32_t                       g_seq = 0;
        bool                                g_shown = false;
        bool                                g_ready = false;  // the page has mounted
        std::string                         g_settings;
        std::deque<PendingLine>             g_pending;

        // Game thread, each time the page has mounted.
        void OnReady(MAGELIGHT_API::ViewId, void*)
        {
            std::scoped_lock lock(g_lock);
            g_ready = true;
            if (!g_settings.empty()) {
                g_api->InteropCall(g_view, "settings", g_settings.c_str());
            }
            if (!g_pending.empty()) {
                if (Core::Host::MenusShowing()) {
                    if (!g_shown) {
                        Core::Host::ShowView(g_view, true);
                        g_shown = true;
                    }
                    const std::size_t count = g_pending.size();
                    for (const auto& line : g_pending) {
                        const std::string message = std::format("{}|{}|{}", ++g_seq, line.kind, line.text);
                        g_api->InteropCall(g_view, "notify", message.c_str());
                    }
                    SKSE::log::debug("[notifications] flushed {} early notification(s) on ready", count);
                }
                g_pending.clear();
            }
        }

        // Page thread: Magelight calls only, nothing from RE::. The page sends the number of the last line
        // it was given once its window has closed and nothing is left to draw.
        void OnIdle(MAGELIGHT_API::ViewId, const char* a_argument, void*)
        {
            const std::string_view argument = a_argument ? a_argument : "";
            std::uint32_t          seq = 0;
            if (std::from_chars(argument.data(), argument.data() + argument.size(), seq).ec != std::errc{}) {
                return;
            }
            std::scoped_lock lock(g_lock);
            if (g_shown && seq == g_seq) {
                Core::Host::ShowView(g_view, false);
                g_shown = false;
            }
        }

        void HideLocked()
        {
            g_pending.clear();
            if (g_shown) {
                if (g_api && g_view) {
                    g_api->InteropCall(g_view, "notify", "");
                }
                Core::Host::ShowView(g_view, false);
                g_shown = false;
            }
        }

        void OnMenusHidden(bool a_hidden, void*)
        {
            if (!a_hidden) {
                return;
            }
            std::scoped_lock lock(g_lock);
            HideLocked();
        }
    }

    bool Create()
    {
        if (g_view) {
            return true;
        }
        // The whole screen, as the other HUD pages have: the page measures in 1080ths of the screen's height,
        // which a view smaller than the screen would not give it, and puts its lines in the upper left.
        const auto view = Core::Host::CreateView("notifications", MAGELIGHT_API::Layer::Hud,
            { .fullscreen = true, .clickThrough = true }, { .ready = OnReady, .menusHidden = OnMenusHidden });
        if (!view) {
            return false;
        }
        const auto* api = Core::Host::Api();
        api->RegisterJSListenerEx(view, "idle", OnIdle, nullptr);

        std::scoped_lock lock(g_lock);
        g_api = api;
        g_view = view;
        return true;
    }

    void Configure(const Core::Json& a_pageSettings)
    {
        std::scoped_lock lock(g_lock);
        g_settings = a_pageSettings.dump();
        if (g_ready) {
            g_api->InteropCall(g_view, "settings", g_settings.c_str());
        }
    }

    bool Push(std::string_view a_kind, const char* a_text)
    {
        std::scoped_lock lock(g_lock);
        if (!g_view) {
            return false;
        }
        if (!Core::Host::MenusShowing()) {
            // Keep history recording in Tap::Take while suppressing on-screen toasts during `tm`.
            HideLocked();
            return true;
        }
        if (!g_ready) {
            if (g_pending.size() >= kMaxPending) {
                g_pending.pop_front();
            }
            g_pending.push_back(PendingLine{ std::string{ a_kind }, std::string{ a_text ? a_text : "" } });
            return true;
        }
        if (!g_shown) {
            Core::Host::ShowView(g_view, true);
            g_shown = true;
        }
        const std::string message = std::format("{}|{}|{}", ++g_seq, a_kind, a_text ? a_text : "");
        g_api->InteropCall(g_view, "notify", message.c_str());
        return true;
    }

    void Hide()
    {
        std::scoped_lock lock(g_lock);
        HideLocked();
    }
}
