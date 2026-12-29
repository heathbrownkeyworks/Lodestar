#include "surfaces/bestiary/Bestiary.h"

#include <DirectXTex.h>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <sstream>
#include <unordered_map>

#include "core/Frame.h"
#include "core/Host.h"
#include "core/KeyNames.h"
#include "core/MenuShell.h"
#include "core/Takeover.h"
#include "surfaces/bestiary/Model.h"
#include "surfaces/notifications/Tap.h"

#undef PlaySound  // Windows' macro, which would rename the game's function

namespace Lodestar::Bestiary
{
    namespace
    {
        // The Bestiary's menu (its DLL's BestiaryMenu::MENU_NAME), and the clip its DLL calls.
        constexpr auto kMenuName = "BestiaryMenu";
        constexpr auto kRoot = "_root.BestiaryMenu_mc";

        // The Bestiary's always-open HUD pop-up for new entries (its DLL's HUDWidget::MENU_NAME).
        constexpr auto        kWidgetMenuName = "BestiaryWidget";
        constexpr auto        kWidgetRoot = "_root.BestiaryWidget_mc";
        constexpr const char* kWidgetPrepared = "LodestarBestiaryWidget";
        constexpr const char* kKeptWidgetLabel = "LodestarGetLabelText";
        constexpr const char* kKeptWidgetShow = "LodestarShowNotification";
        constexpr const char* kWidgetOpenSound = "UIMenuBladeOpenSD";

        // Marks a movie whose functions Lodestar stands in for already.
        constexpr const char* kPrepared = "LodestarBestiary";

        // The Bestiary's INI, which it reads from the game's folder as it loads.
        constexpr auto kIni = "Data/Dragonborns Bestiary.ini";

        // How long the plugin waits for the DLL's list once the menu has opened before it gives the menu back.
        constexpr auto kDataWait = std::chrono::milliseconds(1500);

        // The side of a picture the page is sent, in pixels: the Bestiary's are 720, and the page draws them at
        // most about this tall at 1440 lines.
        constexpr std::size_t kPictureSide = 384;

        // The movie's functions the DLL calls, which Lodestar stands in for, and where the movie's own are kept.
        enum class Fn
        {
            kResistance,
            kLastEntry,
            kList,
            kCount
        };

        struct Wrapped
        {
            Fn          fn;
            const char* name;
            const char* kept;
        };

        constexpr Wrapped kFunctions[]{
            { Fn::kResistance, "getResistanceMod", "LodestarGetResistanceMod" },
            { Fn::kLastEntry, "getLastEntry", "LodestarGetLastEntry" },
            { Fn::kList, "getAllCreaturesLists", "LodestarGetAllCreaturesLists" },
        };

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ kMenuName };
        Core::Shadow    g_widgetShadow{ kWidgetMenuName };
        Client          g_client;
        Core::MenuShell g_shell{ "bestiary", g_shadow, g_client, Core::MenuShell::Pad::kActions };

        // Where the menu is.
        enum class Phase
        {
            kNone,      // not open, or open as the Bestiary's own
            kWaiting,   // open with its movie hidden, the DLL's list to come
            kReady,     // the list has come: the page has the book, or has it in its next show
            kGivenBack,  // the movie is in view and answers for itself
            kClosing     // the page closed it through the Bestiary's CloseMenu, and it has yet to go
        };

        // Written on the thread the engine builds menus on (Wants), the one it tells of menus on and the game
        // thread: under the lock. The shell's lock may be held when it is taken, never the other way round.
        std::atomic_bool                      g_started{ false };
        std::atomic_bool                      g_surfaceEnabled{ false };
        std::mutex                            g_lock;
        Phase                                 g_phase = Phase::kNone;
        std::chrono::steady_clock::time_point g_since;
        const RE::GFxMovie*                   g_movie = nullptr;  // the menu's movie; compared only
        bool                                  g_prepared = false;
        bool                                  g_synthetic = false;  // empty carrier + C++ _root.BestiaryMenu_mc
        std::string                           g_resistance;
        std::string                           g_lastEntry;
        Core::Json                            g_book;  // what the page draws from, once the list has come
        bool                                  g_marks = false;

        void Enter(Phase a_phase)
        {
            g_phase = a_phase;
            g_since = std::chrono::steady_clock::now();
        }

        void Forget()
        {
            Enter(Phase::kNone);
            g_movie = nullptr;
            g_prepared = false;
            g_synthetic = false;
            g_resistance.clear();
            g_lastEntry.clear();
            g_book = nullptr;
            g_marks = false;
        }

        // Closing takes the Bestiary's blur off, so it is done once for each opening: true for the first close of the
        // menu that is open, false after. A close that has not taken the menu away a second later may be tried again.
        bool TakeClose()
        {
            const std::scoped_lock lock{ g_lock };
            const bool stuck = g_phase == Phase::kClosing && std::chrono::steady_clock::now() - g_since > std::chrono::seconds(1);
            if (g_phase != Phase::kWaiting && g_phase != Phase::kReady && !stuck) {
                return false;
            }
            if (stuck) {
                SKSE::log::warn("[bestiary] the last close did not take the menu away: closed again");
            }
            Enter(Phase::kClosing);
            return true;
        }

