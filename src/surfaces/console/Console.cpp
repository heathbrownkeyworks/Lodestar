#include "surfaces/console/Console.h"

#include "core/Clipboard.h"
#include "core/Frame.h"
#include "core/InputMap.h"
#include "core/MenuShell.h"
#include "core/Takeover.h"
#include "surfaces/console/Inspect.h"
#include "surfaces/console/Model.h"
#include "surfaces/console/Pick.h"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <span>
#include <Windows.h>

namespace Lodestar::Console
{
    namespace
    {
        constexpr const char* kHistoryPath = "Data/SKSE/Plugins/LodestarConsoleHistory.json";
        constexpr std::size_t kMaxLogLines = 300;
        constexpr const char* kKeptAddHistory = "_lodestarAddHistory";
        constexpr const char* kKeptClearHistory = "_lodestarClearHistory";

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
            void       OnClosed() override;
            bool       Adopt() override;
        };

        Core::Shadow g_shadow{ RE::Console::MENU_NAME };
        Client       g_client;
        // Over other menus (depth 12) + works at main menu + gamepad actions so X/Y/LB/RB/triggers work.
        Core::MenuShell g_shell{ "console", g_shadow, g_client, Core::MenuShell::Pad::kActions, nullptr, true, true };

        Model::History                   g_history;
        std::vector<Model::CommandEntry> g_commands;
        bool                             g_commandsLoaded = false;

        // Captured console output from _global.Console.AddHistory (and fallback ConsoleLog::buffer).
        std::mutex                     g_logLock;
        std::vector<Model::OutputLine> g_log;
        std::string                    g_execCaptured;
        std::string                    g_asyncRaw;
        bool                           g_capturingExec = false;
        bool                           g_logSeeded = false;
        bool                           g_addHistoryTapped = false;
        bool                           g_tapWarned = false;
        bool                           g_suppressClearTap = false;
        std::atomic_bool               g_enabled{ false };
        std::atomic_bool               g_pageUp{ false };
        std::atomic_bool               g_flushQueued{ false };

        // Ahead of MenuControls in BSInputDeviceManager: while Lodestar's Console page owns UI mode over
        // the hidden vanilla RE::Console (depth 12 > MagelightFocusMenu depth 10), strip Skyrim's UserEvent
        // name ("Click", "PickPrevious", "PickNext", etc.) from mouse button/wheel events so vanilla
        // ClickHandler / RE::Console never ray-picks 3D world references behind the terminal UI. Magelight
        // reads mouse buttons by raw DirectInput IDCode, so clicks and wheel scroll still reach the page.
        class MouseGuard final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_events || !g_pageUp.load(std::memory_order_relaxed) || !g_shadow.Hidden()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                for (auto* event = *a_events; event; event = event->next) {
                    auto* button = event->GetDevice() == RE::INPUT_DEVICE::kMouse ? event->AsButtonEvent() : nullptr;
                    if (!button) {
                        continue;
                    }
                    static const RE::BSFixedString kNoName{ "" };
                    button->SetUserEvent(kNoName);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        MouseGuard g_mouse;

        // ClickHandler::CanProcess (slot 0x1) & ClickHandler::ProcessButton (slot 0x5 on non-VR): block raw
        // engine click-to-pick regardless of input-sink ordering or mods (e.g. More Informative Console) checking
        // raw IDCode while Lodestar's Console page owns the screen.
        constexpr std::size_t kClickCanProcess = 0x1;
        constexpr std::size_t kClickProcessButton = 0x5;
        bool                  ClickCanProcessThunk(RE::MenuEventHandler* a_this, RE::InputEvent* a_event);
        bool                  ClickProcessButtonThunk(RE::MenuEventHandler* a_this, RE::ButtonEvent* a_event);
        REL::Relocation<decltype(&ClickCanProcessThunk)>    g_clickCanProcess;
        REL::Relocation<decltype(&ClickProcessButtonThunk)> g_clickProcessButton;
        bool                                                g_clickHooked = false;

        bool ClickCanProcessThunk(RE::MenuEventHandler* a_this, RE::InputEvent* a_event)
        {
            if (g_pageUp.load(std::memory_order_relaxed) && g_shadow.Hidden()) {
                return false;
            }
            return g_clickCanProcess(a_this, a_event);
        }

