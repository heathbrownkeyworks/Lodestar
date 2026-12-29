#include "surfaces/message/Message.h"

#include "core/MenuShell.h"
#include "core/Takeover.h"
#include "surfaces/mcm/Translate.h"

namespace Lodestar::Message
{
    namespace
    {
        // Marks a movie whose functions Lodestar stands in for already.
        constexpr const char* kPrepared = "LodestarMessage";

        // Where the movie's own functions are kept while Lodestar's have their names.
        constexpr const char* kKeptText = "LodestarSetMessage";
        constexpr const char* kKeptButtons = "LodestarSetupButtons";

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ RE::MessageBoxMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "message", g_shadow, g_client, Core::MenuShell::Pad::kKeys, nullptr, true };

        // The message as the page last got it, and a number that changes with it: the page sends the number
        // back with a press, so a press meant for a message that has gone answers nothing. Game thread only.
        Core::Json    g_sent;
        std::uint32_t g_serial = 0;

        // The game keeps the messages that wait for an answer under a lock. False when what the library takes
        // for that lock did not look like one at the start: then it is left alone.
        bool g_locks = false;

        // What the game's own box takes for a button that backs out, in the player's language. The game seldom
        // says which button that is.
        std::vector<std::string> g_backLabels;

        void ReadBackLabels()
        {
            g_backLabels.clear();
            for (const char* label : { "Done", "No", "Cancel", "Exit", "Back" }) {
                std::string translated;
                g_backLabels.push_back(SKSE::Translation::Translate(std::string{ "$" } + label, translated) && !translated.empty() ? translated : label);
            }
        }

        // Scaleform's MessageBoxMenu translates "$KEY" tokens (e.g. NFF's "$FF_Outfits_0",
        // "$FF_Cancel") through BSScaleformTranslator when drawing message text and buttons.
        std::string Translated(std::string_view a_text)
        {
            return Mcm::TranslateText(a_text, [](std::string_view a_key) -> std::optional<std::string> {
                std::string result;
                if (SKSE::Translation::Translate(std::string{ a_key }, result) && !result.empty()) {
                    return result;
                }
                return std::nullopt;
            });
        }

        // The message the game's box shows, which is the last one it was given: its "text", its "buttons",
        // which of them backing out presses ("cancel", below 0 for none: the one the game names, else the
        // first that reads like one), and what else the game says of it. Null when no message waits.
        Core::Json Shown()
        {
            auto& lock = RE::MessageBoxMenu::GetQueueLock();
            if (g_locks) {
                lock.Lock();
            }
            std::string              rawBody;
            std::vector<std::string> rawButtons;
            std::int32_t             cancelIndex = -1;
            std::int32_t             warningType = 0;
            bool                     isCancellable = false;
            bool                     useHtml = false;
            bool                     verticalButtons = false;
            bool                     hasData = false;
            if (const auto* data = RE::MessageBoxMenu::GetCurrentMessageBoxData()) {
                hasData = true;
                rawBody = data->bodyText.c_str() ? data->bodyText.c_str() : "";
                rawButtons.reserve(data->buttonText.size());
                for (const auto& button : data->buttonText) {
                    rawButtons.emplace_back(button.c_str() ? button.c_str() : "");
                }
                cancelIndex = data->cancelButtonIndex;
                warningType = data->warningType;
                isCancellable = data->isCancellable;
                useHtml = data->useHtml;
                verticalButtons = data->verticalButtons;
            }
            if (g_locks) {
                lock.Unlock();
            }
            if (!hasData) {
                return {};
            }
            Core::Json buttons = Core::Json::array();
            for (const auto& button : rawButtons) {
                buttons.push_back(Translated(button));
            }
            int cancel = cancelIndex >= 0 && static_cast<std::size_t>(cancelIndex) < buttons.size() ? cancelIndex : -1;
            for (std::size_t i = 0; cancel < 0 && i < buttons.size(); ++i) {
                if (std::ranges::find(g_backLabels, buttons[i].get_ref<const std::string&>()) != g_backLabels.end()) {
                    cancel = static_cast<int>(i);
                }
            }
            return { { "text", rawBody.starts_with("$$") ? rawBody : Translated(rawBody) },
                { "cancel", cancel },
                { "cancellable", isCancellable },
                { "html", useHtml },
                { "vertical", verticalButtons },
                { "kind", warningType },
                { "buttons", std::move(buttons) } };
        }

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // A message whose text is "$$...$$" tells the game's movie to load another movie in its place, which
        // only that movie can do. HTML the page does not draw, and a message with no button it could not answer.
        bool Ours(const Core::Json& a_shown)
        {
            return !a_shown.is_null() && !a_shown["html"].get<bool>() && !a_shown["buttons"].empty() &&
                   !a_shown["text"].get_ref<const std::string&>().starts_with("$$");
        }

