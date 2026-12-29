#include "surfaces/cheats/Cheats.h"

#include "core/Frame.h"
#include "core/KeyNames.h"
#include "core/MenuShell.h"
#include "core/OStim.h"
#include "core/Takeover.h"
#include "surfaces/cheats/Index.h"
#include "surfaces/cheats/Keys.h"
#include "surfaces/cheats/Model.h"

namespace Lodestar::Cheats
{
    namespace
    {
        // Lodestar's own menu, with an empty movie (Magelight's): modal and pausing the game, as the inventory is.
        constexpr auto kMenuName = "Lodestar Cheat Menu";

        // The plugins listed one row per category (AddItemMenu NG's default), matched by their exact file name.
        constexpr std::array<std::string_view, 6> kCategoryPlugins{ "Skyrim.esm", "Dawnguard.esm", "HearthFires.esm",
            "Dragonborn.esm", "BSAssets.esm", "BSHeartlands.esm" };

        // The item whose 3D model the page wants shown, null for none: set by card| and nomodel on the game thread,
        // read by the menu as it draws.
        std::atomic<RE::TESBoundObject*> g_model{ nullptr };

        // The menu also draws the selected item's 3D model in the middle of the screen, with the game's own
        // Inventory3DManager as the inventory does: the scene begins when the menu is shown and ends when it hides
        // or goes, once each; the model asked for is loaded, and the scene drawn, from PostDisplay. The page, drawn by
        // Magelight above this menu, leaves the middle clear for it.
        class CheatMenu final : public RE::IMenu
        {
        public:
            CheatMenu()
            {
                // Set up as the game's InventoryMenu is where it decides whether the model is drawn. Found in game
                // (2026-11-29), one step an opening: the model was loaded where the inventory's is, under the same
                // camera, and showed only once the menu took the item menus' input (kItemMenu, with
                // kUpdateUsesCursor and kDisablePauseMenu); kInventoryItemMenu (UI::numItemMenus), depth 0 and the
                // world's blur had not been enough on their own, and are kept as the InventoryMenu has them too.
                menuFlags.set(Flag::kPausesGame, Flag::kUsesMenuContext, Flag::kModal, Flag::kCustomRendering,
                    Flag::kInventoryItemMenu, Flag::kUpdateUsesCursor, Flag::kDisablePauseMenu);
                depthPriority = 0;
                inputContext = Context::kItemMenu;
                // The engine calls PostDisplay, where the model is loaded and drawn, only for a menu with a movie:
                // a menu without one is never drawn. Magelight's empty movie, which its own carrier menus load for
                // the same reason, gives this one a movie that draws nothing.
                if (auto* scaleform = RE::BSScaleformManager::GetSingleton()) {
                    scaleform->LoadMovie(this, uiMovie, "magelightfocus");
                }
                if (!uiMovie) {
                    SKSE::log::warn("[cheats] no movie for the menu (magelightfocus): the item's 3D model will not show");
                }
            }

            ~CheatMenu() override { EndScene(); }

            RE::UI_MESSAGE_RESULTS ProcessMessage(RE::UIMessage& a_message) override
            {
                const auto type = *a_message.type;
                if (type == RE::UI_MESSAGE_TYPE::kShow) {
                    BeginScene();
                    return RE::UI_MESSAGE_RESULTS::kHandled;
                }
                if (type == RE::UI_MESSAGE_TYPE::kHide) {
                    EndScene();
                    return RE::UI_MESSAGE_RESULTS::kHandled;
                }
                if (type == RE::UI_MESSAGE_TYPE::kForceHide) {
                    EndScene();
                }
                return IMenu::ProcessMessage(a_message);
            }

