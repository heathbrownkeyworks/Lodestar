#include "surfaces/journal/Tabs.h"

#include "core/GfxJson.h"
#include "core/MovieCalls.h"

// The system tab's controls page: the game's bindings as the game lists them for its movie, binding another
// key or button to an action, and putting them back to the game's defaults.
//
// The list. The game writes the bindings to a list the movie hands it (RequestInputMappings, the list), for
// the device the game takes the player to use (the movie asks again when the game tells it of another): an
// entry for each action, with the action's name ("text", which the movie shows as the translation of "$" and
// that), the game's name for what is bound to it ("buttonName") and its place in the list ("sortIndex", which
// the movie sorts by). The page's list is one of Lodestar's own, asked for the same way: the movie's is left
// as the movie has it.
//
// Defaults. The movie hands the game its list (ResetControlsToDefaults) and asks for the bindings again. The
// game writes the bindings to the player's files when told to (SaveControls) and says when it has
// (SettingsSaved); the movie tells it a moment after its panel is left. Here it is told at once: the Journal
// can close from this page.
//
// Binding. The movie names the action to the game (StartRemapMode, the action's text and the list) and waits,
// taking no key itself (its bRemapMode), until the game tells it how that went (FinishRemapMode): the game
// reads the next key or button from its own input. The host keeps the keyboard and the pad from the game
// while a page has them, so the page lends them for that one press (MenuShell::LendKeys) and takes them back
// when the game has answered. The movie is told it is waiting, as it tells itself, so that it takes nothing
// of what follows the press: its own answer to FinishRemapMode ends that a moment later, and plays the
// game's sound. A new binding is written to the player's files as the defaults are, and the page gets the
// list anew. A movie that does not wait that way leaves binding to the game's own Journal.
//
// What the game does with the press (read from SkyrimSE.exe 1.6.1170: StartRemapMode's callback at
// 0x140991000, JournalInputMapping::RemapHandler::ProcessEvent at 0x1409909b0, the control map's remap at
// 0x140cd4a00 and 0x140cd6f80). StartRemapMode keeps the address of the action's text, not a copy of it, and
// reads the action's name from there when the press comes: the text has to stay where it is until the game
// has answered. The press is the first event of a frame's input that is a button going down: a pad's button
// when the game takes the player to be on the pad, a key or a mouse button otherwise. The control map looks
// for the action on that device in its input contexts, in their order, and binds the press in the first one
// that has it. It refuses (FinishRemapMode false) when no context has the action on that device, when that
// binding may not be changed, or when the button is another action's there whose binding may not be changed;
// otherwise the action that had the button gets the one this action had.
namespace Lodestar::Journal::Controls
{
    namespace
    {
        // The system tab's page in the Journal's movie and its list of bindings, the same in the game's own
        // movie (Interface/quest_journal.swf in Skyrim - Interface.bsa) and in SkyUI's. How the page has its
        // list filled is not: SkyUI's movies have a function for it, the game's own asks the game inline and
        // sorts the list with a function of the page's.
        constexpr const char* kMoviePage = "_root.QuestJournalFader.Menu_mc.SystemFader.Page_mc";
        constexpr const char* kMovieList = "MappingList";
        constexpr const char* kMovieAsk = "requestInputMappings";  // SkyUI's
        constexpr const char* kMovieSort = "inputMappingSort";     // the game's own
        constexpr const char* kMovieWaiting = "bRemapMode";  // the movie's page is waiting for the game to bind

        // The game's word that it has written the settings or the bindings, and where the movie's own
        // function for it is kept while Lodestar's has its place.
        constexpr const char* kSaved = "SettingsSaved";
        constexpr const char* kSavedKept = "LodestarControlsSettingsSaved";

        // The game's word on how a binding went, and where the movie's own function for it is kept.
        constexpr const char* kFinish = "FinishRemapMode";
        constexpr const char* kFinishKept = "LodestarFinishRemapMode";

        std::atomic_bool g_built{ false };    // a Journal has been built since Own last said what it found
        std::atomic_bool g_saving{ false };   // the page had the game write the bindings, and it has yet to say it has
        std::atomic_bool g_binding{ false };  // the page had the game wait for a press, and it has yet to say how that went

