#include "surfaces/uiext/UiExt.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>

#include "core/Frame.h"
#include "core/MenuShell.h"
#include "core/Takeover.h"
#include "surfaces/mcm/Logo.h"
#include "surfaces/uiext/Model.h"

#undef PlaySound  // Windows' macro, which would rename the game's function

namespace Lodestar::UiExt
{
    namespace
    {
        // SKSE's menu for a mod's own movie (UI.OpenCustomMenu).
        constexpr auto kCustomMenu = "CustomMenu";

        // Lodestar's own menu, with no movie. It opens above CustomMenu once the mod's data has come, and the page
        // stands in front of it: so the page comes up when there is something to draw, not as CustomMenu opens,
        // and the menus under it see a menu that takes the player's keys open above them, whatever CustomMenu's
        // own flags say. It closes with CustomMenu.
        constexpr auto kMenuName = "Lodestar UIExtensions";

        // Marks a movie whose functions Lodestar stands in for already.
        constexpr const char* kPrepared = "LodestarUiExt";

        // How long the plugin waits for the mod's first call before it shows the menu as it is, and for its own
        // menu to come up once asked for.
        constexpr auto kDataWait = std::chrono::seconds(3);
        constexpr auto kOpenWait = std::chrono::seconds(3);

        // The movie's data functions Lodestar stands in for, and where the movie's own are kept meanwhile.
        enum class Fn
        {
            kAddEntries,
            kSort,
            kText,
            kWheelOptions,
            kWheelLabels,
            kWheelIcons,
            kWheelIconColors,
            kWheelTextColors,
            kWheelEnabled,
            kWheelSelection,
            kWheelForm,
            // UILib 1
            kUiLibOptions,
            kUiLibParams,
            kUiLibText,
            // Swiftly Order Squad
            kFollowers,
            // Streamlined Fishing
            kPushEntry,
            kSenderId,
            kReady,
            // B612's trait pick
            kTraitAdd,
            kTraitMax,
            kTraitMin,
            kTraitRender,
            // Biggie Traits' homeowner screens
            kHomeData,
            kPapersData,
            // Alternate Perspective
            kAltStartOpen,
            kCount
        };

        struct Wrapped
        {
            Fn          fn;
            const char* name;
            const char* kept;
        };

        constexpr Wrapped kListFunctions[]{
            { Fn::kAddEntries, "LM_AddTreeEntries", "LodestarLM_AddTreeEntries" },
            { Fn::kSort, "LM_SetSortingEnabled", "LodestarLM_SetSortingEnabled" },
        };
        constexpr Wrapped kTextFunctions[]{
            { Fn::kText, "setTextEntryMenuText", "LodestarSetTextEntryMenuText" },
        };
        constexpr Wrapped kWheelFunctions[]{
            { Fn::kWheelOptions, "setWheelOptions", "LodestarSetWheelOptions" },
            { Fn::kWheelLabels, "setWheelOptionLabels", "LodestarSetWheelOptionLabels" },
            { Fn::kWheelIcons, "setWheelOptionIcons", "LodestarSetWheelOptionIcons" },
            { Fn::kWheelIconColors, "setWheelOptionIconColors", "LodestarSetWheelOptionIconColors" },
            { Fn::kWheelTextColors, "setWheelOptionTextColors", "LodestarSetWheelOptionTextColors" },
            { Fn::kWheelEnabled, "setWheelOptionsEnabled", "LodestarSetWheelOptionsEnabled" },
            { Fn::kWheelSelection, "setWheelSelection", "LodestarSetWheelSelection" },
            { Fn::kWheelForm, "setWheelForm", "LodestarSetWheelForm" },
        };

        constexpr Wrapped kUiLibListFunctions[]{
            { Fn::kUiLibOptions, "initListData", "LodestarInitListData" },
            { Fn::kUiLibParams, "initListParams", "LodestarInitListParams" },
        };
        constexpr Wrapped kUiLibTextFunctions[]{
            { Fn::kUiLibText, "initData", "LodestarInitData" },
        };
        constexpr Wrapped kSquadFunctions[]{
            { Fn::kFollowers, "getFollowersFromString", "LodestarGetFollowersFromString" },
        };
        constexpr Wrapped kItemsFunctions[]{
            { Fn::kPushEntry, "PushEntry", "LodestarPushEntry" },
            { Fn::kSenderId, "SetSenderID", "LodestarSetSenderID" },
            { Fn::kReady, "Ready", "LodestarReady" },
        };
        constexpr Wrapped kTraitsFunctions[]{
            { Fn::kTraitAdd, "addItem", "LodestarAddItem" },
            { Fn::kTraitMax, "setMaxSelection", "LodestarSetMaxSelection" },
            { Fn::kTraitMin, "setMinSelection", "LodestarSetMinSelection" },
            { Fn::kTraitRender, "render", "LodestarRender" },
        };
        constexpr Wrapped kHomeownerFunctions[]{
            { Fn::kHomeData, "setData", "LodestarSetData" },
        };
        // Both movies have a setupButtons, which the mods' keys are for and the page has no use for: only setData is
        // stood in for.
        constexpr Wrapped kMortgageFunctions[]{
            { Fn::kPapersData, "setData", "LodestarSetData" },
        };
        constexpr Wrapped kAltStartFunctions[]{
            { Fn::kAltStartOpen, "openMenu", "LodestarOpenMenu" },
        };