            // Once a frame while the menu is open: the model the page asked for last replaces the one loaded (that one
            // is unloaded first), and the scene is drawn. With none asked for (nomodel) the loaded model is kept and the
            // scene not drawn, so an unload only ever comes with another model's load and never before End3D.
            // Loading, unloading and drawing all happen here, and rely on PostDisplay never overlapping the engine's
            // ProcessMessages, where Begin3D and End3D run.
            void PostDisplay() override
            {
                auto* wanted = g_model.load();
                if (_scene && wanted) {
                    auto* manager = RE::Inventory3DManager::GetSingleton();
                    if (wanted != _loaded) {
                        if (_loaded) {
                            manager->UnloadInventoryItem();
                        }
                        manager->LoadInventoryItem(wanted, nullptr);
                        _loaded = wanted;
                    }
                    manager->Render();
                }
                IMenu::PostDisplay();
            }

            static RE::IMenu* Create() { return new CheatMenu(); }

        private:
            // The first show begins the scene, with no model asked for yet, and blurs the world behind it as the
            // inventory does.
            void BeginScene()
            {
                if (_scene) {
                    return;
                }
                g_model = nullptr;
                _loaded = nullptr;
                if (auto* blur = RE::UIBlurManager::GetSingleton(); blur && !_blurred) {
                    blur->IncrementBlurCount();
                    _blurred = true;
                }
                RE::Inventory3DManager::GetSingleton()->Begin3D(RE::INTERFACE_LIGHT_SCHEME::kInventory);
                _scene = true;
            }

            // Ends the scene if it is up. The model is not unloaded first: End3D lets go of it itself, and an unload
            // just before End3D is a known crash. The blur this menu added goes with it.
            void EndScene()
            {
                if (!_scene.exchange(false)) {
                    return;
                }
                RE::Inventory3DManager::GetSingleton()->End3D();
                _loaded = nullptr;
                if (_blurred) {
                    if (auto* blur = RE::UIBlurManager::GetSingleton()) {
                        blur->DecrementBlurCount();
                    }
                    _blurred = false;
                }
            }

            std::atomic_bool    _scene{ false };     // Begin3D was called and End3D not yet
            RE::TESBoundObject* _loaded = nullptr;   // the item whose model is loaded, shown or not
            bool                _blurred = false;    // this menu holds one of the world's blur counts
        };

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ kMenuName };
        Client          g_client;
        Core::MenuShell g_shell{ "cheats", g_shadow, g_client, Core::MenuShell::Pad::kActions };
        bool            g_registered = false;  // the menu is in the engine's table

        // Enable Cheats (core.cheats), kept from the store's listener on the game thread and read on any.
        std::atomic_bool g_enabled{ true };

        // Game thread: the surface is on, the keys of the Cheats section, and an Add all is running.
        bool         g_on = false;
        Model::Combo g_modKey;
        Model::Combo g_itemKey;
        bool         g_addingAll = false;

        // What the next show begins on and what this session last used, until the game quits. Written on the
        // game thread and read in Client::State, on the engine's input thread: under the lock.
        std::mutex  g_lock;
        bool        g_itemSearch = false;
        std::string g_order = "load";
        std::string g_lastSearch;