        // The text of the action the game waits for a press for, where the game reads it when the press comes
        // (StartRemapMode keeps its address). Changed only while the game waits for no press. Game thread.
        std::string g_action;

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // What the movie's text fields make of an action's name ("$Forward"): the player's language, or the
        // name as it is when the game has no translation for it.
        std::string Translated(const std::string& a_action)
        {
            const std::string key = "$" + a_action;
            std::string       text;
            return SKSE::Translation::Translate(key, text) && !text.empty() && text != key ? text : a_action;
        }

        // The movie's controls: its page of the system tab, that page's list and the list's bindings, and how
        // the page has its list filled: SkyUI's function (ask), or the game's own sort (sort).
        struct Panel
        {
            RE::GFxValue page;
            RE::GFxValue list;
            RE::GFxValue entries;
            RE::GFxValue ask;
            RE::GFxValue sort;
        };

        bool Find(Panel& a_panel)
        {
            const auto there = [](const RE::GFxValue& a_value) { return !a_value.IsUndefined() && !a_value.IsNull(); };
            auto*      movie = Movie();
            if (!movie || !movie->GetVariable(&a_panel.page, kMoviePage) || !a_panel.page.IsObject() ||
                !a_panel.page.GetMember(kMovieList, &a_panel.list) || !a_panel.list.IsObject() ||
                !a_panel.list.GetMember("entryList", &a_panel.entries) || !a_panel.entries.IsArray()) {
                return false;
            }
            const bool ask = a_panel.page.GetMember(kMovieAsk, &a_panel.ask) && there(a_panel.ask);
            const bool sort = a_panel.page.GetMember(kMovieSort, &a_panel.sort) && there(a_panel.sort);
            return ask || sort;
        }

        // Has the movie's own list filled anew, as the movie would: SkyUI's with its function, the game's own as
        // its ResetControlsToDefaults does (the list emptied, the game asked to fill it, sorted by the page's
        // function, and drawn again).
        bool Refill(Panel& a_panel)
        {
            if (!a_panel.ask.IsUndefined() && !a_panel.ask.IsNull()) {
                const RE::GFxValue update[]{ RE::GFxValue{ true } };
                return a_panel.page.Invoke(kMovieAsk, nullptr, update, std::size(update));
            }
            const RE::GFxValue from[]{ RE::GFxValue{ 0.0 }, RE::GFxValue{ static_cast<double>(a_panel.entries.GetArraySize()) } };
            const RE::GFxValue to[]{ a_panel.entries };
            const RE::GFxValue by[]{ a_panel.sort };
            return a_panel.entries.Invoke("splice", nullptr, from, std::size(from)) && Menu().Call("RequestInputMappings", to) &&
                   a_panel.entries.Invoke("sort", nullptr, by, std::size(by)) && a_panel.list.Invoke("UpdateList");
        }

        // The device a binding is on, by the game's name for what is bound, as the movie's table of button
        // pictures has the names: the pad's start with the kind of pad, the mouse's with "Mouse", and every
        // other is a key's. None for an action with nothing bound.
        std::optional<RE::INPUT_DEVICE> Device(std::string_view a_button)
        {
            const auto starts = [&](std::string_view a_with) {
                return a_button.size() >= a_with.size() && _strnicmp(a_button.data(), a_with.data(), a_with.size()) == 0;
            };
            if (a_button.empty()) {
                return std::nullopt;
            }
            return starts("360_") || starts("PS3_") ? RE::INPUT_DEVICE::kGamepad :
                   starts("Mouse")                  ? RE::INPUT_DEVICE::kMouse :
                                                      RE::INPUT_DEVICE::kKeyboard;
        }

        // Does the game keep the player from changing what is bound to this action? Its control map says for
        // each binding whether it may be changed. Yes only when the map has the action in play, on the device
        // the list shows it for (any, when nothing is bound), and lets none of those bindings be changed.
        bool Fixed(const std::string& a_action, std::string_view a_button)
        {
            const auto* controls = RE::ControlMap::GetSingleton();
            const auto* context = controls ? controls->controlMap[RE::UserEvents::INPUT_CONTEXT_ID::kGameplay] : nullptr;
            if (!context) {
                return false;
            }
            const auto on = Device(a_button);
            bool       found = false;
            for (const auto device : { RE::INPUT_DEVICE::kKeyboard, RE::INPUT_DEVICE::kMouse, RE::INPUT_DEVICE::kGamepad }) {
                if (on && *on != device) {
                    continue;
                }
                for (const auto& mapping : context->deviceMappings[device]) {
                    if (mapping.eventID == std::string_view{ a_action }) {
                        if (mapping.remappable) {
                            return false;
                        }
                        found = true;
                    }
                }
            }
            return found;
        }