        // The movies, by the clip the mods' scripts call (Untarnished UI's reskins keep it). A movie whose clip is
        // not its own (_root.Menu_mc is two of the homeowner's and others') is known by its file name alone.
        struct MovieKind
        {
            Kind                     kind;
            const char*              root;
            std::span<const Wrapped> functions;
            bool                     byFile = false;
        };

        constexpr MovieKind kMovies[]{
            { Kind::kList, "_root.listMenu", kListFunctions },
            { Kind::kText, "_root.textEntry", kTextFunctions },
            { Kind::kWheel, "_root.WheelPhase.WheelBase", kWheelFunctions },
            { Kind::kUiLibList, "_root.listDialog", kUiLibListFunctions },
            { Kind::kUiLibText, "_root.textInputDialog", kUiLibTextFunctions },
            { Kind::kSquad, "_root.QuickFollowerMenu_mc", kSquadFunctions },
            { Kind::kItems, "_root.MenuHolder.Menu_mc", kItemsFunctions },
            { Kind::kTraits, "_root.Traits_mc", kTraitsFunctions },
            { Kind::kHomeowner, "_root.Menu_mc", kHomeownerFunctions, true },
            { Kind::kMortgage, "_root.Menu_mc", kMortgageFunctions, true },
            { Kind::kAltStart, "_root.main", kAltStartFunctions, true },
        };

        const MovieKind* Find(Kind a_kind)
        {
            for (const auto& movie : kMovies) {
                if (movie.kind == a_kind) {
                    return &movie;
                }
            }
            return nullptr;
        }

        // ---- The page and the menus ----

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        class OwnMenu final : public RE::IMenu
        {
        public:
            OwnMenu() { menuFlags.set(Flag::kPausesGame, Flag::kModal); }

            RE::UI_MESSAGE_RESULTS ProcessMessage(RE::UIMessage& a_message) override
            {
                const auto type = *a_message.type;
                if (type == RE::UI_MESSAGE_TYPE::kShow || type == RE::UI_MESSAGE_TYPE::kHide) {
                    return RE::UI_MESSAGE_RESULTS::kHandled;
                }
                return IMenu::ProcessMessage(a_message);
            }

            static RE::IMenu* Create() { return new OwnMenu(); }
        };

        Core::Shadow    g_custom{ kCustomMenu };  // CustomMenu, whose movie is hidden; no page of its own
        Core::Shadow    g_shadow{ kMenuName };    // Lodestar's menu, the page's
        Client          g_client;
        Core::MenuShell g_shell{ "uiext", g_shadow, g_client, Core::MenuShell::Pad::kKeys, nullptr, true };
        bool            g_registered = false;  // Lodestar's menu is in the engine's table

        // Where the menu is.
        enum class Phase
        {
            kNone,      // no menu of the three is open, or one is that Lodestar left alone
            kWaiting,   // CustomMenu is open with the movie hidden, and the mod's data is coming
            kOpening,   // the data has come: Lodestar's menu is asked for, and the page comes up with it
            kShown,     // the page has the menu
            kAnswered,  // the page answered: CustomMenu is closing
            kGivenBack  // the movie is in view and answers for itself
        };

        // Written on the thread the engine builds menus on (Wants), the one it tells of menus on, and the game
        // thread: under the lock. The shell's lock may be held when it is taken, never the other way round.
        std::mutex                            g_lock;
        Menu                                  g_menu;
        Serial                                g_serial;
        Phase                                 g_phase = Phase::kNone;
        std::chrono::steady_clock::time_point g_since;              // when the phase began
        const RE::GFxMovie*                   g_movie = nullptr;    // CustomMenu's movie; compared only
        bool                                  g_prepared = false;   // the movie's functions are Lodestar's
        bool                                  g_called = false;     // the mod has called one since the menu opened
        bool                                  g_dirty = false;      // and the page has yet to have it
        std::uint64_t                         g_frame = 0;
        std::uint64_t                         g_lastCall = 0;       // the frame of the mod's last call

        void Enter(Phase a_phase)
        {
            g_phase = a_phase;
            g_since = std::chrono::steady_clock::now();
        }

        // Nothing is open, or nothing Lodestar draws.
        void Forget()
        {
            Enter(Phase::kNone);
            g_menu.Reset(Kind::kNone);
            g_serial.Close();
            g_movie = nullptr;
            g_prepared = false;
            g_called = false;
            g_dirty = false;
        }

        std::string Translated(const std::string& a_text)
        {
            std::string translated;
            return SKSE::Translation::Translate(a_text, translated) && !translated.empty() ? translated : a_text;
        }

        std::filesystem::path GameRoot()
        {
            wchar_t exe[MAX_PATH]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, MAX_PATH);
            return std::filesystem::path(exe).parent_path();
        }

