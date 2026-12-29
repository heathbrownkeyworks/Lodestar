#include "core/Host.h"

#include "core/Frame.h"
#include "core/Settings.h"
#include "core/Theme.h"

namespace Lodestar::Core::Host
{
    namespace
    {
        // The oldest Magelight UI every Lodestar view can run on (docs/design/00-launch.md, question 4).
        constexpr std::uint32_t kMinHost[3] = { 1, 9, 2 };

        struct View
        {
            MAGELIGHT_API::ViewId id;
            ViewEvents            events;
            bool                  ready;
            bool                  wantedVisible = false;
            bool                  actualVisible = false;
        };

        const MAGELIGHT_API::MagelightApi4* g_api = nullptr;
        MAGELIGHT_API::ModId                g_mod = 0;
        std::mutex                          g_viewsLock;
        std::vector<View>                   g_views;
        MAGELIGHT_API::ViewId               g_uiOwner = 0;      // guarded by g_viewsLock
        bool                                g_uiEntered = false; // guarded by g_viewsLock: true once UIModeEntered arrived for g_uiOwner
        std::atomic_bool                    g_menusHidden{ false };
        std::mutex                          g_themeLock;  // guards g_theme, g_scale, g_shifts (read from any thread via SendTheme)
        std::string                         g_theme = kDefaultTheme;
        double                              g_scale = kUiScale;
        Json                                g_shifts = Json::object();  // SetShifts
        std::atomic<std::uint64_t>          g_shiftsChanged{ 0 };

        // The pages' layout messages arrive on whichever thread the host hands them on: kept under a lock of
        // their own, with the views' names to know them by.
        std::mutex                                          g_layoutLock;
        std::map<MAGELIGHT_API::ViewId, std::string>        g_names;
        std::map<std::string, std::string, std::less<>>     g_layouts;
        std::atomic<std::uint64_t>                          g_layoutsChanged{ 0 };

        View* Find(MAGELIGHT_API::ViewId a_id)
        {
            const auto it = std::ranges::find(g_views, a_id, &View::id);
            return it != g_views.end() ? &*it : nullptr;
        }