        // Whether the menu's delegate answers a_callback: version 1.6's has CloseMenu and MarkEntryRead, 1.5's only
        // PlaySound.
        bool Answers(const char* a_callback)
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(kMenuName) : nullptr;
            return menu && menu->fxDelegate && menu->fxDelegate->callbacks.Get(RE::GString{ a_callback }) != nullptr;
        }

        // Closes the menu as the Bestiary closes it. Version 1.6 has a callback for it, CloseMenu, which takes the
        // entry to open on next time (none keeps the one it has). Version 1.5 closes from its DLL's key handler,
        // which hears no key while the page has the keyboard: what that handler does is done here, and the DLL's
        // last entry stays as it was (the page keeps its own until the game quits). Game thread.
        void CloseAsItsOwn(const std::string& a_entry)
        {
            if (Answers("CloseMenu")) {
                const RE::GFxValue entry{ a_entry.c_str() };
                g_shadow.Call("CloseMenu", a_entry.empty() ? std::span<const RE::GFxValue>{} : std::span<const RE::GFxValue>{ &entry, 1 });
                return;
            }
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->IsMenuOpen(kMenuName)) {
                SKSE::log::warn("[bestiary] the page closed the Bestiary with its menu gone");
                return;
            }
            SKSE::log::debug("[bestiary] the Bestiary has no CloseMenu (version 1.5): closed as its DLL closes it");
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(kMenuName, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
            RE::PlaySound("UIJournalClose");
            if (auto* blur = RE::UIBlurManager::GetSingleton()) {
                blur->DecrementBlurCount();
            }
        }

        std::string StringOf(const RE::GFxValue& a_value)
        {
            return a_value.IsString() && a_value.GetString() ? a_value.GetString() : std::string{};
        }

        // A file through the game's files: loose, or in an archive.
        std::optional<std::string> ReadGameFile(const std::string& a_path)
        {
            constexpr std::uint32_t      kLargest = 32u << 20;
            RE::BSResourceNiBinaryStream stream{ a_path };
            if (!stream.good() || !stream.stream || !stream.stream->totalSize || stream.stream->totalSize > kLargest) {
                return std::nullopt;
            }
            std::string bytes(stream.stream->totalSize, '\0');
            if (!stream.read(bytes.data(), static_cast<std::uint32_t>(bytes.size()))) {
                return std::nullopt;
            }
            return bytes;
        }

        // A creature's file, by its path under Interface\creatures with forward slashes, cached for the session so
        // reopening the Bestiary does not re-read ~3 files per unlocked variant on the game thread.
        std::mutex                                                   g_creatureFileLock;
        std::unordered_map<std::string, std::optional<std::string>>  g_creatureFiles;

        std::optional<std::string> ReadCreatureFile(const std::string& a_path)
        {
            {
                const std::scoped_lock lock{ g_creatureFileLock };
                if (const auto it = g_creatureFiles.find(a_path); it != g_creatureFiles.end()) {
                    return it->second;
                }
            }
            std::string path = "Interface\\creatures\\" + a_path;
            std::ranges::replace(path, '/', '\\');
            auto                   bytes = ReadGameFile(path);
            const std::scoped_lock lock{ g_creatureFileLock };
            g_creatureFiles[a_path] = bytes;
            return bytes;
        }

        // The Bestiary's key, as the page names it. Read each time the menu opens: the INI is the player's to edit.
        std::string Hotkey()
        {
            std::ifstream     file{ kIni };
            std::stringstream text;
            text << file.rdbuf();
            return std::string{ Core::KeyName(HotkeyOf(text.str())) };
        }

        // The movie answers for itself from here on: the page goes and the movie comes into view. When only our
        // synthetic carrier sits underneath (no bestiarymenu.swf), close the menu instead of revealing an empty
        // modal carrier. Game thread, no lock held.
        void GiveBack(std::string_view a_why)
        {
            bool synthetic = false;
            {
                const std::scoped_lock lock{ g_lock };
                if (g_phase == Phase::kNone || g_phase == Phase::kGivenBack) {
                    return;
                }
                synthetic = g_synthetic;
                Enter(Phase::kGivenBack);
            }
            if (DecideGiveBack(synthetic) == GiveBackAction::kCloseMenu) {
                SKSE::log::warn("[bestiary] {}: no Flash Bestiary movie to fall back to; closing menu", a_why);
                g_shell.GiveBack();
                CloseAsItsOwn({});
                return;
            }
            SKSE::log::info("[bestiary] {}: the Bestiary's own menu is shown", a_why);
            g_shell.GiveBack();
        }

        // ---- What the DLL hands the movie ----

        // A stand-in was called: the movie's own has run. On the DLL's UI task, the game thread.
        void Heard(Fn a_fn, const RE::GFxMovie* a_movie, std::span<const RE::GFxValue> a_args)
        {
            const std::string text = a_args.empty() ? std::string{} : StringOf(a_args[0]);
            std::string       resistance;
            std::string       lastEntry;
            {
                const std::scoped_lock lock{ g_lock };
                if (a_movie != g_movie || g_phase != Phase::kWaiting) {
                    return;
                }
                if (a_fn == Fn::kResistance) {
                    g_resistance = text;
                    return;
                }
                if (a_fn == Fn::kLastEntry) {
                    g_lastEntry = text;
                    return;
                }
                resistance = g_resistance;
                lastEntry = g_lastEntry;
            }
            // The list: the book is made from it and the files, outside the lock (it reads files).
            const auto list = ParseList(text);
            const auto hotkey = Hotkey();
            auto       book = Book(list, resistance, lastEntry, hotkey, ReadCreatureFile);
            SKSE::log::debug("[bestiary] the DLL's list: {} creature{} unlocked, resistances for \"{}\", version {}", list.creatures.size(),
                list.creatures.size() == 1 ? "" : "s", resistance, list.marks ? "1.6 or later" : "1.5");
            {
                const std::scoped_lock lock{ g_lock };
                if (a_movie != g_movie || g_phase != Phase::kWaiting) {
                    return;
                }
                g_book = book;
                g_marks = list.marks;
                Enter(Phase::kReady);
            }
            // The page is most likely up already, drawing nothing yet: it has the book now. If it is not, its show
            // carries the book (State).
            g_shell.Update({ { "book", std::move(book) } });
        }

        // Stands in for one of the movie's functions. The movie's own runs first, so the movie is ready to take
        // over if the menu is given back.
        class StandIn : public RE::GFxFunctionHandler
        {
        public:
            explicit StandIn(const Wrapped& a_function) :
                _function(a_function)
            {}

            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    RE::GFxValue kept;
                    if (a_params.thisPtr->GetMember(_function.kept, &kept) && !kept.IsUndefined()) {
                        a_params.thisPtr->Invoke(_function.kept, a_params.retVal, a_params.args, a_params.argCount);
                    }
                }
                Heard(_function.fn, a_params.movie, { a_params.args, a_params.args ? a_params.argCount : 0 });
            }

        private:
            const Wrapped& _function;
        };

        std::once_flag                                                                       g_made;
        std::array<RE::GPtr<RE::GFxFunctionHandler>, static_cast<std::size_t>(Fn::kCount)> g_handlers;

        RE::GFxFunctionHandler* HandlerOf(const Wrapped& a_function)
        {
            std::call_once(g_made, [] {
                for (const auto& function : kFunctions) {
                    g_handlers[static_cast<std::size_t>(function.fn)] = RE::make_gptr<StandIn>(function);
                }
            });
            return g_handlers[static_cast<std::size_t>(a_function.fn)].get();
        }

        // Puts Lodestar's functions in the movie, once for each movie. False when the clip or one of the functions
        // is not there (yet): then none is put in.
        bool Prepare(RE::GFxMovie& a_movie)
        {
            RE::GFxValue root;
            if (!a_movie.GetVariable(&root, kRoot) || !root.IsObject()) {
                return false;
            }
            RE::GFxValue marked;
            if (root.GetMember(kPrepared, &marked) && !marked.IsUndefined()) {
                return true;
            }
            std::array<RE::GFxValue, std::size(kFunctions)> own;
            for (std::size_t i = 0; i < own.size(); ++i) {
                if (!root.GetMember(kFunctions[i].name, &own[i]) || own[i].IsUndefined()) {
                    SKSE::log::warn("[bestiary] {} has no {}", kRoot, kFunctions[i].name);
                    return false;
                }
            }
            for (std::size_t i = 0; i < own.size(); ++i) {
                RE::GFxValue standIn;
                a_movie.CreateFunction(&standIn, HandlerOf(kFunctions[i]));
                if (!root.SetMember(kFunctions[i].kept, own[i]) || !root.SetMember(kFunctions[i].name, standIn)) {
                    SKSE::log::warn("[bestiary] could not stand in for {}.{}", kRoot, kFunctions[i].name);
                }
            }
            root.SetMember(kPrepared, RE::GFxValue{ true });
            return true;
        }

        // Gives a BestiaryMenu whose own bestiarymenu.swf failed to load (missing SkyUI's skyui/buttonart.swf) an
        // empty carrier movie and wires up its FxDelegate so DragonbornsBestiary.dll's MenuOpenCloseEvent never
        // dereferences a null uiMovie and its native callbacks (CloseMenu, MarkEntryRead, PlaySound) work normally.
        bool AttachCarrier(RE::IMenu& a_menu)
        {
            if (!a_menu.uiMovie) {
                auto* scaleform = RE::BSScaleformManager::GetSingleton();
                if (!scaleform) {
                    return false;
                }
                if (!scaleform->LoadMovie(&a_menu, a_menu.uiMovie, "magelightfocus") || !a_menu.uiMovie) {
                    scaleform->LoadMovie(&a_menu, a_menu.uiMovie, "fader");
                }
                if (!a_menu.uiMovie) {
                    return false;
                }
            }
            if (!a_menu.fxDelegate) {
                a_menu.fxDelegate = RE::make_gptr<RE::FxDelegate>();
                a_menu.fxDelegate->RegisterHandler(&a_menu);
                a_menu.uiMovie->SetState(RE::GFxState::StateType::kExternalInterface, a_menu.fxDelegate.get());
            }
            return true;
        }

        // Creates _root.BestiaryMenu_mc directly in C++ on the empty carrier movie. DragonbornsBestiary.dll's
        // GFxValue::Invoke does not null-check objectInterface, so this object must exist even in guard-and-close
        // mode; when a_bindHandlers is true, Lodestar's stand-ins are attached directly to it.
        bool PrepareSynthetic(RE::GFxMovie& a_movie, bool a_bindHandlers)
        {
            RE::GFxValue root;
            a_movie.CreateObject(&root);
            if (!root.IsObject()) {
                SKSE::log::warn("[bestiary] could not create synthetic {}", kRoot);
                return false;
            }
            if (a_bindHandlers) {
                for (const auto& function : kFunctions) {
                    RE::GFxValue standIn;
                    a_movie.CreateFunction(&standIn, HandlerOf(function));
                    if (!root.SetMember(function.name, standIn)) {
                        SKSE::log::warn("[bestiary] could not bind {}.{}", kRoot, function.name);
                        return false;
                    }
                }
                root.SetMember(kPrepared, RE::GFxValue{ true });
            }
            return a_movie.SetVariable(kRoot, root);
        }

        // Prevents DragonbornsBestiary.dll's null-uiMovie CTD when bestiarymenu.swf failed to load and Lodestar is
        // not showing its Bestiary page: attaches a hidden dummy carrier + empty _root.BestiaryMenu_mc so the DLL's
        // MenuOpenCloseEvent runs safely, then closes the menu cleanly on the game thread so blur count stays balanced.
        void GuardAndClose(RE::IMenu& a_menu, bool a_surfaceEnabled)
        {
            if (!AttachCarrier(a_menu)) {
                SKSE::log::error("[bestiary] bestiarymenu.swf failed to load and no carrier movie was available");
                return;
            }
            PrepareSynthetic(*a_menu.uiMovie, false);
            a_menu.uiMovie->SetVariable("_root._visible", RE::GFxValue{ false });
            SKSE::log::warn(
                "[bestiary] bestiarymenu.swf failed to load (missing SkyUI skyui/buttonart.swf) while Lodestar's Bestiary surface is {}: closing cleanly to prevent CTD",
                a_surfaceEnabled ? "not ready yet" : "disabled");
            SKSE::GetTaskInterface()->AddTask([a_surfaceEnabled] {
                auto* ui = RE::UI::GetSingleton();
                if (ui && ui->IsMenuOpen(kMenuName)) {
                    CloseAsItsOwn({});
                }
                if (!a_surfaceEnabled) {
                    RE::SendHUDMessage::ShowHUDMessage("Lodestar: Bestiary requires Lodestar's Bestiary UI or SkyUI.", nullptr, false);
                }
            });
        }

        void WatchOpen();

        // On the thread the engine builds menus on, with the Bestiary's menu just built: hidden for the page, and its
        // functions Lodestar's before the DLL's task can call them.
        bool Wants(RE::IMenu& a_menu)
        {
            const bool surfaceEnabled = g_surfaceEnabled.load(std::memory_order_relaxed);
            const auto action = DecideHost(a_menu.uiMovie != nullptr, surfaceEnabled, g_shell.Ready());
            switch (action) {
            case HostAction::kPassThrough:
                return false;
            case HostAction::kGuardAndClose:
                GuardAndClose(a_menu, surfaceEnabled);
                return false;
            case HostAction::kMountSynthetic:
                {
                    if (!AttachCarrier(a_menu) || !PrepareSynthetic(*a_menu.uiMovie, true)) {
                        GuardAndClose(a_menu, surfaceEnabled);
                        return false;
                    }
                    auto* movie = a_menu.uiMovie.get();
                    {
                        const std::scoped_lock lock{ g_lock };
                        Forget();
                        g_movie = movie;
                        g_prepared = true;
                        g_synthetic = true;
                        Enter(Phase::kWaiting);
                    }
                    WatchOpen();
                    SKSE::log::info(
                        "[bestiary] bestiarymenu.swf did not load (missing SkyUI import): hosting Bestiary on empty carrier for Lodestar's page");
                    return true;
                }
            case HostAction::kShadowMovie:
                {
                    auto*      movie = a_menu.uiMovie.get();
                    const bool prepared = Prepare(*movie);
                    {
                        const std::scoped_lock lock{ g_lock };
                        Forget();
                        g_movie = movie;
                        g_prepared = prepared;
                        g_synthetic = false;
                        Enter(Phase::kWaiting);
                    }
                    WatchOpen();
                    SKSE::log::debug("[bestiary] the Bestiary's menu opened: hidden for the page; its functions {}",
                        prepared ? "are Lodestar's" : "are not there yet");
                    return true;
                }
            }
            return false;
        }

        RE::IMenu* Build()
        {
            RE::IMenu* menu = g_shadow.Build();
            // Even when g_shadow.Build() skipped Wants() (e.g. during an OStim scene or while menus are hidden),
            // never return a null uiMovie to DragonbornsBestiary.dll, which dereferences it unconditionally.
            if (menu && !menu->uiMovie) {
                GuardAndClose(*menu, g_surfaceEnabled.load(std::memory_order_relaxed));
            }
            return menu;
        }

        // ---- The Bestiary's HUD pop-up (BestiaryWidget) ----

        std::mutex       g_widgetLock;
        std::string      g_widgetLabel;
        std::atomic_bool g_widgetPassedThrough{ false };

        std::string TranslateNewEntryHeader()
        {
            std::string header;
            if (SKSE::Translation::Translate("$NEW_ENTRY", header) && !header.empty() && header != "$NEW_ENTRY") {
                return header;
            }
            return "Bestiary Entry Added";
        }

        void ForwardWidgetCall(const RE::GFxFunctionHandler::Params& a_params, const char* a_kept)
        {
            if (a_params.thisPtr) {
                RE::GFxValue kept;
                if (a_params.thisPtr->GetMember(a_kept, &kept) && !kept.IsUndefined()) {
                    a_params.thisPtr->Invoke(a_kept, a_params.retVal, a_params.args, a_params.argCount);
                }
            }
        }

        // Stands in for _root.BestiaryWidget_mc.getLabelText(name): forwards to Flash so fallback stays in sync,
        // and remembers the creature name for the ShowNotification(true) call that follows immediately.
        class WidgetLabelHandler final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                ForwardWidgetCall(a_params, kKeptWidgetLabel);
                const std::string      label = a_params.args && a_params.argCount > 0 ? StringOf(a_params.args[0]) : std::string{};
                const std::scoped_lock lock{ g_widgetLock };
                g_widgetLabel = label;
            }
        };

        // Stands in for _root.BestiaryWidget_mc.ShowNotification(show): routes new-entry pop-ups to Lodestar's
        // notifications surface when both Bestiary and Notifications are active, leaving bestiarywidget.swf on
        // its hidden frame; falls back to Flash otherwise.
        class WidgetShowHandler final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                const bool show = a_params.args && a_params.argCount > 0 &&
                                  (a_params.args[0].IsBool()
                                          ? a_params.args[0].GetBool()
                                          : (a_params.args[0].IsNumber() && a_params.args[0].GetNumber() != 0.0));
                if (!show) {
                    if (g_widgetPassedThrough.exchange(false, std::memory_order_acq_rel) ||
                        !g_surfaceEnabled.load(std::memory_order_relaxed)) {
                        ForwardWidgetCall(a_params, kKeptWidgetShow);
                    }
                    return;
                }
                if (g_surfaceEnabled.load(std::memory_order_relaxed)) {
                    std::string label;
                    {
                        const std::scoped_lock lock{ g_widgetLock };
                        label = g_widgetLabel;
                    }
                    const std::string line = FormatEntryNotice(TranslateNewEntryHeader(), label);
                    if (Notifications::Tap::Push(line.c_str())) {
                        g_widgetPassedThrough.store(false, std::memory_order_release);
                        if (Core::Host::MenusShowing()) {
                            RE::PlaySound(kWidgetOpenSound);
                        }
                        SKSE::log::debug("[bestiary] routed widget unlock to notifications: \"{}\"", line);
                        return;
                    }
                }
                g_widgetPassedThrough.store(true, std::memory_order_release);
                ForwardWidgetCall(a_params, kKeptWidgetShow);
            }
        };

        std::once_flag                   g_widgetHandlersMade;
        RE::GPtr<RE::GFxFunctionHandler> g_widgetLabelHandler;
        RE::GPtr<RE::GFxFunctionHandler> g_widgetShowHandler;

        bool PrepareWidget(RE::GFxMovie& a_movie)
        {
            RE::GFxValue root;
            if (!a_movie.GetVariable(&root, kWidgetRoot) || !root.IsObject()) {
                return false;
            }
            RE::GFxValue marked;
            if (root.GetMember(kWidgetPrepared, &marked) && !marked.IsUndefined()) {
                return true;
            }
            RE::GFxValue ownLabel;
            RE::GFxValue ownShow;
            if (!root.GetMember("getLabelText", &ownLabel) || ownLabel.IsUndefined() ||
                !root.GetMember("ShowNotification", &ownShow) || ownShow.IsUndefined()) {
                return false;
            }
            std::call_once(g_widgetHandlersMade, [] {
                g_widgetLabelHandler = RE::make_gptr<WidgetLabelHandler>();
                g_widgetShowHandler = RE::make_gptr<WidgetShowHandler>();
            });
            RE::GFxValue labelStandIn;
            RE::GFxValue showStandIn;
            a_movie.CreateFunction(&labelStandIn, g_widgetLabelHandler.get());
            a_movie.CreateFunction(&showStandIn, g_widgetShowHandler.get());
            if (!root.SetMember(kKeptWidgetLabel, ownLabel) || !root.SetMember("getLabelText", labelStandIn) ||
                !root.SetMember(kKeptWidgetShow, ownShow) || !root.SetMember("ShowNotification", showStandIn)) {
                SKSE::log::warn("[bestiary] could not stand in for {}'s functions", kWidgetRoot);
                return false;
            }
            root.SetMember(kWidgetPrepared, RE::GFxValue{ true });
            return true;
        }

        bool PrepareWidgetIfOpen()
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(kWidgetMenuName) : nullptr;
            if (menu && menu->uiMovie && PrepareWidget(*menu->uiMovie)) {
                SKSE::log::debug("[bestiary] the Bestiary widget's functions are Lodestar's");
                return true;
            }
            return false;
        }

        void QueuePrepareWidget()
        {
            if (auto* tasks = SKSE::GetTaskInterface()) {
                tasks->AddUITask([] { PrepareWidgetIfOpen(); });
            }
        }

        bool WantsWidget(RE::IMenu&)
        {
            return false;  // Leave _root._visible alone so fallback to bestiarywidget.swf works when off.
        }

        RE::IMenu* BuildWidget()
        {
            RE::IMenu* menu = g_widgetShadow.Build();
            if (menu && menu->uiMovie && PrepareWidget(*menu->uiMovie)) {
                SKSE::log::debug("[bestiary] the Bestiary widget's functions are Lodestar's");
            }
            return menu;
        }

        // ---- Pictures ----

        // Base64, for a data URL.
        std::string Base64(const std::uint8_t* a_data, std::size_t a_size)
        {
            constexpr char kDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            std::string    out;
            out.reserve((a_size + 2) / 3 * 4);
            for (std::size_t i = 0; i < a_size; i += 3) {
                const std::uint32_t n = (a_data[i] << 16) | (i + 1 < a_size ? a_data[i + 1] << 8 : 0) | (i + 2 < a_size ? a_data[i + 2] : 0);
                out += kDigits[(n >> 18) & 63];
                out += kDigits[(n >> 12) & 63];
                out += i + 1 < a_size ? kDigits[(n >> 6) & 63] : '=';
                out += i + 2 < a_size ? kDigits[n & 63] : '=';
            }
            return out;
        }

        // A .dds as a PNG data URL no wider or taller than kPictureSide, tagged sRGB: a PNG from DirectXTex for a
        // texture that is not sRGB carries a gamma of 1.0, which a browser draws far too light. Empty when it will
        // not decode. The worker's thread.
        std::string Decode(const std::string& a_dds, const std::string& a_key)
        {
            DirectX::TexMetadata  meta{};
            DirectX::ScratchImage image;
            if (FAILED(DirectX::LoadFromDDSMemory(reinterpret_cast<const std::uint8_t*>(a_dds.data()), a_dds.size(), DirectX::DDS_FLAGS_NONE, &meta, image))) {
                SKSE::log::warn("[bestiary] the picture {} is not a .dds the plugin can read", a_key);
                return {};
            }
            const auto*           first = image.GetImage(0, 0, 0);
            if (!first) {
                SKSE::log::warn("[bestiary] the picture {} has no image data", a_key);
                return {};
            }
            const auto            target = DirectX::IsSRGB(meta.format) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
            DirectX::ScratchImage rgba;
            HRESULT               result = S_OK;
            if (meta.format == target) {
                result = rgba.InitializeFromImage(*first);
            } else if (DirectX::IsCompressed(meta.format)) {
                result = DirectX::Decompress(*first, target, rgba);
            } else {
                result = DirectX::Convert(*first, target, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, rgba);
            }
            if (FAILED(result)) {
                SKSE::log::warn("[bestiary] the picture {} could not be decoded ({:08X})", a_key, static_cast<std::uint32_t>(result));
                return {};
            }
            const DirectX::Image* out = rgba.GetImage(0, 0, 0);
            if (!out) {
                SKSE::log::warn("[bestiary] the picture {} produced no RGBA image", a_key);
                return {};
            }
            DirectX::ScratchImage smaller;
            const std::size_t     longest = (std::max)(meta.width, meta.height);
            if (longest > kPictureSide) {
                const std::size_t width = (std::max)(std::size_t{ 1 }, meta.width * kPictureSide / longest);
                const std::size_t height = (std::max)(std::size_t{ 1 }, meta.height * kPictureSide / longest);
                if (SUCCEEDED(DirectX::Resize(*out, width, height, DirectX::TEX_FILTER_DEFAULT, smaller))) {
                    if (const auto* resized = smaller.GetImage(0, 0, 0)) {
                        out = resized;
                    }
                }
            }
            DirectX::Blob png;
            const HRESULT saved = DirectX::SaveToWICMemory(*out, DirectX::WIC_FLAGS_FORCE_SRGB, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), png);
            if (FAILED(saved)) {
                SKSE::log::warn("[bestiary] the picture {} could not be made a PNG ({:08X})", a_key, static_cast<std::uint32_t>(saved));
                return {};
            }
            return "data:image/png;base64," + Base64(static_cast<const std::uint8_t*>(png.GetBufferPointer()), png.GetBufferSize());
        }

        // Decodes pictures off the game thread, one at a time in the order asked, and hands each to the game thread
        // to send. Its thread has COM for WIC.
        class Pictures
        {
        public:
            ~Pictures()
            {
                Stop();
            }

            void Start()
            {
                if (_thread.joinable()) {
                    return;
                }
                _thread = std::jthread([this](std::stop_token a_stop) { Run(a_stop); });
            }

            void Stop()
            {
                if (_thread.joinable()) {
                    _thread.request_stop();
                    _wake.notify_all();
                    _thread.join();
                }
                const std::scoped_lock lock{ _lock };
                _jobs.clear();
            }

            // a_dds is the file's bytes, read on the game thread; empty when the game has no such file.
            void Add(std::string a_key, std::string a_dds)
            {
                {
                    const std::scoped_lock lock{ _lock };
                    _jobs.emplace_back(std::move(a_key), std::move(a_dds));
                }
                _wake.notify_one();
            }

        private:
            void Run(std::stop_token a_stop)
            {
                const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                while (!a_stop.stop_requested()) {
                    std::pair<std::string, std::string> job;
                    {
                        std::unique_lock lock{ _lock };
                        if (!_wake.wait(lock, a_stop, [&] { return !_jobs.empty(); }) || a_stop.stop_requested()) {
                            break;
                        }
                        job = std::move(_jobs.front());
                        _jobs.pop_front();
                    }
                    auto url = job.second.empty() ? std::string{} : Decode(job.second, job.first);
                    SKSE::GetTaskInterface()->AddTask([key = std::move(job.first), url = std::move(url)] {
                        g_shell.Update({ { "picture", { { "key", key }, { "url", url.empty() ? Core::Json(nullptr) : Core::Json(url) } } } });
                    });
                }
                if (SUCCEEDED(com)) {
                    CoUninitialize();
                }
            }

            std::mutex                                      _lock;
            std::condition_variable_any                     _wake;
            std::deque<std::pair<std::string, std::string>> _jobs;
            std::jthread                                    _thread;
        };

        Pictures g_pictures;

        // ---- The menu ----

        // Tells the plugin the menu has closed, and puts the stand-ins in a movie that was not ready for them.
        class Events final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                const std::string_view name = a_event && a_event->menuName.c_str() ? a_event->menuName.c_str() : "";
                if (name == kWidgetMenuName) {
                    if (a_event->opening) {
                        if (!PrepareWidgetIfOpen()) {
                            QueuePrepareWidget();
                        }
                    } else {
                        g_widgetPassedThrough.store(false, std::memory_order_release);
                    }
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (name != kMenuName) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->opening) {
                    if (!g_shadow.Hidden() && g_shadow.MsSinceBuilt() > 1000.0) {
                        SKSE::log::warn("[bestiary] the Bestiary's menu opened without Lodestar's builder: it draws as its own");
                    }
                    PrepareIfNeeded();
                    return RE::BSEventNotifyControl::kContinue;
                }
                const std::scoped_lock lock{ g_lock };
                if (g_phase != Phase::kNone) {
                    SKSE::log::debug("[bestiary] the Bestiary's menu closed");
                }
                Forget();
                return RE::BSEventNotifyControl::kContinue;
            }

            // The movie's clip may not have been there as the menu was built: tried again as it opens, before the
            // DLL's task, which is queued as the same event reaches the DLL.
            static void PrepareIfNeeded()
            {
                const RE::GFxMovie* movie = nullptr;
                {
                    const std::scoped_lock lock{ g_lock };
                    if (g_phase != Phase::kWaiting || g_prepared) {
                        return;
                    }
                    movie = g_movie;
                }
                auto*      ui = RE::UI::GetSingleton();
                const auto menu = ui ? ui->GetMenu(kMenuName) : nullptr;
                if (menu && menu->uiMovie && menu->uiMovie.get() == movie && Prepare(*menu->uiMovie)) {
                    const std::scoped_lock lock{ g_lock };
                    g_prepared = g_movie == movie;
                    SKSE::log::debug("[bestiary] the movie's functions are Lodestar's");
                }
            }
        };

        Events g_events;

        // One-shot installer: waits for DragonbornsBestiary.dll to register BestiaryMenu and BestiaryWidget
        // (it may register on kDataLoaded after Lodestar), installs their wrappers once, and unregisters itself.
        class InstallTick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                auto* ui = RE::UI::GetSingleton();
                if (ui) {
                    if (!_menuInstalled && ui->menuMap.find(RE::BSFixedString{ kMenuName }) != ui->menuMap.end()) {
                        if (g_shadow.Install(&Build, &Wants)) {
                            SKSE::log::info("[bestiary] the Bestiary's menu wrapper is installed");
                        }
                        _menuInstalled = true;
                    }
                    if (!_widgetInstalled && ui->menuMap.find(RE::BSFixedString{ kWidgetMenuName }) != ui->menuMap.end()) {
                        if (g_widgetShadow.Install(&BuildWidget, &WantsWidget)) {
                            SKSE::log::info("[bestiary] the Bestiary's widget wrapper is installed");
                        }
                        if (ui->IsMenuOpen(kWidgetMenuName)) {
                            QueuePrepareWidget();
                        }
                        _widgetInstalled = true;
                    }
                }
                if (_menuInstalled && _widgetInstalled) {
                    Core::Frame::Unuse(*this);
                    return;
                }
                if (++_tries == 600) {
                    if (!_menuInstalled) {
                        SKSE::log::info("[bestiary] no Bestiary menu in the game: The Dragonborn's Bestiary is not installed, nothing to draw");
                    }
                    Core::Frame::Unuse(*this);
                }
            }

            std::uint32_t _tries = 0;
            bool          _menuInstalled = false;
            bool          _widgetInstalled = false;
        };

        // Once a frame while waiting for the DLL's list after BestiaryMenu opens: tries the stand-ins again if
        // bestiarymenu.swf was not ready at build time, gives the menu back if the DLL's list never comes, and
        // unregisters itself once the menu is ready or closed.
        class WatchTick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                Events::PrepareIfNeeded();
                bool waiting = false;
                bool late = false;
                {
                    const std::scoped_lock lock{ g_lock };
                    waiting = g_phase == Phase::kWaiting;
                    late = waiting && std::chrono::steady_clock::now() - g_since > kDataWait;
                }
                if (!waiting) {
                    Core::Frame::Unuse(*this);
                    return;
                }
                if (late) {
                    Core::Frame::Unuse(*this);
                    GiveBack("the Bestiary's DLL never handed its menu the creatures");
                }
            }
        };

        InstallTick g_installTick;
        WatchTick   g_watchTick;

        void WatchOpen()
        {
            if (auto* tasks = SKSE::GetTaskInterface()) {
                tasks->AddTask([] {
                    if (!g_surfaceEnabled.load(std::memory_order_relaxed)) {
                        return;
                    }
                    bool waiting = false;
                    {
                        const std::scoped_lock lock{ g_lock };
                        waiting = g_phase == Phase::kWaiting;
                    }
                    if (waiting) {
                        Core::Frame::Use(g_watchTick);
                    }
                });
            }
        }

        Core::Json Client::State()
        {
            const std::scoped_lock lock{ g_lock };
            if (g_phase == Phase::kReady) {
                return g_book;
            }
            // The DLL's list is on its way: the page draws nothing until the book comes in an update.
            return Core::Json::object();
        }

        void Client::OnPage(std::string_view a_message)
        {
            const auto answer = ParseAnswer(a_message);
            if (!answer) {
                SKSE::log::debug("[bestiary] the page said what the plugin does not take: \"{}\"", a_message);
                return;
            }
            switch (answer->kind) {
            case Answer::Kind::kPicture:
                {
                    std::string path = "Interface\\creatures\\" + answer->value + ".dds";
                    std::ranges::replace(path, '/', '\\');
                    auto bytes = ReadGameFile(path);
                    if (!bytes) {
                        SKSE::log::debug("[bestiary] no picture {}", path);
                    }
                    g_pictures.Start();
                    g_pictures.Add(answer->value, bytes ? std::move(*bytes) : std::string{});
                    break;
                }
            case Answer::Kind::kRead:
                {
                    bool marks = false;
                    {
                        const std::scoped_lock lock{ g_lock };
                        marks = g_marks && g_phase == Phase::kReady;
                    }
                    if (marks) {
                        const RE::GFxValue id{ answer->value.c_str() };
                        g_shadow.Call("MarkEntryRead", std::span<const RE::GFxValue>{ &id, 1 });
                    }
                    break;
                }
            case Answer::Kind::kClose:
                {
                    if (!TakeClose()) {
                        SKSE::log::debug("[bestiary] the page closed the Bestiary twice: the second is not passed on");
                        break;
                    }
                    CloseAsItsOwn(answer->value);
                    break;
                }
            }
        }

        // The page lost the keyboard (a load screen): the Bestiary closes as its own menu would, keeping its entry.
        void Client::Close()
        {
            if (TakeClose()) {
                CloseAsItsOwn({});
            }
        }

        class BestiarySurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "bestiary"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "The Dragonborn's Bestiary" } }; }

            bool Enable(const Core::Json&) override
            {
                auto* ui = RE::UI::GetSingleton();
                if (!ui || !g_shell.Start()) {
                    return false;
                }
                Start();
                g_surfaceEnabled.store(true, std::memory_order_relaxed);
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_events);
                if (ui->IsMenuOpen(kWidgetMenuName)) {
                    QueuePrepareWidget();
                }
                return true;
            }

            // Switched off with the menu up: the page goes and the movie comes into view (or the menu closes if
            // hosted on an empty synthetic carrier). The menu builder wrapper stays installed as a zero-overhead
            // pass-through so a missing SkyUI import still cannot crash DragonbornsBestiary.dll.
            void Disable() override
            {
                g_surfaceEnabled.store(false, std::memory_order_relaxed);
                Core::Frame::Unuse(g_watchTick);
                if (auto* ui = RE::UI::GetSingleton()) {
                    ui->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_events);
                }
                g_pictures.Stop();
                g_shell.Stop();
                bool closeSynthetic = false;
                {
                    const std::scoped_lock lock{ g_lock };
                    closeSynthetic = g_synthetic && (g_phase == Phase::kWaiting || g_phase == Phase::kReady);
                    Forget();
                }
                if (closeSynthetic) {
                    CloseAsItsOwn({});
                } else {
                    g_shadow.Reveal();
                }
            }

            void Configure(const Core::Json&) override {}
        };
    }

    void Start()
    {
        if (!g_started.exchange(true, std::memory_order_relaxed)) {
            Core::Frame::Use(g_installTick);
        }
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<BestiarySurface>();
    }
}
