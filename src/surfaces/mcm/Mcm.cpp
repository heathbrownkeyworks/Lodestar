#include "surfaces/mcm/Mcm.h"

#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <set>
#include <unordered_map>
#include <Windows.h>

#include "core/MenuShell.h"
#include "core/Takeover.h"
#include "surfaces/mcm/Internal.h"
#include "surfaces/mcm/Logo.h"
#include "surfaces/mcm/Stars.h"
#include "surfaces/mcm/Translate.h"

// The mod configuration menu's side in the game (docs/design/03-mcm-replacement.md).
//
// The page sends, on "menu" (docs/contracts/mcm.md):
//   open|<id>             the player chose a mod: its OpenConfig runs, which builds its opening page
//   page|<index>          one of its pages, by its place among the mod's pages; -1 for the opening page
//   highlight|<place>     the selection came to an option: its info text is asked for
//   select|<place>        accept on an option that has no dialog (text, toggle)
//   default|<place>       the option back to its default
//   slider|<place>, menu|<place>, color|<place>, input|<place>
//                         an option's dialog: the mod sets it up in its Open event
//   sliderAccept|<value>, menuAccept|<index>, colorAccept|<color>, inputAccept|<text>
//                         the dialog was accepted
//   keymap|<place>|<key>  a key was pressed for a key map option, by its name (Page.h, KeyNameOf); "none" clears it
//   message|<1 or 0>      the answer to a question the mod asked (ShowMessage)
//   leave                 back from the mod to the list: its CloseConfig runs
//   back                  the player is done: the menu closes, and the Journal is up again
// and is sent, as an update:
//   { mods, registering }                    the list again, when a mod registers while the menu is up
//   { config: { id, name, pages } }          the mod chosen, once its OpenConfig has run
//   { page: Page::ToJson }                   a page the mod built
//   { options: [Page::OptionJson] }          options the mod changed while the page is shown
//   { title }, { info: { index, text } }, { dialog: Page::DialogJson }, { message: { text, accept, cancel } }
namespace Lodestar::Mcm
{
    namespace
    {
        using namespace Detail;
        constexpr auto kMenuName = "Lodestar Mod Configuration";
        constexpr auto kClass = "SKI_ConfigBase";

        // ---- Shared state (Internal.h) ----

        std::recursive_mutex                   g_lock;
        std::vector<Entry>                     g_entries;
        std::unordered_map<RE::FormID, Page>          g_pages;
        std::unordered_map<RE::FormID, std::set<int>> g_dirty;           // changed options the menu has yet to hear of
        std::unordered_map<RE::FormID, PageSeq>       g_pageSeq;         // per-form reset / build / message counters
        std::unordered_map<RE::FormID, std::deque<int>> g_highlightQueue;  // per-form dispatched highlight places
        Stars::Store                                  g_stars;

        std::filesystem::path StarsFile()
        {
            wchar_t exe[MAX_PATH]{};
            ::GetModuleFileNameW(nullptr, exe, MAX_PATH);
            return std::filesystem::path(exe).parent_path() / L"Data" / L"SKSE" / L"Plugins" / L"Lodestar" / L"MCM Memory" / L"stars.json";
        }

        void LoadStars()
        {
            const auto    path = StarsFile();
            std::ifstream file{ path, std::ios::binary };
            if (!file) {
                return;
            }
            const auto json = Core::Json::parse(file, nullptr, false);
            if (json.is_discarded()) {
                SKSE::log::warn("[mcm] could not parse {}", path.string());
                return;
            }
            const std::scoped_lock lock{ g_lock };
            g_stars = Stars::Store::FromJson(json);
            SKSE::log::info("[mcm] loaded {} starred mod(s)", g_stars.Count());
        }

        void SaveStars(const Core::Json& a_json)
        {
            const auto path = StarsFile();
            if (!Detail::WriteAtomicFile(path, a_json.dump(1, '\t', false, Core::Json::error_handler_t::replace))) {
                SKSE::log::warn("[mcm] could not write {}", path.string());
            }
        }

        std::atomic_bool        g_menuUp{ false };   // Lodestar's menu is open
        std::atomic<RE::FormID> g_shown{ 0 };        // the mod it shows; 0 for the list
        std::atomic<RE::FormID> g_pending{ 0 };      // a mod to open as the page comes up (SkyUI's panel, Panel.cpp)
        std::atomic_bool        g_scripts{ false };  // a mod has registered through Lodestar's SKI_ConfigBase

        int  g_highlighted = -1;  // the place whose info text was asked for last
        bool g_messageOpen = false;
        bool g_messageResult = false;


        // ---- The menu: Lodestar's own, with no movie, above the Journal ----

        class ConfigMenu final : public RE::IMenu
        {
        public:
            ConfigMenu()
            {
                menuFlags.set(Flag::kPausesGame, Flag::kUsesMenuContext, Flag::kModal);
                depthPriority = 5;
                inputContext = Context::kMenuMode;
                g_menuUp = true;
            }

            ~ConfigMenu() override
            {
                const std::scoped_lock lock{ g_lock };
                g_menuUp = false;
                g_messageOpen = false;
                g_messageResult = false;
            }

            RE::UI_MESSAGE_RESULTS ProcessMessage(RE::UIMessage& a_message) override
            {
                const auto type = *a_message.type;
                if (type == RE::UI_MESSAGE_TYPE::kShow || type == RE::UI_MESSAGE_TYPE::kHide) {
                    return RE::UI_MESSAGE_RESULTS::kHandled;
                }
                return IMenu::ProcessMessage(a_message);
            }

            static RE::IMenu* Create() { return new ConfigMenu(); }
        };

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
            void       OnClosed() override;
        };

        Client          g_client;
        Core::Shadow    g_shadow{ kMenuName };
        Core::MenuShell g_shell{ "mcm", g_shadow, g_client, Core::MenuShell::Pad::kActions, nullptr, true };
        bool             g_registered = false;  // the menu is in the engine's table
        std::atomic_bool g_on{ false };         // the surface is on

