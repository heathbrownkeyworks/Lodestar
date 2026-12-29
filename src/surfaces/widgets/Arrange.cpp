#include "surfaces/widgets/Widgets.h"

#include "core/Frame.h"
#include "core/Host.h"
#include "core/MenuShell.h"
#include "core/OStim.h"
#include "core/SettingsFile.h"
#include "core/Takeover.h"
#include "surfaces/widgets/Internal.h"

#include <cmath>

// The arrange view (docs/contracts/widgets.md, "widgetarrange"): a small menu of Lodestar's own, with no movie, that
// pauses the game while the page in front of it lets the player move Lodestar's HUD parts and mods' widgets. Opened
// from the Lodestar Settings page once the Journal has closed. The places the player gives are this view's until
// Done keeps them.
//
// The surface "arrange", always on, owns the view and the parts' places (its section's "places"): it tells every
// page how far each of its parts is moved (Core::Host::SetShifts), worked out from the pages' layout messages. The
// widgets' places stay the widgets surface's.
namespace Lodestar::Widgets
{
    namespace
    {
        constexpr auto kMenuName = "Lodestar Arrange Widgets";

        class ArrangeMenu final : public RE::IMenu
        {
        public:
            ArrangeMenu()
            {
                menuFlags.set(Flag::kPausesGame, Flag::kUsesMenuContext, Flag::kModal);
                depthPriority = 5;
                inputContext = Context::kMenuMode;
            }

            RE::UI_MESSAGE_RESULTS ProcessMessage(RE::UIMessage& a_message) override
            {
                const auto type = *a_message.type;
                if (type == RE::UI_MESSAGE_TYPE::kShow || type == RE::UI_MESSAGE_TYPE::kHide) {
                    return RE::UI_MESSAGE_RESULTS::kHandled;
                }
                return IMenu::ProcessMessage(a_message);
            }

            static RE::IMenu* Create() { return new ArrangeMenu(); }
        };

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Client          g_client;
        Core::Shadow    g_shadow{ kMenuName };
        Core::MenuShell g_shell{ "widgetarrange", g_shadow, g_client, Core::MenuShell::Pad::kActions };  // the shoulders, X and Y pick, reset and finish
        bool            g_registered = false;  // the menu is in the engine's table

        // The places while the view is open: the saved ones as it opened, with the player's changes since. The
        // widgets' by key, the parts' by name.
        std::mutex       g_lock;
        Detail::Places   g_session;
        Detail::Places   g_sessionParts;
        std::atomic_bool g_wanted{ false };  // the view opens once the Journal has closed

        Core::SettingsStore* g_settings = nullptr;
        Detail::Places       g_parts;  // the parts' saved places, under g_lock
        std::atomic_bool     g_partsChanged{ true };

        // Where Lodestar puts its parts (the section "arrange", "places", by default): default layout, arranged in game
        // on 2026-11-29, the quest tracker lowered on 2026-12-02. A part not here (the banners, the shout's cooldown) is
        // where its page puts it.
        Core::Json DefaultParts()
        {
            return Core::Json::parse(R"({
                "Active effects": { "corner": "tr", "dx": 4.0, "dy": 8.0 },
                "Compass": { "corner": "tr", "dx": 576.0, "dy": 8.0 },
                "Follower frame": { "corner": "bl", "dx": 8.0, "dy": 250.0 },
                "Notifications": { "corner": "tl", "dx": 16.0, "dy": 32.0 },
                "Quest tracker": { "corner": "br", "dx": 8.0, "dy": 240.0 },
                "Subtitles": { "corner": "bl", "dx": 368.0, "dy": 216.0 },
                "Target": { "corner": "tr", "dx": 592.0, "dy": 56.0 },
                "Vitals": { "corner": "bl", "dx": 16.0, "dy": 9.0 }
            })");
        }

        // a_key back to its shipped place in a_places, or to none when it has none.
        void Restore(Detail::Places& a_places, const Detail::Places& a_defaults, const std::string& a_key)
        {
            if (const auto found = a_defaults.find(a_key); found != a_defaults.end()) {
                a_places[a_key] = found->second;
            } else {
                a_places.erase(a_key);
            }
        }