        bool IsPluginLoaded(std::string_view a_mod)
        {
            auto* data = RE::TESDataHandler::GetSingleton();
            if (!data || a_mod.empty()) {
                return false;
            }
            return data->LookupLoadedModByName(a_mod) != nullptr || data->LookupLoadedLightModByName(a_mod) != nullptr;
        }

        std::vector<std::filesystem::path> DiscoverAltStartFiles()
        {
            std::vector<std::filesystem::path> files;
            const auto                         dir = GameRoot() / L"Data" / L"SKSE" / L"AlternatePerspective";
            std::error_code                    ec;
            for (const auto& entry : std::filesystem::directory_iterator{ dir, ec }) {
                if (!entry.is_regular_file(ec)) {
                    continue;
                }
                auto ext = entry.path().extension().string();
                std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (ext == ".json") {
                    files.push_back(entry.path());
                }
            }
            std::ranges::sort(files, [](const auto& a_left, const auto& a_right) {
                return a_left.filename().wstring() < a_right.filename().wstring();
            });
            // Match APDialoguePlayer.psc: keep AlternatePerspective.json first.
            for (std::size_t i = 1; i < files.size(); ++i) {
                auto name = files[i].filename().string();
                std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (name == "alternateperspective.json") {
                    std::swap(files[0], files[i]);
                    break;
                }
            }
            return files;
        }

        std::vector<std::string> ReadAltStartFiles(const std::vector<std::filesystem::path>& a_paths)
        {
            std::vector<std::string> contents;
            for (const auto& path : a_paths) {
                std::ifstream stream{ path, std::ios::binary };
                if (!stream) {
                    SKSE::log::warn("[uiext] Alternate Perspective: could not read {}", path.string());
                    continue;
                }
                contents.emplace_back(std::istreambuf_iterator<char>{ stream }, std::istreambuf_iterator<char>{});
            }
            return contents;
        }

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        void SendModEvent(const ModEvent& a_event)
        {
            // The movie passed a form id as the event's fourth argument, and the script's `Form sender` is that form.
            RE::TESForm* sender = a_event.form ? RE::TESForm::LookupByID(a_event.form) : nullptr;
            if (a_event.form && !sender) {
                SKSE::log::warn("[uiext] mod event {}: no form {:08X} for its sender", a_event.name, a_event.form);
            }
            SKSE::ModCallbackEvent event{ a_event.name.c_str(), a_event.text.c_str(), a_event.number, sender };
            if (auto* source = SKSE::GetModCallbackEventSource()) {
                source->SendEvent(&event);
            }
        }

        void Hide(const char* a_menu)
        {
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(a_menu, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        }

        // The movie answers for itself from here on: it comes into view and Lodestar's menu closes. Game thread,
        // no lock held.
        void GiveBack(std::string_view a_why)
        {
            {
                const std::scoped_lock lock{ g_lock };
                if (g_phase == Phase::kNone || g_phase == Phase::kGivenBack) {
                    return;
                }
                Enter(Phase::kGivenBack);
                g_serial.Close();
            }
            SKSE::log::info("[uiext] {}: UIExtensions' own movie is shown", a_why);
            g_custom.Reveal();
            // Asked for even if it is not open yet: the engine takes the two in the order they were asked for.
            Hide(kMenuName);
        }

        // ---- What the mod sends the movie ----

        std::string StringOf(const RE::GFxValue& a_value)
        {
            if (a_value.IsString()) {
                return a_value.GetString() ? a_value.GetString() : "";
            }
            if (a_value.IsNumber()) {
                return std::format("{}", a_value.GetNumber());
            }
            return {};
        }

        double NumberOf(const RE::GFxValue& a_value)
        {
            if (a_value.IsNumber()) {
                return a_value.GetNumber();
            }
            if (a_value.IsBool()) {
                return a_value.GetBool() ? 1.0 : 0.0;
            }
            if (a_value.IsString() && a_value.GetString()) {
                return std::atof(a_value.GetString());
            }
            return 0.0;
        }

        int IntOf(double a_number)
        {
            return std::isfinite(a_number) ? static_cast<int>(static_cast<std::int64_t>(a_number)) : 0;
        }

        // How full one of an actor's bars is, from 0 to 1. Belief, as in the nameplates: the most it can be now
        // is its permanent value and its temporary modifier together.
        float Fraction(RE::Actor& a_actor, RE::ActorValue a_value)
        {
            auto* values = a_actor.AsActorValueOwner();
            if (!values) {
                return 0.0f;
            }
            const float most = values->GetPermanentActorValue(a_value) + a_actor.GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, a_value);
            return most > 0.0f ? std::clamp(values->GetActorValue(a_value) / most, 0.0f, 1.0f) : 0.0f;
        }

        Core::Json ActorOf(RE::Actor& a_actor)
        {
            const char* name = a_actor.GetDisplayFullName();
            return { { "name", name ? name : "" },
                { "health", Fraction(a_actor, RE::ActorValue::kHealth) },
                { "magicka", Fraction(a_actor, RE::ActorValue::kMagicka) },
                { "stamina", Fraction(a_actor, RE::ActorValue::kStamina) } };
        }