        bool Wants(RE::IMenu&) { return g_shell.Ready(); }

        RE::IMenu* Build() { return g_shadow.Build(); }

        void CloseMenu()
        {
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(kMenuName, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        }

        // ---- Calling the mods' scripts ----

        // One of SKI_ConfigBase's functions on a mod's script. False when the mod or the VM is gone.
        bool Call(RE::VMHandle a_handle, const char* a_function, RE::BSScript::IFunctionArguments* a_args,
            std::function<void(const RE::BSScript::Variable&)> a_then = {})
        {
            return CallMethod(a_handle, kClass, a_function, a_args, std::move(a_then));
        }

        RE::BSTSmartPointer<RE::BSScript::Object> ObjectOf(RE::VMHandle a_handle)
        {
            return Detail::ObjectOf(a_handle, kClass);
        }

        // The menu's mod, as the page shows it: its handle and what it is called. Nullopt for the list.
        struct Shown
        {
            RE::FormID   form = 0;
            RE::VMHandle handle = 0;
            std::string  modName;
            std::vector<std::string> pages;
        };

        std::optional<Shown> ShownMod()
        {
            const std::scoped_lock lock{ g_lock };
            const auto*            entry = Find(g_shown);
            if (!entry) {
                return std::nullopt;
            }
            return Shown{ entry->form, entry->handle, entry->modName, entry->pages };
        }

        // ---- What the page is sent ----

        int IdOf(RE::FormID a_form);

        Core::Json ModList()
        {
            const std::scoped_lock lock{ g_lock };
            Core::Json             mods = Core::Json::array();
            for (std::size_t id = 0; id < g_entries.size(); ++id) {
                const auto& entry = g_entries[id];
                if (!entry.form) {
                    continue;
                }
                Core::Json pages = Core::Json::array();
                for (const auto& page : entry.pages) {
                    pages.push_back(Translated(page));
                }
                const auto star = static_cast<int>(g_stars.Of(entry.modName, entry.file));
                mods.push_back({ { "id", id }, { "name", Translated(entry.modName) }, { "file", entry.file }, { "pages", std::move(pages) }, { "star", star } });
            }
            // Lodestar's menus register as their scripts start: none is known to be on its way.
            return { { "mods", std::move(mods) }, { "registering", 0 }, { "memory", Recall::State() } };
        }

        // The page has come up. A mod asked to be opened before it was (NL_MCM's hotkey, through SkyUI's panel) is
        // named: the page opens it.
        Core::Json Client::State()
        {
            // The game thread only: the shell is made with a_over. Not for a mod that asked to be opened, as a
            // restore would keep it shut; the watch restores once the menu closes. Defer MenuOpened so "show"
            // always precedes "update".
            const auto pending = g_pending.exchange(0);
            if (!pending) {
                SKSE::GetTaskInterface()->AddTask([] {
                    if (g_menuUp && !g_shown) {
                        Recall::MenuOpened();
                    }
                });
            }
            auto state = ModList();
            if (pending) {
                state["shown"] = IdOf(pending);
            }
            return state;
        }

        // The mod's place in the list: its id on the page.
        int IdOf(RE::FormID a_form)
        {
            const std::scoped_lock lock{ g_lock };
            for (std::size_t i = 0; i < g_entries.size(); ++i) {
                if (g_entries[i].form == a_form) {
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        // The mod's pages, read from its script again: a mod may set them as its menu opens. Then the page is told.
        // VM thread.
        void SendConfig(RE::FormID a_form)
        {
            RE::VMHandle handle = 0;
            {
                const std::scoped_lock lock{ g_lock };
                if (const auto* entry = Find(a_form)) {
                    handle = entry->handle;
                }
            }
            if (const auto object = ObjectOf(handle)) {
                std::vector<std::string> pages;
                if (const auto* list = object->GetProperty("Pages"); list && list->IsArray()) {
                    if (const auto array = list->GetArray()) {
                        for (std::uint32_t i = 0; i < array->size(); ++i) {
                            const auto& page = (*array)[i];
                            pages.emplace_back(page.IsString() ? std::string{ page.GetString() } : std::string{});
                        }
                    }
                }
                const std::scoped_lock lock{ g_lock };
                if (auto* entry = Find(a_form)) {
                    entry->pages = std::move(pages);
                }
            }
            Tell(a_form, [a_form] {
                const auto* entry = Find(a_form);
                if (!entry) {
                    return Core::Json{};
                }
                Core::Json pages = Core::Json::array();
                for (const auto& page : entry->pages) {
                    pages.push_back(Translated(page));
                }
                return Core::Json{ { "config", { { "id", IdOf(a_form) }, { "name", Translated(entry->modName) }, { "pages", std::move(pages) } } } };
            });
        }

        // The mod shown is left: its CloseConfig runs, and a question it waits on is answered no.
        void Leave()
        {
            std::optional<Shown> shown;
            {
                const std::scoped_lock lock{ g_lock };
                if (const auto* entry = Find(g_shown)) {
                    shown = Shown{ entry->form, entry->handle, entry->modName, entry->pages };
                }
                g_shown = 0;
                g_messageResult = false;
                g_messageOpen = false;
                if (shown) {
                    g_highlightQueue.erase(shown->form);
                }
            }
            if (shown) {
                Recall::FlushPending(shown->form);
                Recall::ClearPending(shown->form);
                Call(shown->handle, "CloseConfig", RE::MakeFunctionArguments());
            }
            Panel::Update();
        }

        // A mod's menu opens: its OpenConfig runs, which builds its opening page, and the page is told the mod.
        // Game thread.
        void OpenMod(RE::FormID a_form)
        {
            RE::VMHandle handle = 0;
            {
                const std::scoped_lock lock{ g_lock };
                if (const auto* entry = Find(a_form)) {
                    handle = entry->handle;
                }
            }
            if (!handle) {
                return;
            }
            if (g_shown && g_shown != a_form) {
                Leave();
            }
            g_shown = a_form;
            Panel::Update();
            if (!Call(handle, "OpenConfig", RE::MakeFunctionArguments(), [a_form](const RE::BSScript::Variable&) { SendConfig(a_form); })) {
                g_shown = 0;
                Panel::Update();
                SKSE::log::warn("[mcm] {:08X}: could not call OpenConfig", a_form);
            }
        }

        // ---- Key conflicts ----

        // The game's control on a key, by SKSE's key codes: 0 to 255 the keyboard, 256 on the mouse's buttons,
        // 266 on the pad's, as SKSE's Input.GetMappedControl reads them.
        std::string GameControl(int a_key)
        {
            auto* map = RE::ControlMap::GetSingleton();
            if (!map || a_key < 0) {
                return {};
            }
            constexpr std::uint32_t kPad[] = { 0x0001, 0x0002, 0x0004, 0x0008, 0x0010, 0x0020, 0x0040, 0x0080, 0x0100, 0x0200,
                0x1000, 0x2000, 0x4000, 0x8000, 0x0009, 0x000A };
            if (a_key < 256) {
                return std::string{ map->GetUserEventName(static_cast<std::uint32_t>(a_key), RE::INPUT_DEVICE::kKeyboard) };
            }
            if (a_key < 266) {
                return std::string{ map->GetUserEventName(static_cast<std::uint32_t>(a_key - 256), RE::INPUT_DEVICE::kMouse) };
            }
            const auto pad = static_cast<std::size_t>(a_key - 266);
            return pad < std::size(kPad) ? std::string{ map->GetUserEventName(kPad[pad], RE::INPUT_DEVICE::kGamepad) } : std::string{};
        }

        // Asks each registered menu from the one at a_from on whether it uses the key, as SkyUI's manager does, and
        // tells the mod shown once one does or none is left; a_after runs once the mod has heard. VM thread after
        // the first.
        void AskOthers(std::size_t a_from, int a_place, int a_key, RE::VMHandle a_shown, std::function<void(const RE::BSScript::Variable&)> a_after)
        {
            RE::VMHandle next = 0;
            std::string  name;
            std::size_t  at = a_from;
            {
                const std::scoped_lock lock{ g_lock };
                for (; at < g_entries.size(); ++at) {
                    if (g_entries[at].handle && g_entries[at].handle != a_shown) {
                        next = g_entries[at].handle;
                        name = g_entries[at].modName;
                        break;
                    }
                }
            }
            if (!next) {
                Call(a_shown, "RemapKey", RE::MakeFunctionArguments(static_cast<std::int32_t>(a_place), static_cast<std::int32_t>(a_key), std::string{}, std::string{}), std::move(a_after));
                return;
            }
            const bool sent = Call(next, "GetCustomControl", RE::MakeFunctionArguments(static_cast<std::int32_t>(a_key)),
                [=](const RE::BSScript::Variable& a_control) {
                    const std::string control = a_control.IsString() ? std::string{ a_control.GetString() } : std::string{};
                    if (control.empty()) {
                        AskOthers(at + 1, a_place, a_key, a_shown, a_after);
                    } else {
                        Call(a_shown, "RemapKey",
                            RE::MakeFunctionArguments(static_cast<std::int32_t>(a_place), static_cast<std::int32_t>(a_key), std::string{ control }, std::string{ name }), a_after);
                    }
                });
            if (!sent) {
                AskOthers(at + 1, a_place, a_key, a_shown, std::move(a_after));
            }
        }

        // ---- The page's messages ----

        std::optional<int> Number(std::string_view a_text)
        {
            int        value = 0;
            const auto [ptr, ec] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), value);
            if (ec != std::errc{} || ptr != a_text.data() + a_text.size()) {
                return std::nullopt;
            }
            return value;
        }

        std::optional<float> Decimal(std::string_view a_text)
        {
            float      value = 0.0f;
            const auto [ptr, ec] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), value);
            if (ec != std::errc{} || ptr != a_text.data() + a_text.size() || !std::isfinite(value)) {
                return std::nullopt;
            }
            return value;
        }