        // The view's state, with a part or widget at its shipped place shown as not placed: it is where Lodestar
        // puts it. Under g_lock.
        Core::Json StateNow()
        {
            Core::Json state = Detail::ArrangeState(g_session, g_sessionParts);
            const auto shipped = [](const Detail::Places& a_now, const Detail::Places& a_defaults, const std::string& a_key) {
                const auto now = a_now.find(a_key);
                const auto given = a_defaults.find(a_key);
                return now != a_now.end() && given != a_defaults.end() && now->second == given->second;
            };
            const auto parts = PlacesOf(DefaultParts());
            const auto widgets = PlacesOf(Detail::DefaultPlaces());
            for (auto& zone : state["zones"]) {
                if (shipped(g_sessionParts, parts, zone.value("name", std::string{}))) {
                    zone["placed"] = false;
                }
            }
            for (auto& widget : state["widgets"]) {
                if (shipped(g_session, widgets, widget.value("key", std::string{}))) {
                    widget["placed"] = false;
                }
            }
            return state;
        }

        bool Wants(RE::IMenu&) { return g_shell.Ready(); }

        RE::IMenu* Build() { return g_shadow.Build(); }

        void CloseMenu()
        {
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(kMenuName, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        }

        // Once the Flash widgets are measured: the view opens on the saved places.
        void OpenNow()
        {
            if (Core::OStim::IsSceneRunning()) {
                SKSE::log::debug("[widgetarrange] OStim scene is running: the view stays closed");
                return;
            }
            if (!g_shell.Ready()) {
                SKSE::log::warn("[widgetarrange] the page is not ready: the view stays closed");
                return;
            }
            {
                const std::scoped_lock lock{ g_lock };
                g_session = Detail::Saved();
                g_sessionParts = g_parts;
            }
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(kMenuName, RE::UI_MESSAGE_TYPE::kShow, nullptr);
            }
        }

        Core::Json Client::State()
        {
            const std::scoped_lock lock{ g_lock };
            return StateNow();
        }

        // The size of the movable part a_name, as its page sent it. Nullopt for no such part, and for the crosshair.
        std::optional<Size> PartSize(std::string_view a_name)
        {
            for (const Zone& zone : ZonesOf(Core::Host::Layouts())) {
                if (zone.name == a_name && Movable(zone)) {
                    return Size{ zone.box.w, zone.box.h };
                }
            }
            return std::nullopt;
        }

        // "place|<key>|<x>|<y>" (a widget's key or a part's name), "reset|<key>", "resetall", "done" and "cancel"
        // (docs/contracts/widgets.md).
        void Client::OnPage(std::string_view a_message)
        {
            constexpr std::string_view kPlace = "place|";
            constexpr std::string_view kReset = "reset|";
            if (a_message.starts_with(kPlace)) {
                const auto placed = ParsePlaced(a_message.substr(kPlace.size()));
                const auto part = placed ? PartSize(placed->key) : std::nullopt;
                const auto size = part ? part : placed ? Detail::SizeOf(placed->key) : std::nullopt;
                if (!size) {
                    SKSE::log::debug("[widgetarrange] a place for nothing there is: \"{}\"", a_message);
                    return;
                }
                const double width = Detail::Width();
                const Box    box = OnScreen({ placed->x, placed->y, size->w, size->h }, width);
                Core::Json   state;
                {
                    const std::scoped_lock lock{ g_lock };
                    (part ? g_sessionParts : g_session)[placed->key] = PlaceOf(box, width);
                    state = StateNow();
                }
                g_shell.Update(state);
            } else if (a_message.starts_with(kReset) || a_message == "resetall") {
                Core::Json state;
                {
                    const std::scoped_lock lock{ g_lock };
                    // Back to the shipped places, not to where the pages put them.
                    const auto widgets = PlacesOf(Detail::DefaultPlaces());
                    const auto parts = PlacesOf(DefaultParts());
                    if (a_message == "resetall") {
                        g_session = widgets;
                        g_sessionParts = parts;
                    } else {
                        const std::string key{ a_message.substr(kReset.size()) };
                        Restore(g_session, widgets, key);
                        Restore(g_sessionParts, parts, key);
                    }
                    state = StateNow();
                }
                g_shell.Update(state);
            } else if (a_message == "done") {
                Detail::Places places;
                Detail::Places parts;
                {
                    const std::scoped_lock lock{ g_lock };
                    places = g_session;
                    parts = g_sessionParts;
                }
                Detail::Save(places);
                // The store calls the surface's Configure when this changes it, which moves the parts.
                if (g_settings && g_settings->Set("arrange", "places", ToJson(parts))) {
                    Core::SettingsFile::Save();
                    SKSE::log::info("[widgetarrange] {} part place(s) kept", parts.size());
                }
                CloseMenu();
            } else if (a_message == "cancel") {
                CloseMenu();
            }
        }