        // On the thread the engine builds the menu on, which is the one it handles its menus on: what it has
        // open is safe to ask there.
        bool Wants(RE::IMenu&)
        {
            if (!g_shell.Ready()) {
                return false;
            }
            auto* ui = RE::UI::GetSingleton();
            // At the main menu the page draws too (its view is marked as a main-menu page), so a message there,
            // such as the content a save needs that is missing, is the page's as it is in a game.
            if (!ui || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) {
                SKSE::log::debug("[message] built on a loading screen: the game's own");
                return false;
            }
            const auto shown = Shown();
            const bool ours = Ours(shown);
            SKSE::log::debug("[message] built: {}: {}", ours ? "the page's" : "the game's own", Text(shown));
            return ours;
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        // Game thread. The game told its movie of a message: another came while the box was up, or the one
        // under the message just answered shows again.
        void Changed()
        {
            const auto shown = Shown();
            if (shown.is_null() || shown == g_sent) {
                return;
            }
            if (!Ours(shown)) {
                SKSE::log::debug("[message] the next is the game's own: {}", Text(shown));
                g_shell.GiveBack();
                return;
            }
            g_sent = shown;
            Core::Json update = shown;
            update["serial"] = ++g_serial;
            SKSE::log::debug("[message] the next: {}", Text(update));
            g_shell.Update(update);
        }

        // Stands in for the movie's SetMessage and setupButtons, which the game calls with each message it
        // shows. The movie's own runs first.
        class ChangeHandler : public RE::GFxFunctionHandler
        {
        public:
            explicit ChangeHandler(const char* a_kept) :
                _kept(a_kept)
            {}

            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(_kept, a_params.retVal, a_params.args, a_params.argCount);
                }
                SKSE::GetTaskInterface()->AddTask([] { Changed(); });
            }

        private:
            const char* _kept;
        };

        RE::GPtr<RE::GFxFunctionHandler> g_textHandler;  // made at the first open
        RE::GPtr<RE::GFxFunctionHandler> g_buttonsHandler;

        // Puts Lodestar's functions in the open menu's movie, once for each movie.
        void Prepare()
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(RE::MessageBoxMenu::MENU_NAME) : nullptr;
            auto*      movie = menu ? menu->uiMovie.get() : nullptr;
            RE::GFxValue box;
            if (!movie || !movie->GetVariable(&box, "_root.MessageMenu") || !box.IsObject()) {
                SKSE::log::warn("[message] the game's box has no movie to listen to: a message that follows another goes unseen");
                return;
            }
            RE::GFxValue marked;
            if (box.GetMember(kPrepared, &marked) && !marked.IsUndefined()) {
                return;
            }
            box.SetMember(kPrepared, RE::GFxValue{ true });
            if (!g_textHandler) {
                g_textHandler = RE::make_gptr<ChangeHandler>(kKeptText);
                g_buttonsHandler = RE::make_gptr<ChangeHandler>(kKeptButtons);
            }
            const auto wrap = [&](const char* a_name, const char* a_kept, RE::GFxFunctionHandler* a_handler) {
                RE::GFxValue own;
                RE::GFxValue standIn;
                movie->CreateFunction(&standIn, a_handler);
                if (!box.GetMember(a_name, &own) || own.IsUndefined() || !box.SetMember(a_kept, own) || !box.SetMember(a_name, standIn)) {
                    SKSE::log::warn("[message] the movie has no {} to listen to", a_name);
                }
            };
            wrap("SetMessage", kKeptText, g_textHandler.get());
            wrap("setupButtons", kKeptButtons, g_buttonsHandler.get());
        }

        // The message with its "serial". Game thread: the shell opens over others.
        Core::Json Client::State()
        {
            Prepare();
            g_sent = Shown();
            if (!Ours(g_sent)) {
                SKSE::log::debug("[message] at show time the message is no longer Lodestar's: {}", Text(g_sent));
                g_shell.GiveBack();
                return Core::Json::object();
            }
            Core::Json state = g_sent;
            state["serial"] = ++g_serial;
            return state;
        }

        // "press|<serial>|<button>": buttonPress, as the movie calls it.
        void Client::OnPage(std::string_view a_message)
        {
            constexpr std::string_view kPress = "press|";
            const auto                 bar = a_message.find('|', kPress.size());
            std::uint32_t              serial = 0;
            std::uint32_t              button = 0;
            if (!a_message.starts_with(kPress) || bar == a_message.npos ||
                std::from_chars(a_message.data() + kPress.size(), a_message.data() + bar, serial).ec != std::errc{} ||
                std::from_chars(a_message.data() + bar + 1, a_message.data() + a_message.size(), button).ec != std::errc{}) {
                return;
            }
            const auto shown = Shown();
            if (serial != g_serial || shown.is_null() || button >= shown["buttons"].size()) {
                SKSE::log::debug("[message] a press for a message that has gone");
                return;
            }
            SKSE::log::debug("[message] pressed {}: {}", button, Text(shown["buttons"][button]));
            // Nothing more is taken for this message, and whatever shows next is new to the page, even if it
            // reads the same.
            ++g_serial;
            g_sent = nullptr;
            const RE::GFxValue pressed[]{ RE::GFxValue{ static_cast<double>(button) } };
            g_shadow.Call("buttonPress", pressed);
        }

        // The page lost the keyboard with the message unanswered (a load screen): the game's own box takes it
        // from here.
        void Client::Close()
        {
            SKSE::log::debug("[message] left unanswered: the game's own box shows it");
            g_shadow.Reveal();
        }

        class MessageSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "message"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Message boxes" } }; }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[message] not on VR: its menus are laid out differently and are not covered yet");
                    return false;
                }
                // A BSSpinLock is { owningThread, lockCount }: either all zero (unlocked) or held with a small count.
                const auto* lock = reinterpret_cast<const volatile std::uint32_t*>(&RE::MessageBoxMenu::GetQueueLock());
                const std::uint32_t owner = lock[0];
                const std::uint32_t count = lock[1];
                g_locks = (owner == 0 && count == 0) || (owner != 0 && count > 0 && count < 16);
                if (!g_locks) {
                    SKSE::log::warn("[message] the lock on the game's messages is not where it is expected: read without it");
                }
                ReadBackLabels();
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    g_shell.Stop();
                    return false;
                }
                return true;
            }

            // Switched off with the box open: the page goes and the game's own box comes into view.
            void Disable() override
            {
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<MessageSurface>();
    }
}