        bool ClickProcessButtonThunk(RE::MenuEventHandler* a_this, RE::ButtonEvent* a_event)
        {
            if (g_pageUp.load(std::memory_order_relaxed) && g_shadow.Hidden()) {
                return false;
            }
            return g_clickProcessButton(a_this, a_event);
        }

        void HookClickHandler()
        {
            if (g_clickHooked || REL::Module::IsVR()) {
                return;
            }
            REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_ClickHandler[0] };
            g_clickCanProcess = vtable.write_vfunc(kClickCanProcess, ClickCanProcessThunk);
            g_clickProcessButton = vtable.write_vfunc(kClickProcessButton, ClickProcessButtonThunk);
            g_clickHooked = true;
            SKSE::log::info("[console] ClickHandler CanProcess/ProcessButton hooks installed");
        }

        // Authoritative reference selected through Lodestar while the Console page is open, so an
        // external click-through selection cannot hijack commands like disable/enable/moveto.
        RE::ObjectRefHandle g_trackedRef;
        RE::ObjectRefHandle g_lastPushedRef;
        bool                g_hasTrackedRef = false;
        std::atomic_bool    g_pendingSelectCmd{ false };

        RE::GPtr<RE::GFxFunctionHandler> g_addHistoryTap;
        RE::GPtr<RE::GFxFunctionHandler> g_clearHistoryTap;

        // Ray-pick cycle list from the last 3D world click.
        std::vector<Pick::Hit> g_pickHits;
        std::size_t            g_pickIndex = 0;

        // Settings
        bool g_inspectorOpenDefault = true;

        void LoadHistory()
        {
            std::error_code ec;
            if (!std::filesystem::exists(kHistoryPath, ec)) {
                return;
            }
            std::ifstream in(kHistoryPath);
            if (!in) {
                return;
            }
            try {
                Core::Json j;
                in >> j;
                g_history.FromJson(j);
            } catch (...) {
                SKSE::log::warn("[console] could not parse {}", kHistoryPath);
            }
        }

        void SaveHistory()
        {
            std::error_code ec;
            std::filesystem::create_directories("Data/SKSE/Plugins", ec);
            std::ofstream out(kHistoryPath, std::ios::trunc);
            if (out) {
                out << g_history.ToJson().dump(2);
            }
        }

        void LoadCommandTable()
        {
            if (g_commandsLoaded) {
                return;
            }
            g_commandsLoaded = true;
            g_commands.clear();

            auto appendRange = [](RE::SCRIPT_FUNCTION* a_first, std::size_t a_count) {
                if (!a_first) {
                    return;
                }
                for (std::size_t i = 0; i < a_count; ++i) {
                    const auto& fn = a_first[i];
                    if (!fn.functionName || !*fn.functionName) {
                        continue;
                    }
                    std::string params;
                    if (fn.params && fn.numParams > 0) {
                        for (std::uint16_t p = 0; p < fn.numParams; ++p) {
                            if (p > 0) {
                                params += ' ';
                            }
                            const char* pname = fn.params[p].paramName;
                            if (fn.params[p].optional) {
                                params += '[';
                            }
                            params += (pname && *pname) ? pname : "arg";
                            if (fn.params[p].optional) {
                                params += ']';
                            }
                        }
                    }
                    g_commands.push_back(Model::CommandEntry{
                        .name = fn.functionName,
                        .shortName = (fn.shortName && *fn.shortName) ? fn.shortName : "",
                        .help = (fn.helpString && *fn.helpString) ? fn.helpString : "",
                        .params = std::move(params),
                        .isRef = fn.referenceFunction,
                    });
                }
            };

            const std::size_t consoleCount = RE::SCRIPT_FUNCTION::Commands::kConsoleCommandsEnd - RE::SCRIPT_FUNCTION::Commands::kConsoleOpBase;
            appendRange(RE::SCRIPT_FUNCTION::GetFirstConsoleCommand(), consoleCount);
            appendRange(RE::SCRIPT_FUNCTION::GetFirstScriptCommand(), RE::SCRIPT_FUNCTION::Commands::kScriptCommandsEnd);
            SKSE::log::info("[console] indexed {} native console and script commands", g_commands.size());
        }

        Core::Json LinesToJson(const std::vector<Model::OutputLine>& a_lines)
        {
            Core::Json arr = Core::Json::array();
            for (const auto& l : a_lines) {
                arr.push_back({
                    { "text", l.text },
                    { "kind", l.kind },
                    { "formId", l.formId },
                });
            }
            return arr;
        }