        int DialogPlace(RE::FormID a_form)
        {
            const std::scoped_lock lock{ g_lock };
            return PageOf(a_form).Dialog().index;
        }

        void Client::OnPage(std::string_view a_message)
        {
            const auto bar = a_message.find('|');
            const auto what = a_message.substr(0, bar);
            const auto rest = bar == std::string_view::npos ? std::string_view{} : a_message.substr(bar + 1);
            SKSE::log::debug("[mcm] the page: {}", a_message);

            // A restore runs each mod's script with no one looking: the mod shown, if any, is left first.
            if ((what == "memoryRestore" || what == "memoryRetryFailed") && g_shown) {
                Leave();
            }
            if (Recall::OnMessage(what, rest)) {
                return;
            }
            if (what == "back") {
                Leave();
                CloseMenu();
                return;
            }
            if (what == "star") {
                const auto sep = rest.find('|');
                if (sep == std::string_view::npos) {
                    return;
                }
                const auto id = Number(rest.substr(0, sep));
                const auto tierRaw = Number(rest.substr(sep + 1));
                if (!id || !tierRaw) {
                    return;
                }
                const auto tier = Stars::TierFromInt(*tierRaw);
                std::optional<Core::Json> toSave;
                Core::Json                updated;
                {
                    const std::scoped_lock lock{ g_lock };
                    if (*id < 0 || static_cast<std::size_t>(*id) >= g_entries.size() || !g_entries[*id].form) {
                        return;
                    }
                    const auto& entry = g_entries[*id];
                    if (g_stars.Set(entry.modName, entry.file, tier)) {
                        toSave = g_stars.ToJson();
                    }
                    updated = ModList();
                }
                if (toSave) {
                    SaveStars(*toSave);
                }
                g_shell.Update(updated);
                return;
            }
            if (what == "open" && Recall::Restoring()) {
                SKSE::log::info("[mcm] the page asked for a mod while the memory restores: not opened");
                return;
            }
            if (what == "open") {
                const auto id = Number(rest);
                RE::FormID form = 0;
                RE::VMHandle handle = 0;
                {
                    const std::scoped_lock lock{ g_lock };
                    if (id && *id >= 0 && static_cast<std::size_t>(*id) < g_entries.size()) {
                        form = g_entries[*id].form;
                        handle = g_entries[*id].handle;
                    }
                }
                if (!form || !handle) {
                    SKSE::log::warn("[mcm] the page asked for mod {}, which is not registered", rest);
                    return;
                }
                OpenMod(form);
                return;
            }
            if (what == "message") {
                const std::scoped_lock lock{ g_lock };
                g_messageResult = rest == "1";
                g_messageOpen = false;
                return;
            }

            const auto shown = ShownMod();
            if (!shown) {
                return;
            }
            if (what == "leave") {
                Leave();
                return;
            }
            if (what == "page") {
                const auto index = Number(rest).value_or(-1);
                const bool validIndex = index >= 0 && static_cast<std::size_t>(index) < shown->pages.size();
                const auto name = validIndex ? shown->pages[index] : std::string{};
                Call(shown->handle, "SetPage", RE::MakeFunctionArguments(std::string{ name }, static_cast<std::int32_t>(validIndex ? index : -1)));
                return;
            }

            const auto makeInfo = [form = shown->form](const PageSeq& a_pre, int a_place) {
                Recall::ChangeInfo info;
                info.preResets = a_pre.resets;
                info.preBuilds = a_pre.builds;
                info.preMessages = a_pre.messages;
                info.hasSeq = true;
                info.place = a_place;
                info.nonRecordable = a_place >= 0 && Detail::IsHelperNonRecordable(form, a_place);
                return info;
            };
            const auto blocked = [](RE::FormID a_form, int a_place) {
                const std::scoped_lock lock{ g_lock };
                const auto*            opt = PageOf(a_form).At(a_place);
                return opt && (opt->flags & (Flag::kDisabled | Flag::kHidden)) != 0;
            };

            const bool optionIndexed = what == "highlight" || what == "select" || what == "default" || what == "slider" ||
                                       what == "menu" || what == "color" || what == "input" || what == "keymap";
            const auto place = optionIndexed ? Number(rest.substr(0, rest.find('|'))) : std::nullopt;
            if (place) {
                Panel::Cursor(shown->form, *place);
            }
            if (what == "highlight" && place) {
                const auto form = shown->form;
                const auto at = *place;
                {
                    const std::scoped_lock lock{ g_lock };
                    g_highlighted = at;
                    g_highlightQueue[form].push_back(at);
                }
                if (!Call(shown->handle, "HighlightOption", RE::MakeFunctionArguments(static_cast<std::int32_t>(at)))) {
                    const std::scoped_lock lock{ g_lock };
                    if (auto it = g_highlightQueue.find(form); it != g_highlightQueue.end() && !it->second.empty()) {
                        it->second.pop_back();
                    }
                }
            } else if (what == "select" && place) {
                // Remembered once the mod has heard: a toggle's new value, a text's if it changed (a text that keeps
                // its value is a button, and nothing to put back). Then the page is told the mod is done with it, and
                // whether it asked for its page again (ForcePageReset), which is still to come: the page takes no
                // other change until then, so a second click cannot undo the first.
                const auto form = shown->form;
                const auto at = *place;
                const auto done = [form, at](bool a_rebuild) {
                    Tell(form, [at, a_rebuild] { return Core::Json{ { "selected", { { "index", at }, { "rebuild", a_rebuild } } } }; });
                };
                if (blocked(form, at)) {
                    done(false);
                    return;
                }
                const auto info = makeInfo(Detail::PageSeqOf(form), at);
                const auto option = Recall::OptionAt(form, at);
                const bool called = Call(shown->handle, "SelectOption", RE::MakeFunctionArguments(static_cast<std::int32_t>(at)),
                    [form, info, done, option](const RE::BSScript::Variable&) {
                        const bool resetQueued = Detail::PageSeqOf(form).resets != info.preResets;
                        Recall::Changed(form, option, info);
                        done(resetQueued);
                    });
                if (!called) {
                    done(false);
                }
            } else if (what == "default" && place) {
                const auto form = shown->form;
                const auto at = *place;
                if (blocked(form, at)) {
                    return;
                }
                const auto info = makeInfo(Detail::PageSeqOf(form), at);
                const auto option = Recall::OptionAt(form, at);
                Call(shown->handle, "ResetOption", RE::MakeFunctionArguments(static_cast<std::int32_t>(at)),
                    [form, info, option](const RE::BSScript::Variable&) {
                        Recall::Changed(form, option, info);
                    });
            } else if (what == "slider" && place) {
                Call(shown->handle, "RequestSliderDialogData", RE::MakeFunctionArguments(static_cast<std::int32_t>(*place)));
            } else if (what == "menu" && place) {
                Call(shown->handle, "RequestMenuDialogData", RE::MakeFunctionArguments(static_cast<std::int32_t>(*place)));
            } else if (what == "color" && place) {
                Call(shown->handle, "RequestColorDialogData", RE::MakeFunctionArguments(static_cast<std::int32_t>(*place)));
            } else if (what == "input" && place) {
                Call(shown->handle, "RequestInputDialogData", RE::MakeFunctionArguments(static_cast<std::int32_t>(*place)));
            } else if (what == "keymap" && place) {
                // The key by its name (KeyCodeOf); "none" clears it, as SkyUI's unmap gives -1.
                const auto sep = rest.find('|');
                if (sep == std::string_view::npos) {
                    return;
                }
                const auto               name = rest.substr(sep + 1);
                const std::optional<int> key = name == "none" ? std::optional<int>{ -1 } : KeyCodeOf(name);
                if (!key || (*key < 0 && name != "none")) {
                    SKSE::log::warn("[mcm] the page sent a key Lodestar has no code for: {}", name);
                    return;
                }
                const auto form = shown->form;
                const auto at = *place;
                const auto info = makeInfo(Detail::PageSeqOf(form), at);
                const auto option = Recall::OptionAt(form, at);
                const auto after = [form, info, option](const RE::BSScript::Variable&) {
                    Recall::Changed(form, option, info);
                };
                if (*key < 0) {
                    Call(shown->handle, "RemapKey",
                        RE::MakeFunctionArguments(static_cast<std::int32_t>(at), static_cast<std::int32_t>(-1), std::string{}, std::string{}), after);
                    return;
                }
                const auto control = GameControl(*key);
                if (!control.empty()) {
                    Call(shown->handle, "RemapKey",
                        RE::MakeFunctionArguments(static_cast<std::int32_t>(at), static_cast<std::int32_t>(*key), std::string{ control }, std::string{}), after);
                } else {
                    AskOthers(0, at, *key, shown->handle, after);
                }
            } else if (what == "sliderAccept") {
                if (const auto value = Decimal(rest)) {
                    const auto form = shown->form;
                    const auto at = DialogPlace(form);
                    const auto info = makeInfo(Detail::PageSeqOf(form), at);
                    const auto option = at >= 0 ? Recall::OptionAt(form, at) : std::nullopt;
                    Call(shown->handle, "SetSliderValue", RE::MakeFunctionArguments(static_cast<float>(*value)),
                        [form, info, option](const RE::BSScript::Variable&) {
                            Recall::Changed(form, option, info);
                        });
                }
            } else if (what == "menuAccept") {
                if (const auto index = Number(rest)) {
                    const auto                 form = shown->form;
                    int                        at = -1;
                    std::optional<std::string> textFallback;
                    {
                        const std::scoped_lock lock{ g_lock };
                        const auto&            dialog = PageOf(form).Dialog();
                        at = dialog.index;
                        if (*index >= 0 && static_cast<std::size_t>(*index) < dialog.menuOptions.size()) {
                            textFallback = dialog.menuOptions[*index];
                        }
                    }
                    auto info = makeInfo(Detail::PageSeqOf(form), at);
                    info.number = static_cast<float>(*index);
                    info.textFallback = std::move(textFallback);
                    const auto option = at >= 0 ? Recall::OptionAt(form, at) : std::nullopt;
                    Call(shown->handle, "SetMenuIndex", RE::MakeFunctionArguments(static_cast<std::int32_t>(*index)),
                        [form, info = std::move(info), option](const RE::BSScript::Variable&) {
                            Recall::Changed(form, option, info);
                        });
                }
            } else if (what == "colorAccept") {
                if (const auto color = Number(rest)) {
                    const auto form = shown->form;
                    const auto at = DialogPlace(form);
                    const auto info = makeInfo(Detail::PageSeqOf(form), at);
                    const auto option = at >= 0 ? Recall::OptionAt(form, at) : std::nullopt;
                    Call(shown->handle, "SetColorValue", RE::MakeFunctionArguments(static_cast<std::int32_t>(Memory::MaskColorInt(*color))),
                        [form, info, option](const RE::BSScript::Variable&) {
                            Recall::Changed(form, option, info);
                        });
                }
            } else if (what == "inputAccept") {
                const auto form = shown->form;
                const auto at = DialogPlace(form);
                const auto info = makeInfo(Detail::PageSeqOf(form), at);
                const auto option = at >= 0 ? Recall::OptionAt(form, at) : std::nullopt;
                Call(shown->handle, "SetInputText", RE::MakeFunctionArguments(std::string{ rest }),
                    [form, info, option](const RE::BSScript::Variable&) {
                        Recall::Changed(form, option, info);
                    });
            }
        }