        // setWheelForm's form, as SKSE passes a form to a movie (an object with its "formId"): an actor, or a
        // form list of actors under the name "$Group", as the movie showed them. Null for anything else.
        Core::Json FormOf(const RE::GFxValue& a_value)
        {
            RE::GFxValue id;
            if (!a_value.IsObject() || !a_value.GetMember("formId", &id) || !id.IsNumber()) {
                return nullptr;
            }
            auto* form = RE::TESForm::LookupByID(static_cast<RE::FormID>(static_cast<std::int64_t>(id.GetNumber())));
            if (!form) {
                return nullptr;
            }
            if (auto* list = form->As<RE::BGSListForm>()) {
                Core::Json actors = Core::Json::array();
                list->ForEachForm([&](RE::TESForm* a_form) {
                    if (auto* actor = a_form ? a_form->As<RE::Actor>() : nullptr) {
                        actors.push_back(ActorOf(*actor));
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
                return { { "name", Translated("$Group") }, { "actors", std::move(actors) } };
            }
            if (auto* actor = form->As<RE::Actor>()) {
                auto one = ActorOf(*actor);
                auto name = one["name"];
                return { { "name", std::move(name) }, { "actors", Core::Json::array({ std::move(one) }) } };
            }
            return nullptr;
        }

        // The a_place'th argument, or a_missing for one the mod did not send.
        template <class T>
        T Arg(const std::vector<T>& a_args, std::size_t a_place, const T& a_missing = T{})
        {
            return a_place < a_args.size() ? a_args[a_place] : a_missing;
        }

        // A stand-in was called: the movie's own has run, and the menu takes what the mod sent. Game thread.
        void Heard(const Wrapped& a_function, const RE::GFxMovie* a_movie, std::span<const RE::GFxValue> a_args)
        {
            // Read before the lock: the form is looked up in the game.
            Core::Json               form = a_function.fn == Fn::kWheelForm && !a_args.empty() ? FormOf(a_args[0]) : Core::Json{};
            std::vector<std::string> strings;
            std::vector<double>      numbers;
            for (const auto& arg : a_args) {
                strings.push_back(StringOf(arg));
                numbers.push_back(NumberOf(arg));
            }
            std::vector<std::string> altStartPayloads;
            if (a_function.fn == Fn::kAltStartOpen) {
                std::vector<std::filesystem::path> paths;
                const auto                         root = GameRoot();
                for (const auto& raw : strings) {
                    if (raw.empty()) {
                        continue;
                    }
                    std::filesystem::path p{ raw };
                    if (p.is_relative()) {
                        p = root / p;
                    }
                    std::error_code ec;
                    if (std::filesystem::is_regular_file(p, ec)) {
                        paths.push_back(std::move(p));
                    }
                }
                if (paths.empty()) {
                    paths = DiscoverAltStartFiles();
                }
                altStartPayloads = ReadAltStartFiles(paths);
            }
            const std::scoped_lock lock{ g_lock };
            if (a_movie != g_movie || (g_phase != Phase::kWaiting && g_phase != Phase::kOpening && g_phase != Phase::kShown)) {
                return;
            }
            SKSE::log::debug("[uiext] the mod called {} with {} value{}", a_function.name, a_args.size(), a_args.size() == 1 ? "" : "s");
            std::vector<int> ints;
            std::ranges::transform(numbers, std::back_inserter(ints), IntOf);
            switch (a_function.fn) {
            case Fn::kAddEntries:
                g_menu.AddEntries(strings);
                break;
            case Fn::kSort:
                g_menu.SetSort(!numbers.empty() && numbers[0] != 0.0);
                break;
            case Fn::kText:
                g_menu.SetText(strings.empty() ? std::string{} : strings[0]);
                break;
            case Fn::kWheelOptions:
                g_menu.SetWheelStrings(Menu::Strings::kText, strings);
                break;
            case Fn::kWheelLabels:
                g_menu.SetWheelStrings(Menu::Strings::kLabel, strings);
                break;
            case Fn::kWheelIcons:
                g_menu.SetWheelStrings(Menu::Strings::kIcon, strings);
                break;
            case Fn::kWheelIconColors:
                g_menu.SetWheelColors(true, ints);
                break;
            case Fn::kWheelTextColors:
                g_menu.SetWheelColors(false, ints);
                break;
            case Fn::kWheelEnabled:
                g_menu.SetWheelEnabled(numbers);
                break;
            case Fn::kWheelSelection:
                g_menu.SetWheelSelection(ints.empty() ? -1 : ints[0]);
                break;
            case Fn::kWheelForm:
                g_menu.SetWheelForm(std::move(form));
                break;
            case Fn::kUiLibOptions:
                g_menu.SetUiLibOptions(strings);
                break;
            case Fn::kUiLibParams:
                g_menu.SetUiLibParams(Arg(strings, 0), Arg(ints, 1, -1), Arg(ints, 2, -1));
                break;
            case Fn::kUiLibText:
                g_menu.SetUiLibText(Arg(strings, 0), Arg(strings, 1));
                break;
            case Fn::kFollowers:
                g_menu.SetFollowers(Arg(strings, 0), Arg(strings, 1));
                break;
            case Fn::kPushEntry:
                g_menu.AddItem(Arg(strings, 0), Arg(numbers, 1, 0.0), Arg(strings, 2), Arg(numbers, 3, 0.0));
                break;
            case Fn::kSenderId:
                g_menu.SetSender(Arg(numbers, 0, 0.0));
                break;
            case Fn::kTraitAdd:
                g_menu.AddTrait(Arg(strings, 0), Arg(strings, 1), Arg(strings, 2));
                break;
            case Fn::kTraitMax:
                g_menu.SetTraitLimits(0, Arg(ints, 0, 1), false, true);
                break;
            case Fn::kTraitMin:
                g_menu.SetTraitLimits(Arg(ints, 0, 0), 0, true, false);
                break;
            case Fn::kTraitRender:
            case Fn::kReady:
                g_menu.Finish();
                break;
            case Fn::kHomeData:
                g_menu.SetHouses(Arg(strings, 0));
                break;
            case Fn::kPapersData:
                g_menu.SetPapers(numbers);
                break;
            case Fn::kAltStartOpen:
                g_menu.ResetAltStart();
                for (const auto& payload : altStartPayloads) {
                    g_menu.AddAltStartJson(payload, IsPluginLoaded);
                }
                break;
            default:
                break;
            }
            g_called = true;
            g_dirty = true;
            g_lastCall = g_frame;
        }

        // Stands in for one of the movie's data functions. The movie's own runs first, so the movie is ready to
        // take over if the page gives the menu back.
        class StandIn : public RE::GFxFunctionHandler
        {
        public:
            explicit StandIn(const Wrapped& a_function) :
                _function(a_function)
            {}

            void Call(Params& a_params) override
            {
                if (a_params.thisPtr && _function.fn != Fn::kAltStartOpen) {
                    a_params.thisPtr->Invoke(_function.kept, a_params.retVal, a_params.args, a_params.argCount);
                }
                Heard(_function, a_params.movie, { a_params.args, a_params.args ? a_params.argCount : 0 });
            }

        private:
            const Wrapped& _function;
        };

        std::once_flag                                                              g_made;
        std::array<RE::GPtr<RE::GFxFunctionHandler>, static_cast<std::size_t>(Fn::kCount)> g_handlers;

        RE::GFxFunctionHandler* HandlerOf(const Wrapped& a_function)
        {
            std::call_once(g_made, [] {
                for (const auto& movie : kMovies) {
                    for (const auto& function : movie.functions) {
                        g_handlers[static_cast<std::size_t>(function.fn)] = RE::make_gptr<StandIn>(function);
                    }
                }
            });
            return g_handlers[static_cast<std::size_t>(a_function.fn)].get();
        }

        // The menu a movie draws, by its clip, else by its file name.
        Kind KindOf(RE::GFxMovie& a_movie)
        {
            for (const auto& movie : kMovies) {
                RE::GFxValue root;
                RE::GFxValue probe;
                if (!movie.byFile && a_movie.GetVariable(&root, movie.root) && root.IsObject() && root.GetMember(movie.functions.front().name, &probe) &&
                    !probe.IsUndefined()) {
                    return movie.kind;
                }
            }
            const auto* definition = a_movie.GetMovieDef();
            const char* url = definition ? definition->GetFileURL() : nullptr;
            return KindOfFile(url ? url : "");
        }

        // Puts Lodestar's functions in the movie, once for each movie. False when its clip or one of the functions
        // is not there (yet): then none is put in.
        bool Prepare(RE::GFxMovie& a_movie, Kind a_kind)
        {
            const auto*  movie = Find(a_kind);
            RE::GFxValue root;
            if (!movie || !a_movie.GetVariable(&root, movie->root) || !root.IsObject()) {
                return false;
            }
            RE::GFxValue marked;
            if (root.GetMember(kPrepared, &marked) && !marked.IsUndefined()) {
                return true;
            }
            std::vector<RE::GFxValue> own(movie->functions.size());
            for (std::size_t i = 0; i < movie->functions.size(); ++i) {
                if (!root.GetMember(movie->functions[i].name, &own[i]) || own[i].IsUndefined()) {
                    SKSE::log::warn("[uiext] {} has no {}", movie->root, movie->functions[i].name);
                    return false;
                }
            }
            for (std::size_t i = 0; i < movie->functions.size(); ++i) {
                const auto&  function = movie->functions[i];
                RE::GFxValue standIn;
                a_movie.CreateFunction(&standIn, HandlerOf(function));
                if (!root.SetMember(function.kept, own[i]) || !root.SetMember(function.name, standIn)) {
                    SKSE::log::warn("[uiext] could not stand in for {}.{}", movie->root, function.name);
                }
            }
            root.SetMember(kPrepared, RE::GFxValue{ true });
            return true;
        }

        // Recovers entries that a mod already invoked on listmenu.swf before Prepare() wrapped LM_AddTreeEntries.
        void HarvestExisting(RE::GFxMovie& a_movie, Kind a_kind)
        {
            if (a_kind != Kind::kList) {
                return;
            }
            RE::GFxValue linear;
            if (!a_movie.GetVariable(&linear, "_root.listMenu._linearChildren") || !linear.IsArray()) {
                return;
            }
            const auto count = linear.GetArraySize();
            if (count == 0) {
                return;
            }
            std::vector<Entry> recovered;
            recovered.reserve(count);
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue item;
                if (!linear.GetElement(i, &item) || !item.IsObject()) {
                    continue;
                }
                RE::GFxValue v;
                Entry        entry;
                if (item.GetMember("text", &v)) {
                    entry.text = StringOf(v);
                }
                if (entry.text.empty()) {
                    continue;
                }
                if (item.GetMember("parent", &v)) {
                    entry.parent = IntOf(NumberOf(v));
                }
                if (item.GetMember("id", &v)) {
                    entry.idText = StringOf(v);
                    entry.id = IntOf(NumberOf(v));
                }
                if (item.GetMember("callback", &v)) {
                    entry.callback = IntOf(NumberOf(v));
                }
                recovered.push_back(std::move(entry));
            }
            if (recovered.empty()) {
                return;
            }
            bool         hasSort = false;
            bool         sortVal = false;
            RE::GFxValue sortMember;
            if (a_movie.GetVariable(&sortMember, "_root.listMenu.itemView.sortEnabled") && sortMember.IsBool()) {
                hasSort = true;
                sortVal = sortMember.GetBool();
            }
            const std::scoped_lock lock{ g_lock };
            if (g_movie != &a_movie || g_called || g_phase != Phase::kWaiting) {
                return;
            }
            for (auto& entry : recovered) {
                g_menu.AddParsedEntry(std::move(entry));
            }
            if (hasSort) {
                g_menu.SetSort(sortVal);
            }
            g_called = true;
            g_dirty = true;
            g_lastCall = g_frame;
            SKSE::log::info("[uiext] recovered {} list entries delivered before stand-ins attached", recovered.size());
        }

        // Retries Prepare() on CustomMenu's movie while waiting and unprepared. Game/UI thread, no lock held.
        void TryPrepare()
        {
            Kind                kind = Kind::kNone;
            const RE::GFxMovie* unprepared = nullptr;
            {
                const std::scoped_lock lock{ g_lock };
                if (g_phase == Phase::kWaiting && !g_prepared) {
                    kind = g_menu.GetKind();
                    unprepared = g_movie;
                }
            }
            if (!unprepared) {
                return;
            }
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(kCustomMenu) : nullptr;
            if (menu && menu->uiMovie && menu->uiMovie.get() == unprepared && Prepare(*menu->uiMovie, kind)) {
                {
                    const std::scoped_lock lock{ g_lock };
                    g_prepared = g_movie == unprepared;
                }
                HarvestExisting(*menu->uiMovie, kind);
                SKSE::log::debug("[uiext] the movie's functions are Lodestar's");
            }
        }

        // ---- The menus ----

        // On the thread the engine builds menus on, with CustomMenu just built: is its movie one of the three?
        bool WantsCustom(RE::IMenu& a_menu)
        {
            auto* movie = a_menu.uiMovie.get();
            if (!movie || !g_shell.Ready()) {
                return false;
            }
            const auto* definition = movie->GetMovieDef();
            const char* url = definition ? definition->GetFileURL() : nullptr;
            const Kind  kind = KindOf(*movie);
            if (kind == Kind::kNone) {
                SKSE::log::debug("[uiext] CustomMenu opened with {}: not UIExtensions', left alone", url ? url : "no file");
                return false;
            }
            const bool prepared = Prepare(*movie, kind);
            std::vector<std::string> altStartPayloads;
            if (kind == Kind::kAltStart) {
                // AlternatePerspectiveMenu.swf depends on SkyUI's ConfigManager/skyui/config.txt and can hang
                // without SkyUI_SE.bsa before initializing _root.main.openMenu. Read Data/SKSE/AlternatePerspective/*.json
                // directly on open so Lodestar's page comes up reliably even if the SWF never runs openMenu.
                altStartPayloads = ReadAltStartFiles(DiscoverAltStartFiles());
            }
            std::size_t loadedCategories = 0;
            {
                const std::scoped_lock lock{ g_lock };
                Forget();
                g_menu.Reset(kind);
                g_movie = movie;
                g_prepared = prepared || kind == Kind::kAltStart;
                if (kind == Kind::kAltStart) {
                    for (const auto& payload : altStartPayloads) {
                        g_menu.AddAltStartJson(payload, IsPluginLoaded);
                    }
                    loadedCategories = g_menu.StartCategories().size();
                    g_called = true;
                    g_lastCall = g_frame;
                }
                Enter(Phase::kWaiting);
            }
            if (!prepared && kind != Kind::kAltStart) {
                // Queue a UI task ahead of any Papyrus UI.Invoke* tasks in FIFO order so functions are wrapped
                // before the mod sends its initial menu data.
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddUITask([] { TryPrepare(); });
                }
            }
            if (kind == Kind::kAltStart) {
                SKSE::log::info("[uiext] CustomMenu opened with AlternatePerspectiveMenu: loaded {} categories from {} file(s)",
                    loadedCategories, altStartPayloads.size());
            } else {
                SKSE::log::debug("[uiext] CustomMenu opened with {} ({} menu): hidden for the page; its functions {}", url ? url : "no file",
                    NameOf(kind), prepared ? "are Lodestar's" : "are not there yet");
            }
            return true;
        }

        RE::IMenu* BuildCustom()
        {
            return g_custom.Build();
        }

        bool WantsOwn(RE::IMenu&)
        {
            return g_shell.Ready();
        }

        RE::IMenu* BuildOwn()
        {
            return g_shadow.Build();
        }

        // Tells the menu CustomMenu has closed.
        class Events final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                const std::string_view name = a_event && a_event->menuName.c_str() ? a_event->menuName.c_str() : "";
                if (name != kCustomMenu) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->opening) {
                    // Another plugin may have put its own builder over Lodestar's, or SKSE its own back.
                    if (!g_custom.Hidden() && g_custom.MsSinceBuilt() > 1000.0) {
                        SKSE::log::warn("[uiext] CustomMenu opened without Lodestar's builder: UIExtensions' menus draw as their own");
                    }
                    TryPrepare();
                    return RE::BSEventNotifyControl::kContinue;
                }
                bool ours = false;
                {
                    const std::scoped_lock lock{ g_lock };
                    ours = g_phase != Phase::kNone;
                    Forget();
                }
                if (ours) {
                    SKSE::log::debug("[uiext] CustomMenu closed");
                    Hide(kMenuName);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        Events g_events;

        // Intercepts UIExtensions / UILib load events so TryPrepare() runs on the UI thread ahead of the
        // mod's Papyrus OnLoadMenu handler invoking UI.Invoke*.
        class LoadEventSink final : public RE::BSTEventSink<SKSE::ModCallbackEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event,
                RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
            {
                if (!a_event || !a_event->eventName.c_str()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const std::string_view name{ a_event->eventName.c_str() };
                if (name == "UIListMenu_LoadMenu" || name == "UITextEntryMenu_LoadMenu" || name == "UIWheelMenu_LoadMenu" ||
                    name == "UILIB_1_listMenuOpen" || name == "UILIB_1_textInputOpen") {
                    if (auto* tasks = SKSE::GetTaskInterface()) {
                        tasks->AddUITask([] { TryPrepare(); });
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        LoadEventSink g_loadEvents;

        // Once a frame while the surface is on: puts the stand-ins in a movie that was not ready for them, and
        // brings the page up once a frame has passed with no call from the mod (it sends its data in several
        // calls), or sends what came since.
        class Tick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                bool needPrepare = false;
                {
                    const std::scoped_lock lock{ g_lock };
                    ++g_frame;
                    if (g_phase == Phase::kNone || g_phase == Phase::kAnswered || g_phase == Phase::kGivenBack) {
                        return;
                    }
                    needPrepare = g_phase == Phase::kWaiting && !g_prepared;
                }
                if (needPrepare) {
                    TryPrepare();
                }

                enum class Act
                {
                    kNothing,
                    kOpen,
                    kUpdate,
                    kGiveBack
                };
                Act         act = Act::kNothing;
                const char* why = "";
                Core::Json  update;
                {
                    const std::scoped_lock lock{ g_lock };
                    const auto             waited = std::chrono::steady_clock::now() - g_since;
                    const bool             quiet = g_called && g_frame > g_lastCall + 1;
                    auto*                  ui = RE::UI::GetSingleton();
                    switch (g_phase) {
                    case Phase::kWaiting:
                        if (g_prepared && g_called && ((quiet && g_menu.Complete()) || waited > kDataWait)) {
                            Enter(Phase::kOpening);
                            act = Act::kOpen;
                        } else if (waited > kDataWait) {
                            act = Act::kGiveBack;
                            why = g_prepared ? "the mod sent no data to Lodestar's stand-ins"
                                             : "the movie never had the functions the mods call";
                        }
                        break;
                    case Phase::kOpening:
                        if (waited > kOpenWait) {
                            act = Act::kGiveBack;
                            why = "the page did not come up";
                        }
                        break;
                    case Phase::kShown:
                        if (!ui || !ui->IsMenuOpen(kMenuName) || !g_shadow.Hidden()) {
                            act = Act::kGiveBack;
                            why = "the page is not up with the menu unanswered";
                        } else if (g_dirty && quiet) {
                            g_dirty = false;
                            update = g_menu.State(g_serial.Next(), Translated);
                            act = Act::kUpdate;
                        }
                        break;
                    default:
                        break;
                    }
                }
                switch (act) {
                case Act::kOpen:
                    if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                        queue->AddMessage(kMenuName, RE::UI_MESSAGE_TYPE::kShow, nullptr);
                    }
                    break;
                case Act::kUpdate:
                    g_shell.Update(update);
                    break;
                case Act::kGiveBack:
                    GiveBack(why);
                    break;
                default:
                    break;
                }
            }
        };

        Tick g_tick;

        // The menu with a new "serial". Game thread, as the shell opens over others.
        Core::Json Client::State()
        {
            const std::scoped_lock lock{ g_lock };
            if (g_phase != Phase::kOpening && g_phase != Phase::kShown) {
                return { { "serial", g_serial.Next() } };
            }
            g_phase = Phase::kShown;
            g_dirty = false;
            return g_menu.State(g_serial.Next(), Translated);
        }

        // "picture|<key>": the page needs a trait's picture. Only one the mod gave is read, once for each key (the
        // MCM's picture reader keeps them). The page is told whatever came of it.
        void SendPicture(const std::string& a_key)
        {
            {
                const std::scoped_lock lock{ g_lock };
                if (g_phase != Phase::kShown || !g_menu.HasImage(a_key)) {
                    SKSE::log::debug("[uiext] the page asked for a picture the menu has not: \"{}\"", a_key);
                    return;
                }
            }
            const auto logo = Mcm::LogoOf(a_key);
            g_shell.Update({ { "picture", { { "key", a_key }, { "url", logo ? Core::Json(logo->url) : Core::Json(nullptr) } } } });
        }

        // "list|...", "text|...", "wheelfocus|...", "wheel|..." and the other menus' answers: the player's answer,
        // sent to the mod as the movie sent it.
        void Client::OnPage(std::string_view a_message)
        {
            if (const auto picture = ParsePicture(a_message)) {
                SendPicture(*picture);
                return;
            }
            const auto answer = ParseAnswer(a_message);
            if (!answer) {
                SKSE::log::debug("[uiext] the page said what is not an answer: \"{}\"", a_message);
                return;
            }
            std::optional<Reply> reply;
            {
                const std::scoped_lock lock{ g_lock };
                if (g_phase != Phase::kShown) {
                    SKSE::log::debug("[uiext] an answer for a menu that has gone");
                    return;
                }
                reply = ReplyTo(g_menu, *answer);
                if (!reply) {
                    SKSE::log::warn("[uiext] the page's answer \"{}\" does not fit the menu: not taken", a_message);
                    return;
                }
                if (!g_serial.Take(answer->serial, answer->Final())) {
                    SKSE::log::debug("[uiext] an answer for a menu the page no longer has, or answered already");
                    return;
                }
                g_menu.Apply(*answer);
                if (reply->close) {
                    Enter(Phase::kAnswered);
                }
            }
            for (const auto& event : reply->events) {
                SKSE::log::debug("[uiext] mod event {} (\"{}\", {})", event.name, event.text, event.number);
                SendModEvent(event);
            }
            if (reply->sound) {
                RE::PlaySound(reply->sound);
            }
            if (reply->textInputOff) {
                // The text movie turned the game's text input on as it loaded, and off as it answered.
                if (auto* controls = RE::ControlMap::GetSingleton()) {
                    controls->AllowTextInput(false);
                }
            }
            if (reply->close) {
                Hide(kCustomMenu);
                Hide(kMenuName);
            }
        }

        // The page lost the keyboard with the menu unanswered (a load screen): the movie takes it from here.
        void Client::Close()
        {
            GiveBack("the page lost the keyboard with the menu unanswered");
        }

        class UiExtSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "uiext"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "UIExtensions menus" } }; }

            bool Enable(const Core::Json&) override
            {
                auto* ui = RE::UI::GetSingleton();
                if (!ui) {
                    return false;
                }
                if (!g_registered) {
                    ui->Register(kMenuName, &OwnMenu::Create);
                    g_registered = true;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&BuildOwn, &WantsOwn)) {
                    g_shell.Stop();
                    return false;
                }
                if (!g_custom.Install(&BuildCustom, &WantsCustom)) {
                    SKSE::log::error("[uiext] SKSE's CustomMenu is not in the engine's table: UIExtensions' menus draw as their own");
                    g_shadow.Remove();
                    g_shell.Stop();
                    return false;
                }
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_events);
                if (auto* modEvents = SKSE::GetModCallbackEventSource()) {
                    modEvents->AddEventSink(&g_loadEvents);
                }
                Core::Frame::Use(g_tick);
                return true;
            }

            // Switched off with a menu up: the page goes and the movie comes into view.
            void Disable() override
            {
                Core::Frame::Unuse(g_tick);
                if (auto* modEvents = SKSE::GetModCallbackEventSource()) {
                    modEvents->RemoveEventSink(&g_loadEvents);
                }
                RE::UI::GetSingleton()->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_events);
                g_shell.Stop();
                bool open = false;
                {
                    const std::scoped_lock lock{ g_lock };
                    open = g_phase != Phase::kNone;
                    Forget();
                }
                if (open) {
                    Hide(kMenuName);
                }
                g_shadow.Remove();
                g_custom.Remove();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<UiExtSurface>();
    }
}
