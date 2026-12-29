#include "surfaces/tutorial/Tutorial.h"

#include <charconv>
#include <mutex>

#include "core/MenuShell.h"
#include "core/MovieCalls.h"
#include "core/Takeover.h"
#include "surfaces/tutorial/Model.h"

namespace Lodestar::Tutorial
{
    namespace
    {
        constexpr const char* kPrepared = "LodestarTutorial";
        constexpr const char* kKeptApply = "LodestarApplyButtonArt";

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ RE::TutorialMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "tutorial", g_shadow, g_client, Core::MenuShell::Pad::kActions, nullptr, true };

        std::mutex    g_captureLock;
        std::string   g_capturedTitle;
        std::string   g_capturedRaw;
        std::uint32_t g_serial = 0;

        // Receives the button name returned by TutorialMenu's GetButtonFromUserEvent GameDelegate callback.
        class ButtonAnswer final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                name = a_params.argCount > 0 && a_params.args[0].IsString() ? a_params.args[0].GetString() : "";
            }

            std::string name;
        };

        RE::GPtr<ButtonAnswer> g_buttonAnswer;

        std::string Translate(std::string_view a_text)
        {
            if (!a_text.starts_with('$')) {
                return std::string{ a_text };
            }
            std::string out;
            if (SKSE::Translation::Translate(std::string{ a_text }, out) && !out.empty() && out != a_text) {
                return out;
            }
            return std::string{ a_text.substr(1) };
        }

        // Reads a string member from a GFx DisplayObject / TextField (trying both the clip and its inner textField).
        std::string ReadFieldMember(const RE::GFxValue& a_clip, const char* a_member)
        {
            if (!a_clip.IsObject()) {
                return {};
            }
            RE::GFxValue val;
            if (a_clip.GetMember(a_member, &val) && val.IsString() && val.GetString()) {
                return val.GetString();
            }
            RE::GFxValue inner;
            if (a_clip.GetMember("textField", &inner) && inner.IsObject() && inner.GetMember(a_member, &val) &&
                val.IsString() && val.GetString()) {
                return val.GetString();
            }
            return {};
        }

        bool FindRoot(RE::IMenu& a_menu, RE::GFxValue& a_root)
        {
            auto* movie = a_menu.uiMovie.get();
            if (!movie) {
                return false;
            }
            if (movie->GetVariable(&a_root, "_root.Menu_mc") && a_root.IsObject()) {
                return true;
            }
            auto& tut = static_cast<RE::TutorialMenu&>(a_menu);
            a_root = tut.GetRoot();
            return a_root.IsObject();
        }

        std::string ReadTitle(const RE::GFxValue& a_root)
        {
            for (const char* field : { "HelpTitle", "TitleText", "MessageHeader" }) {
                RE::GFxValue clip;
                if (a_root.GetMember(field, &clip) && clip.IsObject()) {
                    if (auto text = ReadFieldMember(clip, "text"); !text.empty()) {
                        return Translate(text);
                    }
                }
            }
            return {};
        }

        std::string ReadBodyText(const RE::GFxValue& a_root, const char* a_member)
        {
            for (const char* field : { "HelpText", "HelpScrollingText", "MessageText" }) {
                RE::GFxValue clip;
                if (a_root.GetMember(field, &clip) && clip.IsObject()) {
                    if (auto text = ReadFieldMember(clip, a_member); !text.empty()) {
                        return text;
                    }
                }
            }
            return {};
        }

        std::string ReadButtonLabel(const RE::GFxValue& a_root)
        {
            for (const char* field : { "ExitMouseButton", "ExitGamepadButton", "ExitButton" }) {
                RE::GFxValue btn;
                if (a_root.GetMember(field, &btn) && btn.IsObject()) {
                    for (const char* prop : { "label", "labelID", "_label" }) {
                        RE::GFxValue val;
                        if (btn.GetMember(prop, &val) && val.IsString() && val.GetString() && *val.GetString()) {
                            return Translate(val.GetString());
                        }
                    }
                }
            }
            return Translate("$OK");
        }

        void RefreshOpen();

        // Intercepts Menu_mc.ApplyButtonArt before the movie rewrites [Control] brackets into <img> tags, so we
        // capture the exact untouched text + control event names for inline KeyCaps and the controls strip.
        class ApplyArtHandler final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (a_params.thisPtr && a_params.thisPtr->IsObject()) {
                    std::string title = ReadTitle(*a_params.thisPtr);
                    std::string raw = ReadBodyText(*a_params.thisPtr, "text");
                    {
                        const std::scoped_lock lock{ g_captureLock };
                        if (!title.empty()) {
                            g_capturedTitle = std::move(title);
                        }
                        if (!raw.empty()) {
                            g_capturedRaw = std::move(raw);
                        }
                    }
                    a_params.thisPtr->Invoke(kKeptApply, a_params.retVal, a_params.args, a_params.argCount);
                }
                SKSE::GetTaskInterface()->AddTask([] { RefreshOpen(); });
            }
        };

        RE::GPtr<ApplyArtHandler> g_applyHandler;

        void Prepare(RE::IMenu& a_menu)
        {
            auto*        movie = a_menu.uiMovie.get();
            RE::GFxValue root;
            if (!movie || !FindRoot(a_menu, root)) {
                return;
            }
            RE::GFxValue marked;
            if (root.GetMember(kPrepared, &marked) && !marked.IsUndefined()) {
                return;
            }
            root.SetMember(kPrepared, RE::GFxValue{ true });
            if (!g_applyHandler) {
                g_applyHandler = RE::make_gptr<ApplyArtHandler>();
            }
            RE::GFxValue own;
            if (root.GetMember("ApplyButtonArt", &own) && !own.IsUndefined()) {
                RE::GFxValue standIn;
                movie->CreateFunction(&standIn, g_applyHandler.get());
                root.SetMember(kKeptApply, own);
                root.SetMember("ApplyButtonArt", standIn);
            }
        }

        std::string ResolveButton(RE::IMenu& a_menu, std::string_view a_control)
        {
            if (!g_buttonAnswer) {
                g_buttonAnswer = RE::make_gptr<ButtonAnswer>();
            }
            g_buttonAnswer->name.clear();
            const std::string  controlStr{ a_control };
            const RE::GFxValue args[]{ RE::GFxValue{ controlStr.c_str() } };
            if (Core::MovieCalls::Ask(a_menu, "GetButtonFromUserEvent", args, *g_buttonAnswer) &&
                !g_buttonAnswer->name.empty()) {
                return g_buttonAnswer->name;
            }
            return {};
        }

        Core::Json ReadCurrentState(std::uint32_t a_serial)
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(RE::TutorialMenu::MENU_NAME) : nullptr;
            if (!menu) {
                return Core::Json::object();
            }
            Prepare(*menu);

            RE::GFxValue root;
            std::string  title;
            std::string  rawText;
            std::string  htmlText;
            std::string  button = Translate("$OK");
            if (FindRoot(*menu, root)) {
                title = ReadTitle(root);
                rawText = ReadBodyText(root, "text");
                htmlText = ReadBodyText(root, "htmlText");
                button = ReadButtonLabel(root);
            }
            {
                const std::scoped_lock lock{ g_captureLock };
                if (title.empty() && !g_capturedTitle.empty()) {
                    title = g_capturedTitle;
                }
                if (!g_capturedRaw.empty()) {
                    rawText = g_capturedRaw;
                }
            }

            const auto resolve = [&](std::string_view a_control) { return ResolveButton(*menu, a_control); };
            return Model::BuildState(title, rawText, htmlText, button, a_serial, resolve);
        }

        void RefreshOpen()
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->IsMenuOpen(RE::TutorialMenu::MENU_NAME)) {
                return;
            }
            const auto state = ReadCurrentState(++g_serial);
            if (!state.contains("lines") || state["lines"].empty()) {
                return;
            }
            g_shell.Update(state);
        }

        bool Wants(RE::IMenu& a_built)
        {
            if (!g_shell.Ready()) {
                return false;
            }
            auto* ui = RE::UI::GetSingleton();
            if (!ui || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) {
                return false;
            }
            {
                const std::scoped_lock lock{ g_captureLock };
                g_capturedTitle.clear();
                g_capturedRaw.clear();
            }
            Prepare(a_built);
            return true;
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        void CloseTutorialMenu()
        {
            if (!g_shadow.Call("CloseMenu")) {
                if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                    queue->AddMessage(RE::TutorialMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
                }
            }
        }

        Core::Json Client::State()
        {
            const auto state = ReadCurrentState(++g_serial);
            if (!state.contains("lines") || state["lines"].empty()) {
                SKSE::log::warn("[tutorial] no tutorial text readable from movie: handing back to vanilla Tutorial Menu");
                g_shell.GiveBack();
                return Core::Json::object();
            }
            SKSE::log::debug("[tutorial] show '{}' ({} paragraphs)",
                state["title"].get_ref<const std::string&>(), state["lines"].size());
            return state;
        }

        void Client::OnPage(std::string_view a_message)
        {
            constexpr std::string_view kDismiss = "dismiss|";
            if (!a_message.starts_with(kDismiss)) {
                return;
            }
            std::uint32_t serial = 0;
            const auto    num = a_message.substr(kDismiss.size());
            const auto [ptr, ec] = std::from_chars(num.data(), num.data() + num.size(), serial);
            if (ec != std::errc{} || ptr != num.data() + num.size() || serial != g_serial) {
                SKSE::log::debug("[tutorial] ignored stale dismiss {}", a_message);
                return;
            }
            ++g_serial;
            {
                const std::scoped_lock lock{ g_captureLock };
                g_capturedTitle.clear();
                g_capturedRaw.clear();
            }
            CloseTutorialMenu();
        }

        void Client::Close()
        {
            SKSE::log::debug("[tutorial] closed by shell");
            CloseTutorialMenu();
        }

        class TutorialSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "tutorial"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Tutorials" } }; }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[tutorial] not on VR");
                    return false;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    g_shell.Stop();
                    return false;
                }
                return true;
            }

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
        return std::make_unique<TutorialSurface>();
    }
}