        bool Wants(RE::IMenu&)
        {
            return g_shell.Ready();
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        void CloseMenu()
        {
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(kMenuName, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        }

        bool MenuOpen()
        {
            auto* ui = RE::UI::GetSingleton();
            return ui && ui->IsMenuOpen(kMenuName);
        }

        // Ends a running Add all where it is, without its answer. Game thread.
        void StopAddAll()
        {
            Index::StopAdding();
            g_addingAll = false;
        }

        // A key setting as a combination. One that is not a key, or names no key Lodestar knows, is unbound: logged,
        // and never heard.
        Model::Combo KeyOf(const Core::Json& a_settings, const char* a_key)
        {
            const auto& value = a_settings.is_object() && a_settings.contains(a_key) ? a_settings[a_key] : Core::Json{};
            const auto  text = value.is_string() ? value.get<std::string>() : std::string{};
            const auto  combo = Model::ParseCombo(text);
            if (!combo || Core::KeyCode(combo->key) == 0) {
                SKSE::log::warn("[cheats] cheats.{} \"{}\" is not a key or a combination of one: that key is unbound", a_key, text);
                return {};
            }
            return *combo;
        }

        void ReadKeys(const Core::Json& a_settings)
        {
            g_modKey = KeyOf(a_settings, "modKey");
            g_itemKey = KeyOf(a_settings, "itemKey");
        }

        void StartKeys()
        {
            Keys::Start(g_modKey, g_itemKey, &Open);
        }

        // Enable Cheats is off: the keys are given back, an Add all ends and an open cheat menu closes.
        void SwitchOff()
        {
            Keys::Stop();
            StopAddAll();
            if (MenuOpen()) {
                CloseMenu();
            }
        }

        // Core's section changed (the theme does it too): only a change of Enable Cheats is acted on.
        void OnCore(const Core::Json& a_core)
        {
            const bool on = a_core.is_object() && a_core.value("cheats", true);
            if (g_enabled.exchange(on) == on || !g_on) {
                return;
            }
            SKSE::log::info("[cheats] Enable Cheats is {}", on ? "on" : "off");
            if (on) {
                StartKeys();
            } else {
                SwitchOff();
            }
        }

        // While the cheat menu is open, once a frame: a menu whose page is not in front of it is closed. The menu has
        // an empty movie of its own, so without its page it would pause the game showing nothing. That is so when it was
        // built before the page was ready, and when the host refused the page the keyboard, at once or later: the
        // shell then shows the menu as the game's own (Shadow::Reveal), and Hidden() is false from then on.
        class Watch final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                if (!MenuOpen()) {
                    Core::Frame::Unuse(*this);
                } else if (!g_shadow.Hidden()) {
                    SKSE::log::warn("[cheats] the cheat menu is open without its page: closed");
                    Core::Frame::Unuse(*this);
                    CloseMenu();
                }
            }
        };

        Watch g_watch;