        // Escape, or the host ending the menu: as back.
        void Client::Close()
        {
            Leave();
            CloseMenu();
        }

        // The menu closed externally (tm, load screen, another menu): release the shown mod and any pending ShowMessage.
        void Client::OnClosed()
        {
            Leave();
        }

        void ResetSession()
        {
            {
                const std::scoped_lock lock{ g_lock };
                g_entries.clear();
                g_pages.clear();
                ForgetHelpers();
                g_dirty.clear();
                g_pageSeq.clear();
                g_highlightQueue.clear();
                g_shown = 0;
                g_highlighted = -1;
                g_messageOpen = false;
                g_messageResult = false;
            }
            Recall::GameLoading();
        }

        // Quitting to the Main Menu drops every registered mod and stale VM handle before a New Game can start.
        class MainMenuSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_event && a_event->opening && a_event->menuName == RE::MainMenu::MENU_NAME) {
                    ResetSession();
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        MainMenuSink g_mainMenuSink;
        bool         g_mainMenuListening = false;

        void EnsureMainMenuListener(RE::UI* a_ui)
        {
            if (!g_mainMenuListening && a_ui) {
                a_ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_mainMenuSink);
                g_mainMenuListening = true;
            }
        }

        // ---- The surface ----

        class McmSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "mcm"; }
            Core::Json       Defaults() const override { return { { "autoRestore", "both" } }; }
            // Always on, and not offered with an on/off switch: off, the Journal's Mod Configuration would open
            // SkyUI's menu, which Lodestar replaces, or nothing at all.
            bool Switchable() const override { return false; }

            Core::Json Panel() const override
            {
                using Core::Json;
                const Json choices = Json::array({
                    Json{ { "value", "both" }, { "label", "New game & load" } },
                    Json{ { "value", "newgame" }, { "label", "New game only" } },
                    Json{ { "value", "manual" }, { "label", "Manual only" } },
                });
                const Json autoRestore{ { "key", "autoRestore" }, { "label", "MCM memory auto-restore" }, { "choices", choices } };
                return { { "title", "Mod Configuration" }, { "fields", Json::array({ autoRestore }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                auto* ui = RE::UI::GetSingleton();
                if (!ui) {
                    return false;
                }
                PreindexHelpers();
                EnsureMainMenuListener(ui);
                if (!g_registered) {
                    ui->Register(kMenuName, &ConfigMenu::Create);
                    g_registered = true;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    g_shell.Stop();
                    SKSE::log::error("[mcm] the menu could not be put in the engine's table");
                    return false;
                }
                Configure(a_settings);
                LoadStars();
                Panel::Start();
                Recall::Start();
                g_on = true;
                return true;
            }

            void Disable() override
            {
                g_on = false;
                Recall::Stop();
                Panel::Stop();
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json& a_settings) override
            {
                const std::string mode = a_settings.is_object() && a_settings.contains("autoRestore") && a_settings["autoRestore"].is_string()
                                             ? a_settings["autoRestore"].get<std::string>()
                                             : std::string{ "both" };
                Recall::SetAutoRestore(Memory::AutoRestoreOf(mode));
            }
        };
    }

    // ---- Internal.h ----

    namespace Detail
    {
        std::recursive_mutex& Lock() { return g_lock; }

        bool MenuUp() { return g_menuUp.load(); }

        PageSeq PageSeqLocked(RE::FormID a_form)
        {
            const auto it = g_pageSeq.find(a_form);
            return it != g_pageSeq.end() ? it->second : PageSeq{};
        }

        PageSeq PageSeqOf(RE::FormID a_form)
        {
            const std::scoped_lock lock{ g_lock };
            return PageSeqLocked(a_form);
        }

        // ---- Calling scripts (Internal.h) ----

        namespace
        {
            // Runs a_then once a call has returned, with what it returned, on the VM's thread.
            class Then final : public RE::BSScript::IStackCallbackFunctor
            {
            public:
                explicit Then(std::function<void(const RE::BSScript::Variable&)> a_then) :
                    _then(std::move(a_then))
                {}

                void operator()(RE::BSScript::Variable a_result) override
                {
                    if (_then) {
                        _then(a_result);
                    }
                }

                void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

            private:
                std::function<void(const RE::BSScript::Variable&)> _then;
            };

            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> Callback(std::function<void(const RE::BSScript::Variable&)> a_then)
            {
                RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
                if (a_then) {
                    callback.reset(new Then(std::move(a_then)));
                }
                return callback;
            }
        }

        bool Arguments::operator()(RE::BSScrapArray<RE::BSScript::Variable>& a_dst) const
        {
            a_dst.resize(static_cast<std::uint32_t>(values.size()));
            for (std::size_t i = 0; i < values.size(); ++i) {
                a_dst[static_cast<std::uint32_t>(i)] = values[i];
            }
            return true;
        }

        bool CallMethod(RE::VMHandle a_handle, std::string_view a_class, std::string_view a_function, RE::BSScript::IFunctionArguments* a_args,
            std::function<void(const RE::BSScript::Variable&)> a_then)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (!vm || !a_handle) {
                delete a_args;
                return false;
            }
            auto callback = Callback(std::move(a_then));
            return vm->DispatchMethodCall(a_handle, a_class, a_function, a_args, callback);
        }

        bool CallStatic(std::string_view a_class, std::string_view a_function, RE::BSScript::IFunctionArguments* a_args,
            std::function<void(const RE::BSScript::Variable&)> a_then)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (!vm) {
                delete a_args;
                return false;
            }
            auto callback = Callback(std::move(a_then));
            return vm->DispatchStaticCall(a_class, a_function, a_args, callback);
        }

        RE::BSTSmartPointer<RE::BSScript::Object> ObjectOf(RE::VMHandle a_handle, std::string_view a_class)
        {
            RE::BSTSmartPointer<RE::BSScript::Object> object;
            auto*                                     vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (vm && a_handle) {
                vm->FindBoundObject(a_handle, std::string{ a_class }.c_str(), object);
            }
            return object;
        }

        std::vector<Entry>& Entries() { return g_entries; }

        Entry* Find(RE::FormID a_form)
        {
            if (!a_form) {
                return nullptr;
            }
            const auto it = std::ranges::find(g_entries, a_form, &Entry::form);
            return it != g_entries.end() ? &*it : nullptr;
        }

        Page& PageOf(RE::FormID a_form) { return g_pages[a_form]; }

        Json PageJson(RE::FormID a_form)
        {
            auto json = PageOf(a_form).ToJson(Translated);
            if (json.contains("content")) {
                auto&      content = json["content"];
                const auto logo = LogoOf(content["source"].get<std::string>());
                content["url"] = logo ? Json(logo->url) : Json(nullptr);
                content["width"] = logo ? logo->width : 0;
                content["height"] = logo ? logo->height : 0;
            }
            return json;
        }

        // Falls back to the Journal Menu's Scaleform GFxTranslator for mods (e.g. DBReV, ISS-0091) that install
        // a per-movie JSON translator on Journal Menu instead of overriding the global loader translator.
        std::optional<std::string> TranslateViaJournalMenu(std::string_view a_key)
        {
            if (a_key.empty()) {
                return std::nullopt;
            }
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(RE::JournalMenu::MENU_NAME) : nullptr;
            auto*      movie = menu ? menu->uiMovie.get() : nullptr;
            if (!movie) {
                return std::nullopt;
            }
            // Do NOT use GetState<GFxTranslator>(): CommonLibSSE-NG unconditionally calls Release() on null.
            auto* raw = movie->GetStateAddRef<RE::GFxTranslator>(RE::GFxState::StateType::kTranslator);
            if (!raw) {
                return std::nullopt;
            }
            RE::GPtr<RE::GFxTranslator> translator(raw);
            raw->Release();

            const int wideLen = ::MultiByteToWideChar(CP_UTF8, 0, a_key.data(), static_cast<int>(a_key.size()), nullptr, 0);
            if (wideLen <= 0) {
                return std::nullopt;
            }
            std::wstring wideKey(static_cast<std::size_t>(wideLen), L'\0');
            ::MultiByteToWideChar(CP_UTF8, 0, a_key.data(), static_cast<int>(a_key.size()), wideKey.data(), wideLen);

            RE::GFxWStringBuffer::Reserve<512> reserve;
            RE::GFxWStringBuffer               buffer(reserve);
            RE::GFxTranslator::TranslateInfo   info;
            info.key = wideKey.c_str();
            info.result = &buffer;
            info.instanceName = "";
            info.flags = RE::GFxTranslator::TranslateInfo::Flag::kNone;
            translator->Translate(&info);
            if (buffer.empty() || !buffer.c_str()) {
                return std::nullopt;
            }

            const std::wstring_view outWide(buffer.c_str(), buffer.size());
            const int utf8Len = ::WideCharToMultiByte(CP_UTF8, 0, outWide.data(), static_cast<int>(outWide.size()), nullptr, 0, nullptr, nullptr);
            if (utf8Len <= 0) {
                return std::nullopt;
            }
            std::string outUtf8(static_cast<std::size_t>(utf8Len), '\0');
            ::WideCharToMultiByte(CP_UTF8, 0, outWide.data(), static_cast<int>(outWide.size()), outUtf8.data(), utf8Len, nullptr, nullptr);
            if (outUtf8.empty() || outUtf8 == a_key) {
                return std::nullopt;
            }
            return outUtf8;
        }

        std::string Translated(const std::string& a_text)
        {
            return TranslateText(a_text, [](std::string_view a_key) -> std::optional<std::string> {
                std::string result;
                if (SKSE::Translation::Translate(std::string{ a_key }, result) && !result.empty() && result != a_key) {
                    return result;
                }
                return TranslateViaJournalMenu(a_key);
            });
        }

        bool Showing(RE::FormID a_form)
        {
            return a_form && g_menuUp && g_shown == a_form;
        }

        void Registered(RE::FormID a_form, RE::VMHandle a_handle, std::string a_modName, std::string a_file, std::vector<std::string> a_pages)
        {
            g_scripts = true;
            Recall::Registered();
            bool added = false;
            {
                const std::scoped_lock lock{ g_lock };
                auto*                  entry = Find(a_form);
                if (!entry) {
                    entry = &g_entries.emplace_back();
                    added = true;
                }
                entry->form = a_form;
                entry->handle = a_handle;
                entry->modName = std::move(a_modName);
                entry->file = std::move(a_file);
                entry->pages = std::move(a_pages);
                SKSE::log::info("[mcm] {} the menu of {} ({}, {} pages)", added ? "registered" : "registered again", entry->modName, entry->file,
                    entry->pages.size());
            }
            if (added) {
                SKSE::GetTaskInterface()->AddTask([] {
                    if (g_menuUp) {
                        g_shell.Update(ModList());
                    }
                });
            }
        }

        void Tell(RE::FormID a_form, std::function<Json()> a_build)
        {
            SKSE::GetTaskInterface()->AddTask([a_form, build = std::move(a_build)] {
                if (!Showing(a_form)) {
                    return;
                }
                Json message;
                {
                    const std::scoped_lock lock{ g_lock };
                    message = build();
                }
                if (!message.is_null() && !message.empty()) {
                    g_shell.Update(message);
                }
            });
        }

        void PageBuilt(RE::FormID a_form)
        {
            {
                const std::scoped_lock lock{ g_lock };
                ++g_pageSeq[a_form].builds;
                g_dirty.erase(a_form);
            }
            Recall::OnPageBuilt(a_form);
            Tell(a_form, [a_form] { return Json{ { "page", PageJson(a_form) } }; });
        }

        void OptionsChanged(RE::FormID a_form, int a_place, bool a_send)
        {
            {
                const std::scoped_lock lock{ g_lock };
                g_dirty[a_form].insert(a_place);
            }
            if (!a_send) {
                return;
            }
            Tell(a_form, [a_form] {
                const auto& page = PageOf(a_form);
                Json        options = Json::array();
                for (const int place : g_dirty[a_form]) {
                    if (const auto* option = page.At(place)) {
                        options.push_back(Page::OptionJson(place, *option, Translated));
                    }
                }
                g_dirty.erase(a_form);
                return Json{ { "options", std::move(options) } };
            });
        }

        void HighlightDone(RE::FormID a_form)
        {
            int index = -1;
            {
                const std::scoped_lock lock{ g_lock };
                if (auto it = g_highlightQueue.find(a_form); it != g_highlightQueue.end() && !it->second.empty()) {
                    index = it->second.front();
                    it->second.pop_front();
                } else {
                    index = g_highlighted;
                }
            }
            Tell(a_form, [a_form, index] { return Json{ { "info", { { "index", index }, { "text", Translated(PageOf(a_form).Info()) } } } }; });
        }

        void DialogDone(RE::FormID a_form)
        {
            Tell(a_form, [a_form] { return Json{ { "dialog", PageOf(a_form).DialogJson(Translated) } }; });
        }

        void ResetPage(RE::FormID a_form)
        {
            {
                const std::scoped_lock lock{ g_lock };
                ++g_pageSeq[a_form].resets;
            }
            SKSE::GetTaskInterface()->AddTask([a_form] {
                RE::VMHandle handle = 0;
                std::string  name;
                int          index = -1;
                bool         showing = false;
                {
                    const std::scoped_lock lock{ g_lock };
                    showing = Showing(a_form);
                    if (showing) {
                        if (const auto* entry = Find(a_form)) {
                            handle = entry->handle;
                            const auto& page = PageOf(a_form);
                            name = page.Name();
                            index = page.Number() - 1;
                            if (!name.empty()) {
                                for (std::size_t i = 0; i < entry->pages.size(); ++i) {
                                    if (Memory::SamePage(entry->pages[i], name)) {
                                        index = static_cast<int>(i);
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                if (!showing || !handle || !Call(handle, "SetPage", RE::MakeFunctionArguments(std::move(name), static_cast<std::int32_t>(index)))) {
                    Recall::FlushPending(a_form);
                }
            });
        }

        bool OpenMessage(RE::FormID a_form, std::string a_text, bool a_withCancel, std::string a_accept, std::string a_cancel)
        {
            {
                const std::scoped_lock lock{ g_lock };
                if (!Showing(a_form) || g_messageOpen) {
                    return false;
                }
                g_messageOpen = true;
                g_messageResult = false;
                ++g_pageSeq[a_form].messages;
            }
            Tell(a_form, [text = std::move(a_text), accept = std::move(a_accept), cancel = a_withCancel ? std::move(a_cancel) : std::string{}] {
                return Json{ { "message", { { "text", Translated(text) }, { "accept", Translated(accept) }, { "cancel", Translated(cancel) } } } };
            });
            // Nobody is there to answer once the menu has closed: the script waits no longer.
            SKSE::GetTaskInterface()->AddTask([a_form] {
                if (!Showing(a_form)) {
                    const std::scoped_lock lock{ g_lock };
                    g_messageOpen = false;
                }
            });
            return true;
        }

        bool MessageOpen()
        {
            const std::scoped_lock lock{ g_lock };
            if (g_messageOpen && !g_menuUp) {
                g_messageOpen = false;
            }
            return g_messageOpen;
        }

        bool MessageResult()
        {
            const std::scoped_lock lock{ g_lock };
            return g_messageResult;
        }
    }

    namespace Detail
    {
        void SendMemory()
        {
            if (g_menuUp) {
                g_shell.Update({ { "memory", Recall::State() } });
            }
        }

        void SendRemembered(Json a_remembered)
        {
            if (g_menuUp) {
                g_shell.Update({ { "remembered", std::move(a_remembered) } });
            }
        }

        RE::FormID ShownForm()
        {
            return g_menuUp ? g_shown.load() : RE::FormID{ 0 };
        }

        void PanelOpen(RE::FormID a_form)
        {
            if (!Own() || Recall::Restoring()) {
                return;
            }
            if (g_menuUp) {
                if (a_form && a_form != g_shown) {
                    g_shell.Update({ { "opened", IdOf(a_form) } });
                    OpenMod(a_form);
                }
                return;
            }
            if (a_form) {
                g_pending = a_form;
            }
            Open();
        }

        void PanelClose()
        {
            g_pending = 0;
            if (g_menuUp) {
                Leave();
                CloseMenu();
            }
        }

        void PanelShowList()
        {
            if (g_menuUp && g_shown) {
                Leave();
                g_shell.Update({ { "list", true } });
            }
        }

        void PanelSelectPage(int a_index)
        {
            if (g_menuUp && g_shown) {
                g_client.OnPage(std::format("page|{}", a_index));
            }
        }

        void PanelSetPages(std::vector<std::string> a_pages)
        {
            const auto form = ShownForm();
            if (!form) {
                return;
            }
            {
                const std::scoped_lock lock{ g_lock };
                if (auto* entry = Find(form)) {
                    entry->pages = std::move(a_pages);
                }
            }
            Tell(form, [form] {
                const auto* entry = Find(form);
                if (!entry) {
                    return Core::Json{};
                }
                Core::Json pages = Core::Json::array();
                for (const auto& page : entry->pages) {
                    pages.push_back(Translated(page));
                }
                return Core::Json{ { "config", { { "id", IdOf(form) }, { "name", Translated(entry->modName) }, { "pages", std::move(pages) } } } };
            });
        }
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        Detail::PreindexHelpers();
        EnsureMainMenuListener(RE::UI::GetSingleton());
        return std::make_unique<McmSurface>();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        using Message = SKSE::MessagingInterface;
        if (a_type == Message::kPreLoadGame) {
            // Every menu registers again once the game has loaded: its quest may be gone, or another.
            ResetSession();
        } else if (a_type == Message::kPostLoadGame || a_type == Message::kNewGame) {
            // A new game or loaded save gets the memory's settings once its menus have registered (Recall.cpp).
            if (a_type == Message::kNewGame) {
                Recall::NewGame();
            } else {
                Recall::GameLoaded();
            }
            // Menus whose quest hears no game load (no SKI_PlayerLoadGameAlias) register on this, as they did on
            // SkyUI's manager's. Sent once: Lodestar's menus register themselves as their scripts start.
            SKSE::ModCallbackEvent ready{ "SKICP_configManagerReady", "", 0.0f, RE::TESForm::LookupByEditorID<RE::TESQuest>("SKI_ConfigManagerInstance") };
            if (auto* source = SKSE::GetModCallbackEventSource()) {
                source->SendEvent(&ready);
            }
        }
    }

    bool Own()
    {
        return g_on && g_scripts;
    }

    void Open()
    {
        if (!g_shell.Ready()) {
            SKSE::log::warn("[mcm] the page is not ready: the menu stays closed");
            return;
        }
        g_shown = 0;
        {
            const std::scoped_lock lock{ g_lock };
            g_messageOpen = false;
            g_messageResult = false;
        }
        if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
            queue->AddMessage(kMenuName, RE::UI_MESSAGE_TYPE::kShow, nullptr);
        }
    }
}