        // What the control map has for an action, for the log: each binding of it, by input context and
        // device, with its key or button and whether it may be changed.
        std::string Mapped(const std::string& a_action)
        {
            const auto* controls = RE::ControlMap::GetSingleton();
            if (!controls) {
                return "no control map";
            }
            constexpr std::pair<RE::INPUT_DEVICE, const char*> kDevices[]{
                { RE::INPUT_DEVICE::kKeyboard, "keyboard" }, { RE::INPUT_DEVICE::kMouse, "mouse" }, { RE::INPUT_DEVICE::kGamepad, "pad" }
            };
            std::string text;
            for (std::size_t i = 0; i < std::size(controls->controlMap); ++i) {
                const auto* context = controls->controlMap[i];
                if (!context) {
                    continue;
                }
                for (const auto& [device, name] : kDevices) {
                    for (const auto& mapping : context->deviceMappings[device]) {
                        if (mapping.eventID == std::string_view{ a_action }) {
                            text += std::format("{}context {} {} 0x{:X} {}", text.empty() ? "" : ", ", i, name, mapping.inputKey,
                                mapping.remappable ? "may be changed" : "kept");
                        }
                    }
                }
            }
            return text.empty() ? "nothing" : text;
        }

        // Asks the game for the bindings as the movie does, with a list of Lodestar's own, and sends the page
        // what the game wrote, in the movie's order, with a_more: { "rows": [{ "text", "name", "buttonName",
        // "sortIndex", "fixed" }] }. "name" is the action's in the player's language and "fixed" what Fixed
        // says. The game's own Journal when the game lists nothing.
        void List(Core::Json a_more)
        {
            auto* movie = Movie();
            if (!movie) {
                return;
            }
            RE::GFxValue list;
            movie->CreateArray(&list);
            const RE::GFxValue to[]{ list };
            const bool         called = Menu().Call("RequestInputMappings", to);

            std::vector<Core::Json> rows;
            std::uint32_t           fixed = 0;
            for (std::uint32_t i = 0, size = list.GetArraySize(); i < size; ++i) {
                RE::GFxValue entry;
                if (!list.GetElement(i, &entry) || !entry.IsObject()) {
                    continue;
                }
                Core::Json row = Core::Plain(entry);
                const auto text = row.find("text");
                if (text == row.end() || !text->is_string()) {
                    continue;
                }
                const auto& action = text->get_ref<const std::string&>();
                const auto  button = row.find("buttonName");
                row["name"] = Translated(action);
                row["fixed"] = Fixed(action, button != row.end() && button->is_string() ? button->get_ref<const std::string&>() : std::string{});
                fixed += row["fixed"].get<bool>() ? 1 : 0;
                rows.push_back(std::move(row));
            }
            std::ranges::stable_sort(rows, {}, [](const Core::Json& a_row) {
                const auto index = a_row.find("sortIndex");
                return index != a_row.end() && index->is_number() ? index->get<double>() : 0.0;
            });
            SKSE::log::debug("[journal] controls: RequestInputMappings(an empty list){}: the game wrote {} entries, {} of them an action's ({} the control map keeps as they are): {}",
                called ? "" : " could not be called", list.GetArraySize(), rows.size(), fixed, Text(rows));
            if (rows.empty()) {
                SKSE::log::warn("[journal] controls: the game listed no bindings");
                System::ToGame("the game listed no controls");
                return;
            }
            a_more["rows"] = std::move(rows);
            System::TellPage("controls", std::move(a_more));
        }