        // The cheat menu opening is watched, and its closing ends an Add all, as a load screen does. The thread the
        // engine tells of menus on.
        class Events final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                const std::string_view name = a_event && a_event->menuName.c_str() ? a_event->menuName.c_str() : "";
                if (name == kMenuName) {
                    if (a_event->opening) {
                        SKSE::GetTaskInterface()->AddTask([] { Core::Frame::Use(g_watch); });
                    } else {
                        // If the menu has opened again by the time the task runs, an Add all running is the new
                        // menu's, and is left to run.
                        SKSE::GetTaskInterface()->AddTask([] {
                            if (!MenuOpen()) {
                                StopAddAll();
                            }
                        });
                    }
                } else if (name == RE::LoadingMenu::MENU_NAME && a_event->opening) {
                    SKSE::GetTaskInterface()->AddTask([] { StopAddAll(); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        Events g_events;

        // ---- The page's messages ----

        // A JSON string, as the page sends text.
        std::optional<std::string> StringOf(std::string_view a_json)
        {
            const auto json = Core::Json::parse(a_json, nullptr, false);
            if (!json.is_string()) {
                return std::nullopt;
            }
            return json.get<std::string>();
        }

        // A whole decimal number, nothing else in the text.
        template <class T>
        std::optional<T> NumberOf(std::string_view a_text)
        {
            T          value{};
            const auto end = a_text.data() + a_text.size();
            const auto [last, error] = std::from_chars(a_text.data(), end, value);
            if (a_text.empty() || error != std::errc{} || last != end) {
                return std::nullopt;
            }
            return value;
        }

        // A JSON array of form IDs, each a number from 0 to 0xFFFFFFFF.
        std::optional<std::vector<std::uint32_t>> FormIdsOf(std::string_view a_json)
        {
            const auto json = Core::Json::parse(a_json, nullptr, false);
            if (!json.is_array()) {
                return std::nullopt;
            }
            std::vector<std::uint32_t> formIds;
            formIds.reserve(json.size());
            for (const auto& id : json) {
                if (!id.is_number_unsigned() || id.get<std::uint64_t>() > 0xFFFFFFFFull) {
                    return std::nullopt;
                }
                formIds.push_back(static_cast<std::uint32_t>(id.get<std::uint64_t>()));
            }
            return formIds;
        }

        Model::Order RememberedOrder()
        {
            const std::scoped_lock lock{ g_lock };
            return Model::OrderOf(g_order).value_or(Model::Order::kLoad);
        }

        void Ignore(std::string_view a_message, std::string_view a_why)
        {
            SKSE::log::warn("[cheats] the page said \"{}\": {}, ignored", a_message, a_why);
        }

        // "mods|<order>": the mod list in that order.
        void SendMods(std::string_view a_message, std::string_view a_order)
        {
            const auto order = Model::OrderOf(a_order);
            if (!order) {
                Ignore(a_message, "no such order");
                return;
            }
            const auto entries = Model::Entries(Index::Catalog(), *order, kCategoryPlugins);
            g_shell.Update({ { "mods", Index::Entries(*order, entries) } });
        }

        // "search|<text>": the plugins whose file name holds the text, in the order last used, and how many items'
        // names hold it.
        void SendSearch(std::string_view a_message, std::string_view a_text)
        {
            const auto text = StringOf(a_text);
            if (!text) {
                Ignore(a_message, "the text is not a JSON string");
                return;
            }
            const auto& catalog = Index::Catalog();
            const auto  order = RememberedOrder();
            const auto  plugins = Model::NamedPlugins(catalog, order, *text, kCategoryPlugins);
            const auto  named = Model::CountItemsNamed(catalog, *text);
            g_shell.Update({ { "search", { { "text", *text }, { "plugins", Index::Entries(order, plugins) }, { "named", named } } } });
        }

        // "items|<entry id>": one row's items.
        void SendItems(std::string_view a_message, std::string_view a_id)
        {
            const auto  entry = Model::EntryOfId(a_id);
            const auto& catalog = Index::Catalog();
            if (!entry || entry->plugin >= catalog.plugins.size()) {
                Ignore(a_message, "no such entry");
                return;
            }
            g_shell.Update({ { "items", { { "entry", a_id }, { "list", Index::Items(Model::ItemsOf(catalog, *entry), false) } } } });
        }

        // "named|<text>": items whose name holds the text, each with its plugin, capped so a one-letter search
        // in a large load order never builds a multi-megabyte JSON message on the game thread.
        void SendNamed(std::string_view a_message, std::string_view a_text)
        {
            constexpr std::size_t kMaxNamedResults = 2000;
            const auto            text = StringOf(a_text);
            if (!text) {
                Ignore(a_message, "the text is not a JSON string");
                return;
            }
            auto             matches = Model::ItemsNamed(Index::Catalog(), *text);
            const auto       total = matches.size();
            const bool       capped = total > kMaxNamedResults;
            if (capped) {
                matches.resize(kMaxNamedResults);
            }
            const auto list = Index::Items(matches, true);
            g_shell.Update({ { "items", { { "entry", "named" }, { "text", *text }, { "list", list }, { "total", total }, { "capped", capped } } } });
        }

        // "add|<formId>|<count>".
        void AddOne(std::string_view a_message, std::string_view a_rest)
        {
            const auto bar = a_rest.find('|');
            const auto formId = bar == std::string_view::npos ? std::nullopt : NumberOf<std::uint32_t>(a_rest.substr(0, bar));
            const auto count = bar == std::string_view::npos ? std::nullopt : NumberOf<std::int32_t>(a_rest.substr(bar + 1));
            if (!formId || !count) {
                Ignore(a_message, "not a form ID and a count");
                return;
            }
            if (Index::Add(*formId, *count)) {
                g_shell.Update({ { "added", { { "formId", *formId }, { "count", *count } } } });
            } else {
                g_shell.Update({ { "added", { { "formId", *formId }, { "failed", true } } } });
            }
        }

        // "addall|<count>|<form IDs>": a_count of each, over several frames, answered once all are in.
        void AddAll(std::string_view a_message, std::string_view a_rest)
        {
            const auto bar = a_rest.find('|');
            const auto count = bar == std::string_view::npos ? std::nullopt : NumberOf<std::int32_t>(a_rest.substr(0, bar));
            auto       formIds = bar == std::string_view::npos ? std::nullopt : FormIdsOf(a_rest.substr(bar + 1));
            if (!count || !formIds) {
                Ignore(a_message.substr(0, 64), "not a count and a JSON array of form IDs");
                return;
            }
            if (g_addingAll) {
                SKSE::log::warn("[cheats] add all of {} forms refused: one is running", formIds->size());
                return;
            }
            g_addingAll = true;
            SKSE::log::info("[cheats] add all: {} forms, {} of each", formIds->size(), *count);
            Index::AddAll(std::move(*formIds), *count, [](std::size_t a_added) {
                g_addingAll = false;
                g_shell.Update({ { "addedAll", { { "count", a_added } } } });
            });
        }

        // "card|<formId>": the game's card for the item, with the Currently Equipped one, and the item's 3D model.
        void SendCard(std::string_view a_message, std::string_view a_formId)
        {
            const auto formId = NumberOf<std::uint32_t>(a_formId);
            if (!formId) {
                Ignore(a_message, "not a form ID");
                return;
            }
            auto card = Index::Card(*formId);
            if (card.is_null()) {
                Ignore(a_message, "not an item the player can hold");
                return;
            }
            g_shell.Update({ { "card", std::move(card) } });
            g_model = RE::TESForm::LookupByID<RE::TESBoundObject>(*formId);
        }

        // "nomodel": the page has left the items screen, and the model shown goes.
        void NoModel()
        {
            g_model = nullptr;
        }

        // "copy|<formId>": the item's name on the clipboard, with a line saying so.
        void Copy(std::string_view a_message, std::string_view a_formId)
        {
            const auto formId = NumberOf<std::uint32_t>(a_formId);
            auto*      form = formId ? RE::TESForm::LookupByID(*formId) : nullptr;
            if (!form) {
                Ignore(a_message, "no such form");
                return;
            }
            const std::string name = form->GetName() ? form->GetName() : "";
            if (name.empty()) {
                SKSE::log::debug("[cheats] copy {:08X}: it has no name", *formId);
                return;
            }
            if (Index::SetClipboard(name)) {
                RE::SendHUDMessage::ShowHUDMessage(std::format("{} copied", name).c_str(), nullptr, false);
            }
        }

        // "order|<order>" and "lastsearch|<text>": kept for the next show.
        void RememberOrder(std::string_view a_message, std::string_view a_order)
        {
            if (!Model::OrderOf(a_order)) {
                Ignore(a_message, "no such order");
                return;
            }
            const std::scoped_lock lock{ g_lock };
            g_order = a_order;
        }

        void RememberSearch(std::string_view a_message, std::string_view a_text)
        {
            auto text = StringOf(a_text);
            if (!text) {
                Ignore(a_message, "the text is not a JSON string");
                return;
            }
            const std::scoped_lock lock{ g_lock };
            g_lastSearch = std::move(*text);
        }

        // Which search the menu begins on, and the order and search last used this session. Read on the engine's
        // input thread: the remembered values only.
        Core::Json Client::State()
        {
            const std::scoped_lock lock{ g_lock };
            return { { "search", g_itemSearch ? "item" : "mod" }, { "order", g_order }, { "lastSearch", g_lastSearch } };
        }

        // The messages of docs/contracts/cheats.md. Anything else is logged and ignored.
        void Client::OnPage(std::string_view a_message)
        {
            const auto bar = a_message.find('|');
            const auto verb = a_message.substr(0, bar);
            const auto rest = bar == std::string_view::npos ? std::string_view{} : a_message.substr(bar + 1);
            const bool argued = bar != std::string_view::npos;
            if (verb == "paste" && !argued) {
                g_shell.Update({ { "clipboard", Index::Clipboard() } });
            } else if (verb == "nomodel" && !argued) {
                NoModel();
            } else if (!argued) {
                Ignore(a_message, "not a message of the Cheat Menu's");
            } else if (verb == "mods") {
                SendMods(a_message, rest);
            } else if (verb == "search") {
                SendSearch(a_message, rest);
            } else if (verb == "items") {
                SendItems(a_message, rest);
            } else if (verb == "named") {
                SendNamed(a_message, rest);
            } else if (verb == "add") {
                AddOne(a_message, rest);
            } else if (verb == "addall") {
                AddAll(a_message, rest);
            } else if (verb == "card") {
                SendCard(a_message, rest);
            } else if (verb == "copy") {
                Copy(a_message, rest);
            } else if (verb == "order") {
                RememberOrder(a_message, rest);
            } else if (verb == "lastsearch") {
                RememberSearch(a_message, rest);
            } else {
                Ignore(a_message, "not a message of the Cheat Menu's");
            }
        }

        // Escape or the pad's B on the first screen, or the host ending the page (a load screen).
        void Client::Close()
        {
            CloseMenu();
        }

        class CheatsSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "cheats"; }
            Core::Json       Defaults() const override { return { { "modKey", "Shift+Digit5" }, { "itemKey", "Shift+Digit6" } }; }
            bool             Switchable() const override { return false; }

            Core::Json Panel() const override
            {
                return { { "title", "Cheats" },
                    { "fields", Core::Json::array({
                                    { { "key", "modKey" }, { "label", "Mod Search" }, { "kind", "key" }, { "combo", true } },
                                    { { "key", "itemKey" }, { "label", "Item Search" }, { "kind", "key" }, { "combo", true } },
                                }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[cheats] not on VR, as the Tab menu is not");
                    return false;
                }
                auto* ui = RE::UI::GetSingleton();
                if (!ui) {
                    return false;
                }
                if (!g_registered) {
                    ui->Register(kMenuName, &CheatMenu::Create);
                    g_registered = true;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    SKSE::log::error("[cheats] the cheat menu could not be put in the engine's table");
                    g_shell.Stop();
                    return false;
                }
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_events);
                ReadKeys(a_settings);
                g_on = true;
                if (Enabled()) {
                    StartKeys();
                }
                return true;
            }

            void Disable() override
            {
                g_on = false;
                SwitchOff();
                RE::UI::GetSingleton()->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_events);
                Core::Frame::Unuse(g_watch);
                g_shell.Stop();
                g_shadow.Remove();
            }

            // The keys changed in Lodestar Settings or the file.
            void Configure(const Core::Json& a_settings) override
            {
                ReadKeys(a_settings);
                Keys::Bind(g_modKey, g_itemKey);
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface(Core::SettingsStore& a_settings)
    {
        const Core::Json core = a_settings.Get("core");
        g_enabled = !core.is_object() || core.value("cheats", true);
        a_settings.Subscribe("core", OnCore);
        return std::make_unique<CheatsSurface>();
    }

    bool Enabled()
    {
        return g_enabled;
    }

    void Open(bool a_itemSearch)
    {
        if (Core::OStim::IsSceneRunning()) {
            SKSE::log::debug("[cheats] OStim scene is running: the cheat menu does not open");
            return;
        }
        if (!Enabled()) {
            SKSE::log::debug("[cheats] Enable Cheats is off: the cheat menu does not open");
            return;
        }
        if (!g_on || !g_shell.Ready()) {
            SKSE::log::warn("[cheats] the page is not ready: the cheat menu does not open");
            return;
        }
        if (MenuOpen()) {
            SKSE::log::debug("[cheats] the cheat menu is open already");
            return;
        }
        {
            const std::scoped_lock lock{ g_lock };
            g_itemSearch = a_itemSearch;
        }
        SKSE::log::info("[cheats] the cheat menu opens on {}", a_itemSearch ? "Item Search" : "Mod Search");
        if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
            queue->AddMessage(kMenuName, RE::UI_MESSAGE_TYPE::kShow, nullptr);
        }
    }
}
