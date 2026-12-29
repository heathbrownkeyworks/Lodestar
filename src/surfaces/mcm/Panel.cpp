#include "surfaces/mcm/Internal.h"

// Windows has a macro of this name, which would rename Variable::GetObject below.
#undef GetObject

// SkyUI's config panel as the mods that reach into it find it (docs/design/03-mcm-replacement.md, "Mods that reach
// into SkyUI's panel"). SkyUI drew the mod configuration menu in the Journal's movie, at
// _root.ConfigPanelFader.configPanel, and a few mods talk to that movie past SKI_ConfigBase with SKSE's UI
// functions: NL_MCM reads the title to know its menu is shown, sets the page names, goes to a page, goes back to
// the list, opens its menu from a hotkey through the mod list, and reads the option cursor for a key's old code.
// Lodestar draws the menu in a page of its own, so the Journal's movie has none of this. Here the objects and
// functions those calls reach are put into the Journal's movie as it opens, the functions doing what they did in
// SkyUI through Lodestar's menu, and the values kept as Lodestar's menu changes. The mods' scripts run unchanged.
//
// What is there (the paths under configPanel are SkyUI's MENU_ROOT):
//   configPanel._state                     0, or 1 while a question is up
//   configPanel.optionCursorIndex          the place of the option the mod is told about, and
//   configPanel.optionCursor               its { optionType, numValue, strValue, flags }
//   configPanel.changeFocus(), unlock()    nothing to do
//   configPanel.setPageNames(names)        the mod shown has these pages now
//   ...modListPanel.decorTitle.textHolder.textField.text   the mod shown's ModName, "" for the list
//   ...modListPanel.showList()             back to the list
//   ...modListPanel.subListFader.list      doSetSelectedIndex([i]) and onItemPress(): the mod's page i
//   ...modListPanel.modListFader.list      itemCount, entryList.sortOn() (nothing), doSetSelectedIndex([i]) with
//                                          selectedEntry.modIndex then SkyUI's config ID of the i-th menu, and
//                                          onItemPress(): that menu opens
//   _root.QuestJournalFader.Menu_mc.ConfigPanelOpen(), ConfigPanelClose()   Lodestar's menu opens, closes
namespace Lodestar::Mcm::Detail
{
    namespace
    {
        constexpr const char* kPanel = "_root.ConfigPanelFader.configPanel";
        constexpr const char* kTitle = "_root.ConfigPanelFader.configPanel.contentHolder.modListPanel.decorTitle.textHolder.textField";
        constexpr const char* kModList = "_root.ConfigPanelFader.configPanel.contentHolder.modListPanel.modListFader.list";
        constexpr const char* kJournal = "_root.QuestJournalFader.Menu_mc";

        enum class Fn : std::uintptr_t
        {
            kNothing,
            kSetPageNames,
            kShowList,
            kPageSelect,
            kPagePress,
            kModSelect,
            kModPress,
            kOpen,
            kClose,
        };

        std::atomic_bool g_on{ false };

        // SkyUI's config IDs of the registered menus, in order, and their quests: the mod list as SkyUI's sorted
        // by modIndex. Read from the manager's _modConfigs as the Journal opens. Game thread.
        std::vector<std::pair<int, RE::FormID>> g_list;
        int                                     g_modSelected = -1;
        int                                     g_pageSelected = -1;

        RE::GFxMovieView* JournalMovie()
        {
            auto* ui = RE::UI::GetSingleton();
            auto  menu = ui ? ui->GetMenu(RE::JournalMenu::MENU_NAME) : nullptr;
            return menu ? menu->uiMovie.get() : nullptr;
        }

        int FirstIndex(const RE::GFxFunctionHandler::Params& a_call)
        {
            if (a_call.argCount < 1) {
                return -1;
            }
            const auto& arg = a_call.args[0];
            if (arg.IsNumber()) {
                return static_cast<int>(arg.GetNumber());
            }
            if (arg.IsArray() && arg.GetArraySize() > 0) {
                RE::GFxValue first;
                arg.GetElement(0, &first);
                return first.IsNumber() ? static_cast<int>(first.GetNumber()) : -1;
            }
            return -1;
        }

        void ReadList()
        {
            g_list.clear();
            auto* quest = RE::TESForm::LookupByEditorID<RE::TESQuest>("SKI_ConfigManagerInstance");
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!quest || !policy) {
                return;
            }
            const auto manager = ObjectOf(policy->GetHandleForObject(RE::TESQuest::FORMTYPE, quest), "SKI_ConfigManager");
            const auto* configs = manager ? manager->GetVariable("_modConfigs") : nullptr;
            const auto  array = configs && configs->IsArray() ? configs->GetArray() : nullptr;
            if (!array) {
                return;
            }
            for (std::uint32_t i = 0; i < array->size(); ++i) {
                const auto& value = (*array)[i];
                const auto  object = value.IsObject() ? value.GetObject() : nullptr;
                if (object && object->GetHandle()) {
                    g_list.emplace_back(static_cast<int>(i), static_cast<RE::FormID>(object->GetHandle() & 0xFFFFFFFF));
                }
            }
        }