        // Stands in for the movie's function that answers SettingsSaved. The movie's own runs, unless the
        // writing was asked for by this page with the movie hidden: the movie did not ask then, and its
        // function ends a state the movie is not in. The thread the game calls the movie on.
        class Saved : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                const bool own = g_saving.exchange(false) && Menu().Hidden();
                SKSE::log::debug("[journal] controls: the game calls {}(): {}", kSaved,
                    own ? "the bindings the page had it write are written" : "not asked for by this page, the movie's own function answers");
                if (!own && a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kSavedKept, a_params.retVal, a_params.args, a_params.argCount);
                }
            }
        };

        RE::GPtr<Saved> g_saved;  // made at the first listening

        // Puts Lodestar's function where the movie answers SettingsSaved, once for each movie. Game thread.
        void Listen()
        {
            auto* movie = Movie();
            if (!g_saved) {
                g_saved = RE::make_gptr<Saved>();
            }
            if (movie && !Core::MovieCalls::Tap(*movie, kSaved, kSavedKept, *g_saved)) {
                SKSE::log::warn("[journal] controls: the movie has nothing that answers {} where Lodestar can listen: the log will not say when the bindings are written",
                    kSaved);
            }
        }

        // "reset": the player said yes to the defaults. The game is told as the movie tells it, with a list
        // for it to write to, the movie's own list is asked for again when the movie has one filled (its
        // controls panel would show the old bindings), the game is told to write the bindings to the player's
        // files, and the page gets the list anew.
        void Reset()
        {
            auto* movie = Movie();
            if (!movie) {
                return;
            }
            RE::GFxValue list;
            movie->CreateArray(&list);
            const RE::GFxValue to[]{ list };
            if (!Menu().Call("ResetControlsToDefaults", to)) {
                SKSE::log::warn("[journal] controls: ResetControlsToDefaults could not be called");
                System::ToGame("the controls could not be put back to their defaults");
                return;
            }
            SKSE::log::debug("[journal] controls: ResetControlsToDefaults(an empty list): the game wrote {} entries to it", list.GetArraySize());

            Panel panel;
            if (Find(panel) && panel.entries.GetArraySize() > 0) {
                const auto before = panel.entries.GetArraySize();
                const bool filled = Refill(panel);
                SKSE::log::debug("[journal] controls: the movie's own list had {} entries: it {} filled anew {}, and it has {}", before,
                    filled ? "was" : "could not be", panel.ask.IsUndefined() || panel.ask.IsNull() ? std::string{ "as the game's own movie fills it" } : std::format("by its {}(true)", kMovieAsk),
                    panel.entries.GetArraySize());
            }

            g_saving = true;
            const bool saving = Menu().Call("SaveControls");
            SKSE::log::debug("[journal] controls: SaveControls(){}", saving ? ": the game answers SettingsSaved when it has written them" : " could not be called");
            List({ { "reset", true } });
        }

        // The game has said how the page's binding went. Game thread. The page takes the keyboard back, a new
        // binding is written to the player's files, and the page gets the list anew with "bound": did the
        // game take the press.
        void Bound(bool a_success)
        {
            Shell().TakeKeys();
            if (a_success) {
                g_saving = true;
                const bool saving = Menu().Call("SaveControls");
                SKSE::log::debug("[journal] controls: SaveControls(){}", saving ? ": the game answers SettingsSaved when it has written them" : " could not be called");
            } else {
                SKSE::log::info("[journal] controls: the game did not take the press for '{}' (a press of the other device, or a binding the control map keeps); the control map has for it: {}",
                    g_action, Mapped(g_action));
            }
            List({ { "bound", a_success } });
        }

        // Stands in for the movie's function that answers FinishRemapMode. The movie's own runs first: it
        // plays the game's sound and, a moment later, ends the movie's wait. The thread the game calls the
        // movie on.
        class Finished : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kFinishKept, a_params.retVal, a_params.args, a_params.argCount);
                }
                const bool success = a_params.argCount > 0 && a_params.args[0].IsBool() && a_params.args[0].GetBool();
                const bool own = g_binding.exchange(false);
                SKSE::log::debug("[journal] controls: the game calls {}({}): {}", kFinish, success,
                    own ? std::format("the page's binding of '{}'", g_action) : std::string{ "not asked for by this page" });
                if (own) {
                    SKSE::GetTaskInterface()->AddTask([success] { Bound(success); });
                }
            }
        };

        RE::GPtr<Finished> g_finished;  // made at the first binding

        // "rebind|<the action's text>": the player chose an action to bind another key or button to. The
        // game is told as the movie tells it, with a list of Lodestar's own as it has just filled it, and
        // has the keyboard and the pad until it answers (Finished). The page hears "bound" then; here only
        // when no press is waited for after all (null).
        void Rebind(std::string_view a_action)
        {
            auto*        movie = Movie();
            Panel        panel;
            RE::GFxValue waiting;
            if (!g_finished) {
                g_finished = RE::make_gptr<Finished>();
            }
            if (!movie || !Find(panel) || !panel.page.GetMember(kMovieWaiting, &waiting) || !waiting.IsBool() ||
                !Core::MovieCalls::Tap(*movie, kFinish, kFinishKept, *g_finished)) {
                SKSE::log::warn("[journal] controls: binding '{}' is left to the game's own Journal: the movie does not wait for a press the way Lodestar knows ({}.{}, an answer to {})",
                    a_action, kMoviePage, kMovieWaiting, kFinish);
                System::ToGame("a control is to be bound");
                return;
            }
            const auto* controls = RE::MenuControls::GetSingleton();
            if (waiting.GetBool() || g_binding || (controls && controls->GetRuntimeData().remapMode)) {
                SKSE::log::debug("[journal] controls: not done: a press is waited for already, or the movie's wait has yet to end");
                System::TellPage("controls", { { "bound", nullptr } });
                return;
            }

            RE::GFxValue list;
            movie->CreateArray(&list);
            const RE::GFxValue to[]{ list };
            Menu().Call("RequestInputMappings", to);

            // The game reads the action's name from this text when the press comes, so it is kept where it
            // is until the game has answered.
            g_action.assign(a_action);
            const auto&        action = g_action;
            const RE::GFxValue which[]{ RE::GFxValue{ action.c_str() }, list };
            Shell().LendKeys();
            panel.page.SetMember(kMovieWaiting, RE::GFxValue{ true });
            g_binding = true;
            const bool called = Menu().Call("StartRemapMode", which);
            const bool waits = called && controls && controls->GetRuntimeData().remapMode;
            SKSE::log::debug("[journal] controls: StartRemapMode('{}', a list of Lodestar's own with {} entries){}: the game {}; the control map has for it: {}",
                action, list.GetArraySize(), called ? "" : " could not be called",
                waits ? "waits for a press, and has the keyboard and the pad" : "is not waiting for a press", Mapped(action));
            // Not when the game has answered already.
            if (!waits && g_binding.exchange(false)) {
                panel.page.SetMember(kMovieWaiting, RE::GFxValue{ false });
                Shell().TakeKeys();
                SKSE::log::warn("[journal] controls: binding '{}' is left to the game's own Journal: the game did not start waiting for a press", action);
                System::ToGame("a control is to be bound");
            }
        }
    }

    // The engine's menu thread, with the menu just built.
    void Built(RE::GFxMovieView&)
    {
        g_built = true;
        g_saving = false;
        g_binding = false;
    }

    // The page lists and resets through the game alone. Of the movie it needs what the game's own Journal
    // needs to take over binding: a controls panel of a kind Lodestar knows, the game's own or SkyUI's (its
    // list, how it is filled, and an answer to FinishRemapMode).
    bool Own()
    {
        auto*                     movie = Movie();
        Panel                     panel;
        Core::MovieCalls::Answer  finish;
        const bool                found = movie && Find(panel);
        const bool                binds = movie && Core::MovieCalls::Find(*movie, "FinishRemapMode", finish);
        if (movie && g_built.exchange(false)) {
            if (found && binds) {
                SKSE::log::debug("[journal] controls: the movie has its controls where Lodestar looks ({} entries in its own list): the page is Lodestar's",
                    panel.entries.GetArraySize());
            } else {
                SKSE::log::warn("[journal] controls: the movie {}: the controls are left to the game's own Journal",
                    !found ? std::format("has no {}.{}.entryList with a {} (SkyUI's) or a {} (the game's own)", kMoviePage, kMovieList, kMovieAsk, kMovieSort) : std::string{ "has nothing that answers FinishRemapMode" });
            }
        }
        return found && binds;
    }

    // What the page's part sends, and what it gets (System::TellPage, "controls"):
    //   "list"            the bindings: { "rows", "reset": false }
    //   "reset"           every binding back to the game's default (the player said yes): { "rows", "reset": true }
    //   "rebind|<text>"   bind the next key or button pressed to that action: { "rows", "bound" } when the game
    //                     has answered, "bound" false for a press it does not take; { "bound": null } when no
    //                     press is waited for after all
    void OnPage(std::string_view a_message)
    {
        SKSE::log::debug("[journal] controls: the page asks {}", a_message);
        if (!Own()) {
            SKSE::log::warn("[journal] controls: the movie's controls are not where Lodestar looks any more");
            System::ToGame("the movie's controls are not as Lodestar knows them");
            return;
        }
        const auto bar = a_message.find('|');
        const auto what = a_message.substr(0, bar);
        if (what == "list") {
            Listen();
            List({ { "reset", false } });
        } else if (what == "reset") {
            Listen();
            Reset();
        } else if (what == "rebind" && bar != std::string_view::npos) {
            Rebind(a_message.substr(bar + 1));
        }
    }
}