        // The host loads an absolute file path, so the page is found from the game's exe.
        std::string PagePath(const char* a_name)
        {
            wchar_t exe[1024]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, static_cast<std::uint32_t>(std::size(exe)));
            const auto page = std::filesystem::path(exe).parent_path() / L"Data" / L"Magelight" / L"Lodestar" / L"views" /
                              a_name / L"index.html";
            const auto utf8 = page.u8string();
            return std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size());
        }

        std::string SessionToken()
        {
            static const std::string token = std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count());
            return token;
        }

        std::string ThemePayload()
        {
            const std::scoped_lock lock{ g_themeLock };
            return Json{ { "theme", g_theme }, { "scale", g_scale }, { "shift", g_shifts }, { "session", SessionToken() } }
                .dump(-1, ' ', false, Json::error_handler_t::replace);
        }

        void SendThemeLocked(MAGELIGHT_API::ViewId a_view)
        {
            const auto* api = g_api;
            if (!api || !a_view) {
                return;
            }
            const std::string message = ThemePayload();
            api->InteropCall(a_view, "theme", message.c_str());
        }

        void BroadcastTheme()
        {
            const auto* api = g_api;
            if (!api) {
                return;
            }
            std::vector<MAGELIGHT_API::ViewId> readyIds;
            {
                const std::scoped_lock lock{ g_viewsLock };
                readyIds.reserve(g_views.size());
                for (const View& view : g_views) {
                    if (view.ready) {
                        readyIds.push_back(view.id);
                    }
                }
            }
            if (readyIds.empty()) {
                return;
            }
            const std::string payload = ThemePayload();
            for (const auto id : readyIds) {
                api->InteropCall(id, "theme", payload.c_str());
            }
        }

        void OnPageReady(void* a_view)
        {
            const auto id = reinterpret_cast<MAGELIGHT_API::ViewId>(a_view);
            ViewEvents events{};
            bool       found = false;
            {
                const std::scoped_lock lock{ g_viewsLock };
                if (View* view = Find(id)) {
                    view->ready = true;
                    events = view->events;
                    found = true;
                }
            }
            if (found) {
                SendThemeLocked(id);
                if (events.ready) {
                    events.ready(id, events.user);
                }
            }
        }

        // The page's side of the "core" channel. This can run on Magelight's page thread, so the work is
        // handed to the game thread.
        void OnCore(MAGELIGHT_API::ViewId a_view, const char* a_argument, void*)
        {
            if (a_argument && std::string_view{ a_argument } == "ready") {
                g_api->PostGameTask(OnPageReady, reinterpret_cast<void*>(a_view));
            }
        }

        // The page's "layout" channel: the room its parts take. Any thread.
        void OnLayout(MAGELIGHT_API::ViewId a_view, const char* a_argument, void*)
        {
            const std::scoped_lock lock{ g_layoutLock };
            const auto             name = g_names.find(a_view);
            if (name == g_names.end()) {
                return;
            }
            std::string text = a_argument ? a_argument : "";
            auto&       kept = g_layouts[name->second];
            if (kept != text) {
                SKSE::log::debug("[layout] {}: {}", name->second, text);
                kept = std::move(text);
                ++g_layoutsChanged;
            }
        }

        // The host's events for Lodestar, delivered on the game thread.
        void OnEvent(const MAGELIGHT_API::EventData* a_event, void*)
        {
            using MAGELIGHT_API::Event;
            if (!a_event) {
                return;
            }
            if (a_event->type == Event::UIModeEntered) {
                const std::scoped_lock lock{ g_viewsLock };
                if (a_event->view == g_uiOwner) {
                    g_uiEntered = true;
                }
                return;
            }
            if (a_event->type == Event::FocusDenied) {
                ViewEvents            events{};
                MAGELIGHT_API::ViewId owner = 0;
                bool                  found = false;
                {
                    const std::scoped_lock lock{ g_viewsLock };
                    if (g_uiOwner != 0) {
                        if (const View* view = Find(g_uiOwner)) {
                            owner = g_uiOwner;
                            events = view->events;
                            found = true;
                        }
                    }
                }
                if (found && events.focusDenied) {
                    events.focusDenied(owner, a_event->detail ? a_event->detail : "", events.user);
                }
                return;
            }
            if (a_event->type != Event::UIModeExited && a_event->type != Event::UIModeRefused) {
                return;
            }
            const bool refused = a_event->type == Event::UIModeRefused;
            if (refused) {
                SKSE::log::warn("the host refused UI mode: {}", a_event->detail && *a_event->detail ? a_event->detail : "no reason given");
            }
            ViewEvents events{};
            bool       found = false;
            {
                const std::scoped_lock lock{ g_viewsLock };
                // Drop stale async exits from an earlier release or from a view superseded by reclaim.
                if (a_event->view != g_uiOwner || (!refused && !g_uiEntered)) {
                    return;
                }
                g_uiOwner = 0;
                g_uiEntered = false;
                if (const View* view = Find(a_event->view)) {
                    events = view->events;
                    found = true;
                }
            }
            if (found && events.uiModeLeft) {
                events.uiModeLeft(a_event->view, refused, events.user);
            }
        }

        class MenuVisibilityWatch final : public Frame::Tick
        {
        public:
            void OnFrame() override { SyncMenusVisible(); }
        };

        MenuVisibilityWatch g_menuWatch;
    }

    bool MenusShowing()
    {
        auto* ui = RE::UI::GetSingleton();
        return !ui || ui->IsShowingMenus();
    }

    void ShowView(MAGELIGHT_API::ViewId a_view, bool a_show)
    {
        const auto* api = g_api;
        if (!api || !a_view) {
            return;
        }
        const std::scoped_lock lock{ g_viewsLock };
        const bool             hidden = g_menusHidden.load();
        const bool             effective = a_show && !hidden;
        if (View* view = Find(a_view)) {
            view->wantedVisible = a_show;
            if (effective != view->actualVisible || !effective) {
                view->actualVisible = effective;
                api->ShowView(a_view, effective);
            }
        } else {
            api->ShowView(a_view, effective);
        }
    }

    void SyncMenusVisible()
    {
        const auto* api = g_api;
        if (!api) {
            return;
        }
        const bool hidden = !MenusShowing();
        if (hidden == g_menusHidden.load()) {
            return;
        }
        g_menusHidden.store(hidden);
        SKSE::log::info("[host] menus {} (tm)", hidden ? "hidden" : "shown");

        std::vector<std::pair<void (*)(bool, void*), void*>> callbacks;
        {
            const std::scoped_lock lock{ g_viewsLock };
            for (const View& view : g_views) {
                if (view.events.menusHidden) {
                    callbacks.emplace_back(view.events.menusHidden, view.events.user);
                }
            }
        }

        if (hidden) {
            // Let interactive surfaces (MenuShell, Map::Finder, ephemeral overlays) release UIMode / clear
            // transient cards first so Magelight's cursor and keyboard focus stand down cleanly.
            for (const auto& [cb, user] : callbacks) {
                cb(true, user);
            }
            // Enforce every view is hidden even if its owner kept wantedVisible=true.
            const std::scoped_lock lock{ g_viewsLock };
            for (View& view : g_views) {
                if (view.actualVisible) {
                    view.actualVisible = false;
                    api->ShowView(view.id, false);
                }
            }
        } else {
            {
                const std::scoped_lock lock{ g_viewsLock };
                for (View& view : g_views) {
                    if (view.wantedVisible && !view.actualVisible) {
                        view.actualVisible = true;
                        api->ShowView(view.id, true);
                    }
                }
            }
            for (const auto& [cb, user] : callbacks) {
                cb(false, user);
            }
        }
    }

    bool Acquire()
    {
        if (g_mod) {
            return true;
        }
        const auto* v1 = MAGELIGHT_API::RequestApi();
        const auto* v4 = MAGELIGHT_API::RequestApi4();
        if (!v1 || !v4) {
            SKSE::log::warn("Magelight UI not found: every Lodestar surface stays off");
            return false;
        }

        MAGELIGHT_API::ModDesc mod{};
        mod.size = sizeof(mod);
        mod.modId = "Lodestar";
        mod.displayName = "Lodestar";
        mod.minHostVersion = MAGELIGHT_API::PackVersion(kMinHost[0], kMinHost[1], kMinHost[2]);
        mod.callbackThread = MAGELIGHT_API::CallbackThread::GameThread;
        mod.onEvent = OnEvent;
        if (v4->RegisterMod(&mod, &g_mod) != MAGELIGHT_API::Result::Ok) {
            SKSE::log::warn("Magelight UI {} is older than {}.{}.{}, or refused Lodestar: every Lodestar surface stays off",
                v1->hostVersion, kMinHost[0], kMinHost[1], kMinHost[2]);
            g_mod = 0;
            return false;
        }
        g_api = v4;
        g_menusHidden.store(!MenusShowing());
        Frame::Use(g_menuWatch);
        SKSE::log::info("Magelight UI {} acquired", v4->hostVersion);
        return true;
    }

    MAGELIGHT_API::Result RequestUIMode(MAGELIGHT_API::ViewId a_view, std::uint32_t a_flags)
    {
        const auto* api = g_api;
        if (!api || !a_view) {
            return MAGELIGHT_API::Result::InvalidArgument;
        }
        const std::scoped_lock lock{ g_viewsLock };
        const auto             result = api->RequestUIMode(a_view, a_flags);
        if (result == MAGELIGHT_API::Result::Ok) {
            g_uiOwner = a_view;
            g_uiEntered = false;
        }
        return result;
    }

    void ReleaseUIMode(MAGELIGHT_API::ViewId a_view)
    {
        const auto* api = g_api;
        if (!api || !a_view) {
            return;
        }
        const std::scoped_lock lock{ g_viewsLock };
        if (g_uiOwner == a_view) {
            g_uiOwner = 0;
            g_uiEntered = false;
            api->CancelUIModeRequest(g_mod);
            api->ReleaseUIMode(g_mod);
        }
    }

    MAGELIGHT_API::ViewId UIModeOwner()
    {
        const std::scoped_lock lock{ g_viewsLock };
        return g_uiOwner;
    }

    bool ExternalUIModeActive()
    {
        const auto* api = g_api;
        if (!api || !api->GetUIModeOwner) {
            return false;
        }
        const auto owner = api->GetUIModeOwner();
        return owner != 0 && owner != g_mod;
    }

    bool SupportsPolledKeys()
    {
        const auto* api = g_api;
        return api && api->hostVersionNumber >= MAGELIGHT_API::PackVersion(1, 8, 0) && api->QueryCapability("polledKeys") == 1;
    }

    const MAGELIGHT_API::MagelightApi4* Api()
    {
        return g_api;
    }

    MAGELIGHT_API::ModId Id()
    {
        return g_mod;
    }

    MAGELIGHT_API::ViewId CreateView(const char* a_name, MAGELIGHT_API::Layer a_layer,
        const MAGELIGHT_API::MagelightMod::ViewOpts& a_options, const ViewEvents& a_events, const char* a_page)
    {
        if (!g_api) {
            return 0;
        }
        const std::string page = PagePath(a_page ? a_page : a_name);

        MAGELIGHT_API::ViewDesc desc{};
        desc.size = sizeof(desc);
        desc.name = a_name;
        desc.htmlPath = page.c_str();
        desc.anchor = a_options.anchor;
        desc.x = a_options.x;
        desc.y = a_options.y;
        desc.w = a_options.w;
        desc.h = a_options.h;
        desc.fullscreen = a_options.fullscreen;
        desc.clickThrough = a_options.clickThrough;
        const bool startVisible = a_options.startVisible && !g_menusHidden.load();
        desc.startVisible = startVisible;
        desc.layer = a_layer;
        desc.uiScale = a_options.uiScale;

        MAGELIGHT_API::ViewId view = 0;
        if (g_api->CreateViewEx(g_mod, &desc, &view) != MAGELIGHT_API::Result::Ok || !view) {
            SKSE::log::error("the \"{}\" view was refused: {}", a_name, g_api->GetLastErrorMessage(g_mod));
            return 0;
        }
        {
            const std::scoped_lock lock{ g_viewsLock };
            g_views.push_back({ view, a_events, false, a_options.startVisible, startVisible });
        }
        {
            const std::scoped_lock lock{ g_layoutLock };
            g_names[view] = a_name;
        }
        g_api->RegisterJSListenerEx(view, "core", OnCore, nullptr);
        g_api->RegisterJSListenerEx(view, "layout", OnLayout, nullptr);
        return view;
    }

    std::map<std::string, std::string, std::less<>> Layouts()
    {
        const std::scoped_lock lock{ g_layoutLock };
        return g_layouts;
    }

    std::uint64_t LayoutsChanged()
    {
        return g_layoutsChanged;
    }

    void SendTheme(MAGELIGHT_API::ViewId a_view)
    {
        SendThemeLocked(a_view);
    }

    void SetTheme(std::string a_theme)
    {
        {
            const std::scoped_lock lock{ g_themeLock };
            if (a_theme == g_theme) {
                return;
            }
            g_theme = std::move(a_theme);
        }
        BroadcastTheme();
    }

    void SetScale(double a_scale)
    {
        {
            const std::scoped_lock lock{ g_themeLock };
            if (a_scale == g_scale) {
                return;
            }
            g_scale = a_scale;
        }
        BroadcastTheme();
    }

    void SetShifts(Json a_shifts)
    {
        if (!a_shifts.is_object()) {
            a_shifts = Json::object();
        }
        std::string logged;
        {
            const std::scoped_lock lock{ g_themeLock };
            if (a_shifts == g_shifts) {
                return;
            }
            g_shifts = std::move(a_shifts);
            ++g_shiftsChanged;
            if (spdlog::should_log(spdlog::level::debug)) {
                logged = g_shifts.dump();
            }
        }
        if (!logged.empty()) {
            SKSE::log::debug("[layout] parts moved: {}", logged);
        }
        BroadcastTheme();
    }

    std::optional<std::pair<double, double>> ShiftOf(std::string_view a_name)
    {
        const std::scoped_lock lock{ g_themeLock };
        const auto             found = g_shifts.find(std::string{ a_name });
        if (found == g_shifts.end() || !found->is_array() || found->size() != 2 || !(*found)[0].is_number() || !(*found)[1].is_number()) {
            return std::nullopt;
        }
        return std::pair{ (*found)[0].get<double>(), (*found)[1].get<double>() };
    }

    std::uint64_t ShiftsChanged()
    {
        return g_shiftsChanged.load();
    }
}