        RE::Console* GetConsoleMenu()
        {
            auto* ui = RE::UI::GetSingleton();
            return ui ? ui->GetMenu<RE::Console>().get() : nullptr;
        }

        void FlushAsyncOutput()
        {
            g_flushQueued.store(false, std::memory_order_release);
            if (!g_enabled.load(std::memory_order_relaxed)) {
                return;
            }
            std::string raw;
            {
                const std::scoped_lock lock{ g_logLock };
                raw = std::move(g_asyncRaw);
                g_asyncRaw.clear();
            }
            if (raw.empty()) {
                return;
            }
            std::vector<Model::OutputLine> lines;
            Model::AppendOutputBlock(lines, raw, kMaxLogLines);
            if (lines.empty()) {
                return;
            }
            {
                const std::scoped_lock lock{ g_logLock };
                g_log.insert(g_log.end(), lines.begin(), lines.end());
                Model::TrimLog(g_log, kMaxLogLines);
            }
            g_shell.Update({ { "append", LinesToJson(lines) } });
        }

        // Intercepts _global.Console.AddHistory on the shadowed vanilla console.swf so every command
        // result, error, and ConsoleLog::Print message (synchronous or queued via ConsoleData) is
        // captured verbatim while keeping the hidden movie in sync.
        class AddHistoryTap final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kKeptAddHistory, a_params.retVal, a_params.args, a_params.argCount);
                }
                if (!g_enabled.load(std::memory_order_relaxed) || a_params.argCount < 1 || !a_params.args || !a_params.args[0].IsString()) {
                    return;
                }
                const char* text = a_params.args[0].GetString();
                if (!text || !*text) {
                    return;
                }
                bool scheduleFlush = false;
                {
                    const std::scoped_lock lock{ g_logLock };
                    g_logSeeded = true;
                    if (g_capturingExec) {
                        g_execCaptured.append(text);
                    } else {
                        g_asyncRaw.append(text);
                        scheduleFlush = !g_flushQueued.exchange(true, std::memory_order_acq_rel);
                    }
                }
                if (scheduleFlush) {
                    if (auto* tasks = SKSE::GetTaskInterface()) {
                        tasks->AddTask(FlushAsyncOutput);
                    }
                }
            }
        };

        class ClearHistoryTap final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kKeptClearHistory, a_params.retVal, a_params.args, a_params.argCount);
                }
                if (!g_enabled.load(std::memory_order_relaxed)) {
                    return;
                }
                {
                    const std::scoped_lock lock{ g_logLock };
                    if (g_suppressClearTap) {
                        return;
                    }
                    g_log.clear();
                    g_asyncRaw.clear();
                    g_execCaptured.clear();
                    g_logSeeded = true;
                }
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([] {
                        if (g_enabled.load(std::memory_order_relaxed)) {
                            g_shell.Update({ { "cleared", true } });
                        }
                    });
                }
            }
        };

        bool TapConsoleMovie(RE::GFxMovieView& a_movie)
        {
            RE::GFxValue consoleObj;
            if ((!a_movie.GetVariable(&consoleObj, "_global.Console") || !consoleObj.IsObject()) &&
                (!a_movie.GetVariable(&consoleObj, "Console") || !consoleObj.IsObject())) {
                return false;
            }

            auto wrapMember = [&](const char* a_name, const char* a_kept, RE::GPtr<RE::GFxFunctionHandler>& a_handler, auto a_make) -> bool {
                RE::GFxValue existing;
                if (consoleObj.GetMember(a_kept, &existing) && !existing.IsUndefined()) {
                    return true;
                }
                RE::GFxValue own;
                if (!consoleObj.GetMember(a_name, &own) || own.IsUndefined()) {
                    return false;
                }
                if (!a_handler) {
                    a_handler = a_make();
                }
                RE::GFxValue standIn;
                a_movie.CreateFunction(&standIn, a_handler.get());
                return consoleObj.SetMember(a_kept, own) && consoleObj.SetMember(a_name, standIn);
            };

            const bool tappedAdd = wrapMember("AddHistory", kKeptAddHistory, g_addHistoryTap,
                [] { return RE::make_gptr<AddHistoryTap>(); });
            (void)wrapMember("ClearHistory", kKeptClearHistory, g_clearHistoryTap,
                [] { return RE::make_gptr<ClearHistoryTap>(); });

            {
                const std::scoped_lock lock{ g_logLock };
                if (tappedAdd && !g_addHistoryTapped) {
                    SKSE::log::info("[console] tapped _global.Console.AddHistory for command output capture");
                }
                g_addHistoryTapped = tappedAdd;
            }
            return tappedAdd;
        }

        bool EnsureMovieTapped()
        {
            auto* menu = GetConsoleMenu();
            if (!menu || !menu->uiMovie) {
                return false;
            }
            const bool ok = TapConsoleMovie(*menu->uiMovie);
            if (!ok) {
                const std::scoped_lock lock{ g_logLock };
                if (!g_tapWarned) {
                    g_tapWarned = true;
                    SKSE::log::warn("[console] _global.Console.AddHistory not found on Console movie; falling back to ConsoleLog");
                }
            }
            return ok;
        }

        void ClearAllLogs()
        {
            if (auto* log = RE::ConsoleLog::GetSingleton()) {
                log->buffer.clear();
            }
            {
                const std::scoped_lock lock{ g_logLock };
                g_log.clear();
                g_asyncRaw.clear();
                g_execCaptured.clear();
                g_logSeeded = true;
                g_suppressClearTap = true;
            }
            struct ResetSuppress
            {
                ~ResetSuppress()
                {
                    const std::scoped_lock lock{ g_logLock };
                    g_suppressClearTap = false;
                }
            } reset;

            if (auto* menu = GetConsoleMenu(); menu && menu->uiMovie) {
                menu->uiMovie->Invoke("_global.Console.ClearHistory", nullptr, nullptr, 0);
            }
        }

        Core::Json ReadExistingLog()
        {
            // Drain any asynchronous AddHistory chunks that arrived while the console was opening.
            std::string pendingAsync;
            bool        shouldSeed = false;
            {
                const std::scoped_lock lock{ g_logLock };
                pendingAsync = std::move(g_asyncRaw);
                g_asyncRaw.clear();
                shouldSeed = !g_logSeeded && g_log.empty() && pendingAsync.empty();
                g_logSeeded = true;
            }

            if (!pendingAsync.empty()) {
                std::vector<Model::OutputLine> lines;
                Model::AppendOutputBlock(lines, pendingAsync, kMaxLogLines);
                const std::scoped_lock lock{ g_logLock };
                g_log.insert(g_log.end(),
                    std::make_move_iterator(lines.begin()),
                    std::make_move_iterator(lines.end()));
                Model::TrimLog(g_log, kMaxLogLines);
            } else if (shouldSeed) {
                std::string seedText;
                if (auto* menu = GetConsoleMenu(); menu && menu->uiMovie) {
                    RE::GFxValue histVal;
                    if (menu->uiMovie->GetVariable(&histVal, "_global.Console.ConsoleInstance.CommandHistory.text") &&
                        histVal.IsString()) {
                        if (const char* s = histVal.GetString(); s && *s) {
                            seedText = s;
                        }
                    }
                }
                if (seedText.empty()) {
                    if (auto* log = RE::ConsoleLog::GetSingleton(); log && !log->buffer.empty()) {
                        seedText.assign(log->buffer.c_str(), log->buffer.size());
                    }
                }
                if (!seedText.empty()) {
                    std::vector<Model::OutputLine> lines;
                    Model::AppendOutputBlock(lines, seedText, kMaxLogLines);
                    const std::scoped_lock lock{ g_logLock };
                    g_log.insert(g_log.end(),
                        std::make_move_iterator(lines.begin()),
                        std::make_move_iterator(lines.end()));
                    Model::TrimLog(g_log, kMaxLogLines);
                }
            }

            const std::scoped_lock lock{ g_logLock };
            return LinesToJson(g_log);
        }

        void SelectRefHandle(RE::ObjectRefHandle a_handle)
        {
            g_trackedRef = a_handle;
            g_hasTrackedRef = true;
            if (auto* menu = GetConsoleMenu()) {
                menu->SetSelectedRef(a_handle);
            }
        }

        void ClearSelectedRef()
        {
            g_trackedRef = {};
            g_hasTrackedRef = true;
            if (auto* menu = GetConsoleMenu()) {
                menu->SetSelectedRef(static_cast<RE::TESObjectREFR*>(nullptr));
            }
        }

        Core::Json PickInfoJson()
        {
            if (g_pickHits.empty()) {
                return nullptr;
            }
            return {
                { "index", g_pickIndex + 1 },
                { "total", g_pickHits.size() },
            };
        }

        void PushSelectedState(bool a_includeWorld = false)
        {
            const auto handle = RE::Console::GetSelectedRefHandle();
            g_lastPushedRef = handle;
            const auto selected = RE::Console::GetSelectedRef();
            Core::Json payload{
                { "selected", Inspect::InspectRef(selected.get()) },
                { "pick", PickInfoJson() },
            };
            if (a_includeWorld) {
                payload["world"] = Inspect::InspectWorld();
            }
            g_shell.Update(payload);
        }

        // Skyrim's `prid` / `PickRefByID` queues selection updates on the Console menu message queue so
        // RE::Console::GetSelectedRefHandle() may not change until the next frame. Sync the Inspector
        // whenever the engine's selected handle changes while the Console page is open.
        class ConsoleTick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                if (!g_pageUp.load(std::memory_order_relaxed)) {
                    return;
                }
                const auto current = RE::Console::GetSelectedRefHandle();
                if (current == g_lastPushedRef) {
                    return;
                }
                if (g_pendingSelectCmd.exchange(false, std::memory_order_acq_rel) || !g_hasTrackedRef) {
                    g_trackedRef = current;
                    g_hasTrackedRef = true;
                    PushSelectedState(true);
                } else if (current != g_trackedRef) {
                    if (auto* menu = GetConsoleMenu()) {
                        if (g_trackedRef) {
                            menu->SetSelectedRef(g_trackedRef);
                        } else {
                            menu->SetSelectedRef(static_cast<RE::TESObjectREFR*>(nullptr));
                        }
                    }
                    g_lastPushedRef = g_trackedRef;
                    SKSE::log::debug("[console] reverted external selection drift ({:08X} -> {:08X})",
                        current.native_handle(), g_trackedRef.native_handle());
                }
            }
        };

        ConsoleTick g_tick;

        void ExecuteInput(std::string_view a_input)
        {
            const auto cmds = Model::SplitCommands(a_input);
            if (cmds.empty()) {
                return;
            }

            EnsureMovieTapped();

            std::vector<Model::OutputLine> pendingLines;
            auto*                          log = RE::ConsoleLog::GetSingleton();

            // Flush any queued background console output ahead of the newly submitted command.
            {
                std::string earlier;
                {
                    const std::scoped_lock lock{ g_logLock };
                    earlier = std::move(g_asyncRaw);
                    g_asyncRaw.clear();
                }
                if (!earlier.empty()) {
                    std::vector<Model::OutputLine> lines;
                    Model::AppendOutputBlock(lines, earlier, kMaxLogLines);
                    if (!lines.empty()) {
                        {
                            const std::scoped_lock lock{ g_logLock };
                            g_log.insert(g_log.end(), lines.begin(), lines.end());
                            Model::TrimLog(g_log, kMaxLogLines);
                        }
                        pendingLines.insert(pendingLines.end(),
                            std::make_move_iterator(lines.begin()),
                            std::make_move_iterator(lines.end()));
                    }
                }
            }

            for (const auto& cmd : cmds) {
                g_history.Push(cmd);

                // Local convenience commands
                if (Model::IsClearCommand(cmd)) {
                    ClearAllLogs();
                    pendingLines.clear();
                    g_shell.Update({ { "cleared", true }, { "history", g_history.ToJson() } });
                    continue;
                }

                Model::OutputLine echo{ .text = cmd, .kind = "cmd", .formId = {} };
                {
                    const std::scoped_lock lock{ g_logLock };
                    g_log.push_back(echo);
                    Model::TrimLog(g_log, kMaxLogLines);
                }
                pendingLines.push_back(std::move(echo));

                const std::size_t beforeLen = log ? log->buffer.size() : 0;
                const std::string beforeLast = (log && log->lastMessage[0] != '\0') ? std::string{ log->lastMessage } : std::string{};

                {
                    const std::scoped_lock lock{ g_logLock };
                    g_execCaptured.clear();
                    g_capturingExec = true;
                }
                struct EndCapture
                {
                    ~EndCapture()
                    {
                        const std::scoped_lock lock{ g_logLock };
                        g_capturingExec = false;
                    }
                };
                const bool isSelectCmd = Model::IsSelectionCommand(cmd);
                if (!isSelectCmd && g_hasTrackedRef) {
                    const auto currentHandle = RE::Console::GetSelectedRefHandle();
                    if (g_pendingSelectCmd.exchange(false, std::memory_order_acq_rel)) {
                        g_trackedRef = currentHandle;
                    } else if (currentHandle != g_trackedRef) {
                        if (auto* menu = GetConsoleMenu()) {
                            if (g_trackedRef) {
                                menu->SetSelectedRef(g_trackedRef);
                            } else {
                                menu->SetSelectedRef(static_cast<RE::TESObjectREFR*>(nullptr));
                            }
                        }
                        SKSE::log::debug("[console] reverted external selection drift ({:08X} -> {:08X}) before running '{}'",
                            currentHandle.native_handle(), g_trackedRef.native_handle(), cmd);
                    }
                }

                {
                    EndCapture guard;
                    const RE::GFxValue arg{ cmd.c_str() };
                    if (!g_shadow.Call("ExecuteCommand", std::span<const RE::GFxValue>{ &arg, 1 })) {
                        RE::Console::ExecuteCommand(cmd.c_str());
                    }
                    Core::Host::SyncMenusVisible();
                }

                if (isSelectCmd) {
                    if (const auto explicitId = Model::ParseSelectCommandFormId(cmd)) {
                        if (auto* form = RE::TESForm::LookupByID(*explicitId)) {
                            if (auto* ref = form->As<RE::TESObjectREFR>()) {
                                SelectRefHandle(ref->GetHandle());
                                g_pendingSelectCmd.store(false, std::memory_order_release);
                            } else {
                                g_pendingSelectCmd.store(true, std::memory_order_release);
                            }
                        } else {
                            g_pendingSelectCmd.store(true, std::memory_order_release);
                        }
                    } else {
                        g_pendingSelectCmd.store(true, std::memory_order_release);
                    }
                    g_trackedRef = RE::Console::GetSelectedRefHandle();
                    g_hasTrackedRef = true;
                }

                std::string captured;
                bool        tapped = false;
                {
                    const std::scoped_lock lock{ g_logLock };
                    captured = std::move(g_execCaptured);
                    g_execCaptured.clear();
                    tapped = g_addHistoryTapped;
                }

                std::vector<Model::OutputLine> cmdOutput;
                if (!captured.empty()) {
                    Model::AppendOutputBlock(cmdOutput, captured, kMaxLogLines);
                } else if (!tapped && log) {
                    if (log->buffer.size() > beforeLen) {
                        const std::string_view diff(log->buffer.c_str() + beforeLen, log->buffer.size() - beforeLen);
                        Model::AppendOutputBlock(cmdOutput, diff, kMaxLogLines);
                    } else if (log->lastMessage[0] != '\0' && std::string_view{ log->lastMessage } != beforeLast) {
                        Model::AppendOutputBlock(cmdOutput, log->lastMessage, kMaxLogLines);
                    }
                }

                if (!cmdOutput.empty()) {
                    {
                        const std::scoped_lock lock{ g_logLock };
                        g_log.insert(g_log.end(), cmdOutput.begin(), cmdOutput.end());
                        Model::TrimLog(g_log, kMaxLogLines);
                    }
                    pendingLines.insert(pendingLines.end(),
                        std::make_move_iterator(cmdOutput.begin()),
                        std::make_move_iterator(cmdOutput.end()));
                }
            }

            if (cmds.size() > 1 && pendingLines.size() > kMaxLogLines) {
                const std::size_t trimmed = pendingLines.size() - kMaxLogLines;
                pendingLines.erase(pendingLines.begin(), pendingLines.begin() + static_cast<std::ptrdiff_t>(trimmed));
                pendingLines.insert(pendingLines.begin(), Model::OutputLine{
                    .text = std::format("... ({} earlier lines omitted)", trimmed),
                    .kind = "warn",
                    .formId = {},
                });
            }

            Core::Json appended = LinesToJson(pendingLines);
            SaveHistory();

            const auto selectedHandle = RE::Console::GetSelectedRefHandle();
            g_lastPushedRef = selectedHandle;
            const auto selected = RE::Console::GetSelectedRef();
            g_shell.Update({
                { "append", std::move(appended) },
                { "history", g_history.ToJson() },
                { "selected", Inspect::InspectRef(selected.get()) },
                { "world", Inspect::InspectWorld() },
            });
        }

        bool Wants(RE::IMenu& a_built)
        {
            if (!(g_shell.Ready() || g_shell.LoadsAtMainMenu())) {
                return false;
            }
            if (a_built.uiMovie) {
                TapConsoleMovie(*a_built.uiMovie);
            }
            return true;
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        bool Client::Adopt()
        {
            EnsureMovieTapped();
            return true;
        }

        Core::Json Client::State()
        {
            g_pageUp.store(true, std::memory_order_release);
            g_trackedRef = RE::Console::GetSelectedRefHandle();
            g_lastPushedRef = g_trackedRef;
            g_hasTrackedRef = true;
            g_pendingSelectCmd.store(false, std::memory_order_release);
            LoadCommandTable();
            EnsureMovieTapped();
            g_pickHits.clear();
            g_pickIndex = 0;

            Core::Json closeKeys = Core::Json::array();
            if (const auto* events = RE::UserEvents::GetSingleton()) {
                closeKeys = Core::InputMap::Keys(RE::UserEvents::INPUT_CONTEXT_ID::kConsole, events->console);
                if (closeKeys.empty()) {
                    closeKeys = Core::InputMap::Keys(RE::UserEvents::INPUT_CONTEXT_ID::kGameplay, events->console);
                }
            }

            const auto selected = RE::Console::GetSelectedRef();
            return {
                { "log", ReadExistingLog() },
                { "history", g_history.ToJson() },
                { "selected", Inspect::InspectRef(selected.get()) },
                { "world", Inspect::InspectWorld() },
                { "quick", Model::QuickCommandsJson() },
                { "inspectorOpen", g_inspectorOpenDefault },
                { "pick", nullptr },
                { "closeKeys", std::move(closeKeys) },
            };
        }

        void Client::OnPage(std::string_view a_message)
        {
            const auto bar = a_message.find('|');
            const auto cmd = a_message.substr(0, bar);
            const auto rest = bar == std::string_view::npos ? std::string_view{} : a_message.substr(bar + 1);

            if (cmd == "exec") {
                ExecuteInput(rest);
                return;
            }

            if (cmd == "refcmd") {
                // "refcmd|<hex>|<command>" — selects the reference and runs the bare command so
                // hex FormIDs (e.g. 3D004E89) never fail Skyrim's console parser as "3D004E89.disable".
                const auto sep = rest.find('|');
                if (sep == std::string_view::npos) {
                    return;
                }
                const auto idStr = rest.substr(0, sep);
                const auto refCmd = rest.substr(sep + 1);
                if (refCmd.empty()) {
                    return;
                }
                if (const auto id = Model::ParseFormId(idStr)) {
                    if (auto* form = RE::TESForm::LookupByID(*id)) {
                        if (auto* ref = form->As<RE::TESObjectREFR>()) {
                            SelectRefHandle(ref->GetHandle());
                            g_lastPushedRef = ref->GetHandle();
                            g_pendingSelectCmd.store(false, std::memory_order_release);
                            ExecuteInput(refCmd);
                            return;
                        }
                    }
                }
                g_shell.Update({ { "toast", std::format("Reference {} not found", idStr) } });
                return;
            }

            if (cmd == "complete") {
                LoadCommandTable();
                const auto matches = Model::CompleteCommand(rest, g_commands, 12);
                Core::Json arr = Core::Json::array();
                for (const auto& m : matches) {
                    arr.push_back({
                        { "name", m.name },
                        { "shortName", m.shortName },
                        { "help", m.help },
                        { "params", m.params },
                        { "isRef", m.isRef },
                        { "replaceStart", m.replaceStart },
                        { "replaceEnd", m.replaceEnd },
                    });
                }
                g_shell.Update({ { "completions", std::move(arr) }, { "completeQuery", std::string{ rest } } });
                return;
            }

            if (cmd == "pick") {
                // "pick|<nx>|<ny>"
                const auto sep = rest.find('|');
                if (sep == std::string_view::npos) {
                    return;
                }
                try {
                    const float nx = std::stof(std::string{ rest.substr(0, sep) });
                    const float ny = std::stof(std::string{ rest.substr(sep + 1) });
                    g_pickHits = Pick::RayPick(nx, ny);
                    g_pickIndex = 0;
                    if (!g_pickHits.empty()) {
                        SelectRefHandle(g_pickHits[0].handle);
                    } else {
                        ClearSelectedRef();
                    }
                    PushSelectedState();
                } catch (...) {}
                return;
            }

            if (cmd == "pickcycle") {
                if (g_pickHits.size() > 1) {
                    const int delta = rest == "-1" ? -1 : 1;
                    g_pickIndex = (g_pickIndex + g_pickHits.size() + static_cast<std::size_t>(delta > 0 ? 1 : -1)) % g_pickHits.size();
                    SelectRefHandle(g_pickHits[g_pickIndex].handle);
                    PushSelectedState();
                }
                return;
            }

            if (cmd == "select") {
                if (rest == "clear") {
                    g_pickHits.clear();
                    g_pickIndex = 0;
                    ClearSelectedRef();
                    PushSelectedState();
                    return;
                }
                if (rest == "player") {
                    g_pickHits.clear();
                    g_pickIndex = 0;
                    if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                        SelectRefHandle(player->GetHandle());
                    }
                    PushSelectedState();
                    return;
                }
                if (const auto id = Model::ParseFormId(rest)) {
                    if (auto* form = RE::TESForm::LookupByID(*id)) {
                        if (auto* ref = form->As<RE::TESObjectREFR>()) {
                            g_pickHits.clear();
                            g_pickIndex = 0;
                            SelectRefHandle(ref->GetHandle());
                            PushSelectedState();
                        } else {
                            // Non-ref form: open directly in inspector drill-down
                            g_shell.Update({ { "inspectedForm", Inspect::InspectForm(form) } });
                        }
                    }
                }
                return;
            }

            if (cmd == "inspect") {
                // "inspect|form|<hex>" or "inspect|scripts|<hex>"
                const auto sep = rest.find('|');
                if (sep == std::string_view::npos) {
                    return;
                }
                const auto kind = rest.substr(0, sep);
                const auto idStr = rest.substr(sep + 1);
                const auto id = Model::ParseFormId(idStr);
                auto*      form = id ? RE::TESForm::LookupByID(*id) : nullptr;
                if (kind == "form") {
                    g_shell.Update({ { "inspectedForm", Inspect::InspectForm(form) } });
                } else if (kind == "scripts") {
                    auto data = Inspect::InspectScriptsAndAliases(form);
                    if (!data.contains("formId")) {
                        data["formId"] = std::string{ idStr };
                    }
                    g_shell.Update({ { "scriptsData", std::move(data) } });
                }
                return;
            }

            if (cmd == "nearby") {
                g_shell.Update({ { "nearby", Pick::NearbyRefs() } });
                return;
            }

            if (cmd == "refresh") {
                PushSelectedState(true);
                return;
            }

            if (cmd == "clear") {
                ClearAllLogs();
                g_shell.Update({ { "cleared", true } });
                return;
            }

            if (cmd == "copy") {
                const bool ok = Core::Clipboard::WriteText(rest);
                g_shell.Update({ { "toast", ok ? std::format("Copied: {}", rest) : "Clipboard unavailable" } });
                return;
            }

            if (cmd == "paste") {
                g_shell.Update({ { "pasted", Core::Clipboard::ReadText() } });
                return;
            }
        }

        void Client::Close()
        {
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(RE::Console::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        }

        void Client::OnClosed()
        {
            g_pageUp.store(false, std::memory_order_release);
            g_pendingSelectCmd.store(false, std::memory_order_release);
            g_hasTrackedRef = false;
            g_trackedRef = {};
            g_lastPushedRef = {};
        }

        class ConsoleSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "console"; }

            Core::Json Defaults() const override
            {
                return {
                    { "inspectorOpen", true },
                };
            }

            Core::Json Panel() const override
            {
                return {
                    { "title", "Console" },
                    { "fields", Core::Json::array({
                        { { "key", "inspectorOpen" }, { "label", "Open Inspector by default" } },
                    }) },
                };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[console] not on VR");
                    return false;
                }
                auto* devices = RE::BSInputDeviceManager::GetSingleton();
                if (!devices) {
                    SKSE::log::error("[console] the game has no input devices to listen to");
                    return false;
                }
                Configure(a_settings);
                LoadHistory();
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    g_shell.Stop();
                    return false;
                }
                g_enabled.store(true, std::memory_order_release);
                HookClickHandler();
                devices->PrependEventSink(&g_mouse);
                Core::Frame::Use(g_tick);
                EnsureMovieTapped();
                g_shell.Adopt();
                return true;
            }

            void Disable() override
            {
                g_pageUp.store(false, std::memory_order_release);
                g_enabled.store(false, std::memory_order_release);
                Core::Frame::Unuse(g_tick);
                if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
                    devices->RemoveEventSink(&g_mouse);
                }
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json& a_settings) override
            {
                g_inspectorOpenDefault = a_settings.value("inspectorOpen", true);
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<ConsoleSurface>();
    }
}