        // Escape, the pad's B or the host ending the view: as cancel.
        void Client::Close()
        {
            CloseMenu();
        }

        // Opens the view once the Journal it was asked from has closed.
        class Ear final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_event && !a_event->opening && a_event->menuName == RE::JournalMenu::MENU_NAME && g_wanted.exchange(false)) {
                    Detail::Measure(&OpenNow);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        Ear g_ear;

        // How far each part is moved, sent to the pages whenever a page's layout, the places or the screen's width
        // changes. Once a frame, comparing counters.
        class Tick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                const auto   layouts = Core::Host::LayoutsChanged();
                const double width = Detail::Width();
                if (!g_partsChanged.exchange(false) && layouts == _layouts && width == _width) {
                    return;
                }
                _layouts = layouts;
                _width = width;
                const auto home = ZonesOf(Core::Host::Layouts());
                const auto moved = Moved(home, Detail::SavedParts(), width);
                Core::Json shifts = Core::Json::object();
                for (const auto& [name, shift] : ShiftsOf(home, moved)) {
                    shifts[name] = { std::round(shift.dx * 10.0) / 10.0, std::round(shift.dy * 10.0) / 10.0 };
                }
                Core::Host::SetShifts(std::move(shifts));
            }

        private:
            std::uint64_t _layouts = 0;
            double        _width = 0.0;
        };

        Tick g_tick;

        void TakeParts(const Core::Json& a_settings)
        {
            auto parts = PlacesOf(a_settings.contains("places") ? a_settings["places"] : Core::Json::object());
            // Prompt is locked centered below the crosshair and no longer arranged.
            parts.erase("Prompt");
            {
                const std::scoped_lock lock{ g_lock };
                g_parts = std::move(parts);
            }
            g_partsChanged = true;
        }

        bool StartView()
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui) {
                return false;
            }
            if (!g_registered) {
                ui->Register(kMenuName, &ArrangeMenu::Create);
                g_registered = true;
            }
            if (!g_shell.Start()) {
                return false;
            }
            if (!g_shadow.Install(&Build, &Wants)) {
                g_shell.Stop();
                SKSE::log::error("[widgetarrange] the menu could not be put in the engine's table");
                return false;
            }
            ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_ear);
            return true;
        }

        void StopView()
        {
            g_wanted = false;
            RE::UI::GetSingleton()->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_ear);
            g_shell.Stop();
            if (RE::UI::GetSingleton()->IsMenuOpen(kMenuName)) {
                CloseMenu();
            }
            g_shadow.Remove();
        }

        class ArrangeSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "arrange"; }
            Core::Json       Defaults() const override { return { { "places", DefaultParts() } }; }
            bool             Switchable() const override { return false; }

            // The parts are moved even when the view cannot start: only arranging is lost then.
            bool Enable(const Core::Json& a_settings) override
            {
                TakeParts(a_settings);
                Core::Frame::Use(g_tick);
                _view = StartView();
                if (!_view) {
                    SKSE::log::warn("[widgetarrange] the arrange view could not start: nothing can be moved this session");
                }
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_tick);
                if (_view) {
                    StopView();
                    _view = false;
                }
                Core::Host::SetShifts(Core::Json::object());
            }

            void Configure(const Core::Json& a_settings) override { TakeParts(a_settings); }

        private:
            bool _view = false;  // the arrange view started
        };
    }

    namespace Detail
    {
        Places SavedParts()
        {
            const std::scoped_lock lock{ g_lock };
            return g_parts;
        }
    }

    std::unique_ptr<Core::Surface> MakeArrangeSurface(Core::SettingsStore& a_settings)
    {
        g_settings = &a_settings;
        return std::make_unique<ArrangeSurface>();
    }

    bool Arrange()
    {
        if (Core::OStim::IsSceneRunning()) {
            SKSE::log::debug("[widgetarrange] OStim scene is running: the view does not open");
            return false;
        }
        if (!g_shell.Ready()) {
            SKSE::log::warn("[widgetarrange] the page is not ready: the view does not open");
            return false;
        }
        auto* ui = RE::UI::GetSingleton();
        if (ui && ui->IsMenuOpen(RE::JournalMenu::MENU_NAME)) {
            g_wanted = true;
        } else {
            Detail::Measure(&OpenNow);
        }
        return true;
    }
}