        class Handler final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_call) override
            {
                const auto fn = static_cast<Fn>(reinterpret_cast<std::uintptr_t>(a_call.userData));
                switch (fn) {
                case Fn::kSetPageNames:
                    if (a_call.argCount >= 1 && a_call.args[0].IsArray()) {
                        std::vector<std::string> pages;
                        for (std::uint32_t i = 0; i < a_call.args[0].GetArraySize(); ++i) {
                            RE::GFxValue name;
                            a_call.args[0].GetElement(i, &name);
                            pages.emplace_back(name.IsString() ? name.GetString() : "");
                        }
                        SKSE::GetTaskInterface()->AddTask([pages = std::move(pages)]() mutable { PanelSetPages(std::move(pages)); });
                    }
                    break;
                case Fn::kShowList:
                    SKSE::GetTaskInterface()->AddTask([] { PanelShowList(); });
                    break;
                case Fn::kPageSelect:
                    g_pageSelected = FirstIndex(a_call);
                    break;
                case Fn::kPagePress:
                    {
                        const int index = FirstIndex(a_call) >= 0 ? FirstIndex(a_call) : g_pageSelected;
                        SKSE::GetTaskInterface()->AddTask([index] { PanelSelectPage(index); });
                    }
                    break;
                case Fn::kModSelect:
                    {
                        g_modSelected = FirstIndex(a_call);
                        const int id = g_modSelected >= 0 && static_cast<std::size_t>(g_modSelected) < g_list.size() ? g_list[g_modSelected].first : -1;
                        RE::GFxValue entry;
                        if (a_call.thisPtr && a_call.thisPtr->GetMember("selectedEntry", &entry) && entry.IsObject()) {
                            entry.SetMember("modIndex", RE::GFxValue{ static_cast<double>(id) });
                        }
                    }
                    break;
                case Fn::kModPress:
                    {
                        const int  index = FirstIndex(a_call) >= 0 ? FirstIndex(a_call) : g_modSelected;
                        const auto form = index >= 0 && static_cast<std::size_t>(index) < g_list.size() ? g_list[index].second : RE::FormID{ 0 };
                        if (form) {
                            SKSE::GetTaskInterface()->AddTask([form] { PanelOpen(form); });
                        }
                    }
                    break;
                case Fn::kOpen:
                    SKSE::GetTaskInterface()->AddTask([] { PanelOpen(0); });
                    break;
                case Fn::kClose:
                    SKSE::GetTaskInterface()->AddTask([] { PanelClose(); });
                    break;
                default:
                    break;
                }
            }
        };

        RE::GPtr<Handler> g_handler;

        RE::GFxValue Object(RE::GFxMovieView& a_movie)
        {
            RE::GFxValue object;
            a_movie.CreateObject(&object);
            return object;
        }

        void Function(RE::GFxMovieView& a_movie, RE::GFxValue& a_on, const char* a_name, Fn a_fn)
        {
            RE::GFxValue function;
            a_movie.CreateFunction(&function, g_handler.get(), reinterpret_cast<void*>(static_cast<std::uintptr_t>(a_fn)));
            a_on.SetMember(a_name, function);
        }

        // A list of SkyUI's, with its selection functions.
        RE::GFxValue List(RE::GFxMovieView& a_movie, Fn a_select, Fn a_press)
        {
            auto list = Object(a_movie);
            Function(a_movie, list, "doSetSelectedIndex", a_select);
            Function(a_movie, list, "onItemPress", a_press);
            auto entry = Object(a_movie);
            entry.SetMember("modIndex", RE::GFxValue{ -1.0 });
            list.SetMember("selectedEntry", entry);
            auto entries = Object(a_movie);
            Function(a_movie, entries, "sortOn", Fn::kNothing);
            list.SetMember("entryList", entries);
            list.SetMember("itemCount", RE::GFxValue{ 0.0 });
            return list;
        }

        // The panel goes into a Journal's movie that has none (SkyUI's own movie has one: left alone).
        void Build(RE::GFxMovieView& a_movie)
        {
            RE::GFxValue existing;
            if (a_movie.GetVariable(&existing, "_root.ConfigPanelFader") && !existing.IsUndefined()) {
                return;
            }
            RE::GFxValue root;
            if (!a_movie.GetVariable(&root, "_root") || !root.IsObject()) {
                return;
            }
            auto panel = Object(a_movie);
            panel.SetMember("_state", RE::GFxValue{ 0.0 });
            panel.SetMember("optionCursorIndex", RE::GFxValue{ -1.0 });
            panel.SetMember("optionCursor", Object(a_movie));
            Function(a_movie, panel, "changeFocus", Fn::kNothing);
            Function(a_movie, panel, "unlock", Fn::kNothing);
            Function(a_movie, panel, "setPageNames", Fn::kSetPageNames);

            auto field = Object(a_movie);
            field.SetMember("text", RE::GFxValue{ "" });
            auto holder = Object(a_movie);
            holder.SetMember("textField", field);
            auto title = Object(a_movie);
            title.SetMember("textHolder", holder);

            auto subFader = Object(a_movie);
            subFader.SetMember("list", List(a_movie, Fn::kPageSelect, Fn::kPagePress));
            auto modFader = Object(a_movie);
            modFader.SetMember("list", List(a_movie, Fn::kModSelect, Fn::kModPress));

            auto modListPanel = Object(a_movie);
            modListPanel.SetMember("decorTitle", title);
            modListPanel.SetMember("subListFader", subFader);
            modListPanel.SetMember("modListFader", modFader);
            Function(a_movie, modListPanel, "showList", Fn::kShowList);
            auto content = Object(a_movie);
            content.SetMember("modListPanel", modListPanel);
            panel.SetMember("contentHolder", content);

            auto fader = Object(a_movie);
            fader.SetMember("configPanel", panel);
            root.SetMember("ConfigPanelFader", fader);

            RE::GFxValue journal;
            if (a_movie.GetVariable(&journal, kJournal) && journal.IsObject()) {
                RE::GFxValue own;
                if (!journal.GetMember("ConfigPanelOpen", &own) || own.IsUndefined()) {
                    Function(a_movie, journal, "ConfigPanelOpen", Fn::kOpen);
                    Function(a_movie, journal, "ConfigPanelClose", Fn::kClose);
                }
            }
            SKSE::log::debug("[mcm] SkyUI's config panel stands in the Journal's movie");
        }

        class Ear final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_event && a_event->opening && a_event->menuName == RE::JournalMenu::MENU_NAME) {
                    SKSE::GetTaskInterface()->AddTask([] {
                        if (!g_on) {
                            return;
                        }
                        if (auto* movie = JournalMovie()) {
                            Build(*movie);
                            ReadList();
                            Panel::Update();
                        }
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        Ear g_ear;
    }

    namespace Panel
    {
        void Start()
        {
            if (!g_handler) {
                g_handler = RE::make_gptr<Handler>();
            }
            if (!g_on.exchange(true)) {
                RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(&g_ear);
            }
        }

        void Stop()
        {
            if (g_on.exchange(false)) {
                RE::UI::GetSingleton()->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_ear);
            }
        }

        void Update()
        {
            auto* movie = g_on ? JournalMovie() : nullptr;
            RE::GFxValue panel;
            if (!movie || !movie->GetVariable(&panel, kPanel) || !panel.IsObject()) {
                return;
            }
            std::string title;
            {
                const std::scoped_lock lock{ Lock() };
                if (const auto* entry = Find(ShownForm())) {
                    title = entry->modName;
                }
            }
            RE::GFxValue field;
            if (movie->GetVariable(&field, kTitle) && field.IsObject()) {
                field.SetMember("text", RE::GFxValue{ title.c_str() });
            }
            panel.SetMember("_state", RE::GFxValue{ MessageOpen() ? 1.0 : 0.0 });
            RE::GFxValue list;
            if (movie->GetVariable(&list, kModList) && list.IsObject()) {
                list.SetMember("itemCount", RE::GFxValue{ static_cast<double>(g_list.size()) });
            }
        }

        void Cursor(RE::FormID a_form, int a_place)
        {
            auto* movie = g_on ? JournalMovie() : nullptr;
            RE::GFxValue panel;
            if (!movie || !movie->GetVariable(&panel, kPanel) || !panel.IsObject()) {
                return;
            }
            auto cursor = Object(*movie);
            {
                const std::scoped_lock lock{ Lock() };
                if (const auto* option = PageOf(a_form).At(a_place)) {
                    cursor.SetMember("optionType", RE::GFxValue{ static_cast<double>(static_cast<int>(option->type)) });
                    cursor.SetMember("flags", RE::GFxValue{ static_cast<double>(option->flags) });
                    cursor.SetMember("numValue", RE::GFxValue{ static_cast<double>(option->numValue) });
                    cursor.SetMember("strValue", RE::GFxValue{ option->strValue.c_str() });
                    cursor.SetMember("text", RE::GFxValue{ option->text.c_str() });
                }
            }
            panel.SetMember("optionCursorIndex", RE::GFxValue{ static_cast<double>(a_place) });
            panel.SetMember("optionCursor", cursor);
        }
    }
}
