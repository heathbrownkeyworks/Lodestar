#include "surfaces/notifications/Tap.h"

#include "core/Hud.h"
#include "core/HudMovie.h"
#include "surfaces/mcm/Translate.h"
#include "surfaces/notifications/History.h"
#include "surfaces/notifications/Kinds.h"
#include "surfaces/notifications/Page.h"

namespace Lodestar::Notifications::Tap
{
    namespace
    {
        constexpr std::uint32_t kNotification = 1;  // HUD_MESSAGE_TYPE: a plain line for the corner list
        constexpr std::uint32_t kShowHintText = 30; // HUD_MESSAGE_TYPE: HUDMovieBaseInstance.ShowTutorialHintText
        constexpr int           kMaxAttempts = 200;

        enum class State
        {
            kOff,
            kOn,
            kRemoving  // off, with the movie still to be put back
        };

        std::atomic<State> g_state{ State::kOff };

        // The movie whose ShowMessage is wrapped. The game builds a new one whenever it rebuilds the HUD.
        std::atomic<RE::GFxMovieView*> g_wrapped{ nullptr };
        std::atomic_int                g_attempts{ 0 };

        // The tap's ear on the HUD.
        class HudTap final : public Core::Hud::Tap
        {
        public:
            bool OnHudMessage(RE::HUDMenu& a_menu, RE::UIMessage& a_message) override;
        };

        HudTap g_tap;

        // The game's words for an item added and removed, by which a line's kind is told (Kinds.h). Written
        // once, on the game thread, before the tap is first on; read wherever a line is taken.
        Words g_words;
        bool  g_wordsRead = false;

        // The game's own words for a save that has been written ("Save successful."), read with the item
        // words. The game has them but shows them nowhere on PC.
        std::string g_savedLine;

        // The engine ends an item's line with the text of one of these two settings (CommonLib's
        // SendHUDMessage::ShowInventoryChangeMessage). A setting that is not there leaves its word empty, and
        // no line is told by it.
        void ReadWords()
        {
            if (g_wordsRead) {
                return;
            }
            g_wordsRead = true;
            auto*      settings = RE::GameSettingCollection::GetSingleton();
            const auto word = [&](const char* a_name) -> std::string {
                const auto* setting = settings ? settings->GetSetting(a_name) : nullptr;
                const char* text =
                    setting && setting->GetType() == RE::Setting::Type::kString ? setting->GetString() : nullptr;
                SKSE::log::debug("[notifications] the game's setting {} is \"{}\"", a_name, text ? text : "(not there)");
                return text ? text : "";
            };
            g_words.added = word("sAddItemtoInventory");
            g_words.removed = word("sRemoveItemfromInventory");
            g_savedLine = word("sSaveSuccessful");
            if (g_savedLine.empty()) {
                g_savedLine = "Game saved.";
            }
        }

        // A save's line held back while a loading screen is up: the autosave before a door is written as the
        // loading screen comes up, and a line drawn under it would be gone before the player could see it.
        std::atomic_bool g_savedWaiting{ false };

        // The line goes the way a mod's Debug.Notification goes: through the HUD's ShowMessage, so the tap takes
        // it for the page and the history, or the game draws it when the page cannot.
        void ShowSaved()
        {
            if (g_state == State::kOn) {
                RE::SendHUDMessage::ShowHUDMessage(g_savedLine.c_str());
            }
        }

        class LoadingEar final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_event && !a_event->opening && a_event->menuName == RE::LoadingMenu::MENU_NAME && g_savedWaiting.exchange(false)) {
                    SKSE::log::debug("[notifications] the loading screen has closed: the save's line is shown");
                    ShowSaved();
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        LoadingEar g_loadingEar;

        // Scaleform's HUD movie translates "$KEY" tokens (and nested/markup forms like
        // "<font color='...'>$KEY</font>") through BSScaleformTranslator when setting the
        // notification text field. Because the tap intercepts ShowMessage before the movie
        // sees it, translate here so both the toast and the notification history show the
        // player's language instead of raw keys like "$PHK_M_NOTPOSESELECTED".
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

        // A plain line has come by: it goes in the history under the game's date and time, and to the page
        // with its kind. False when the page cannot draw it, and the game must.
        bool Take(const char* a_text)
        {
            const std::string line = Translated(a_text ? a_text : "");
            char              when[160]{};
            if (const auto* calendar = RE::Calendar::GetSingleton()) {
                calendar->GetTimeDateString(when, static_cast<std::uint32_t>(std::size(when)), false);
            }
            Lines().Add(line, when);
            return Page::Push(KindOf(line, g_words), line.c_str());
        }

        // Stands in for the HUD movie's own ShowMessage. The original is kept beside it on the same object,
        // as LodestarShowMessage.
        class ShowMessageHandler : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                const char* text = a_params.argCount > 0 && a_params.args[0].IsString() ? a_params.args[0].GetString() : nullptr;
                if (text && g_state == State::kOn && Take(text)) {
                    return;
                }
                if (!a_params.thisPtr || !a_params.thisPtr->Invoke("LodestarShowMessage", nullptr, a_params.args, a_params.argCount)) {
                    SKSE::log::error("[notifications] the game's ShowMessage could not be called: a line was lost");
                }
            }
        };

        void Wrap(RE::HUDMenu& a_menu)
        {
            auto* movie = a_menu.uiMovie.get();
            if (!movie || g_attempts.load() >= kMaxAttempts) {
                return;
            }
            RE::GFxValue hud;
            if (!movie->GetVariable(&hud, "_root.HUDMovieBaseInstance") || !hud.IsObject()) {
                if (++g_attempts == kMaxAttempts) {
                    SKSE::log::warn("[notifications] the HUD movie has no ShowMessage to wrap: lines are taken at HUDMenu instead");
                }
                return;
            }
            RE::GFxValue kept;
            const bool   hasKept = hud.GetMember("LodestarShowMessage", &kept) && !kept.IsUndefined();
            if (movie == g_wrapped.load() && hasKept) {
                return;
            }
            // If Unwrap failed earlier and cleared g_wrapped while LodestarShowMessage is still on the movie,
            // do not overwrite LodestarShowMessage with our wrapper (which would cause infinite recursion).
            if (hasKept) {
                g_wrapped = movie;
                g_attempts = 0;
                return;
            }

            const int    attempt = ++g_attempts;
            RE::GFxValue original;
            if (!hud.GetMember("ShowMessage", &original) || original.IsUndefined()) {
                if (attempt == kMaxAttempts) {
                    SKSE::log::warn("[notifications] the HUD movie has no ShowMessage to wrap: lines are taken at HUDMenu instead");
                }
                return;
            }

            static const RE::GPtr<ShowMessageHandler> handler = RE::make_gptr<ShowMessageHandler>();
            RE::GFxValue                              wrapper;
            movie->CreateFunction(&wrapper, handler.get());
            if (!hud.SetMember("LodestarShowMessage", original) || !hud.SetMember("ShowMessage", wrapper)) {
                return;
            }
            g_wrapped = movie;
            g_attempts = 0;
        }

        void Unwrap(RE::HUDMenu& a_menu)
        {
            auto* movie = a_menu.uiMovie.get();
            if (movie && movie == g_wrapped.load()) {
                RE::GFxValue hud;
                RE::GFxValue original;
                if (movie->GetVariable(&hud, "_root.HUDMovieBaseInstance") && hud.IsObject() &&
                    hud.GetMember("LodestarShowMessage", &original) && !original.IsUndefined()) {
                    hud.SetMember("ShowMessage", original);
                    hud.DeleteMember("LodestarShowMessage");
                }
            }
            g_wrapped = nullptr;
            g_attempts = 0;
        }

        // Tracks whether a ShowTutorialHintText(..., true) call fell through to Flash so its matching hide call
        // also reaches Flash, while hiding calls for hints Lodestar took stay suppressed.
        std::atomic_bool g_hintPassedThrough{ false };

        // Stands in for HUDMovieBaseInstance.ShowTutorialHintText(text, show), used by vanilla HUD hints
        // (kShowHintText) and mods such as The Dragonborn's Bestiary ("Press [K] to access your bestiary.").
        bool ShowTutorialHint(const RE::GFxFunctionHandler::Params& a_call)
        {
            const char* text = a_call.args && a_call.argCount > 0 && a_call.args[0].IsString() ? a_call.args[0].GetString() : nullptr;
            const bool  show = a_call.args && a_call.argCount > 1
                                   ? (a_call.args[1].IsBool() ? a_call.args[1].GetBool()
                                                              : (a_call.args[1].IsNumber() && a_call.args[1].GetNumber() != 0.0))
                                   : (text && *text);
            if (!show) {
                return !g_hintPassedThrough.exchange(false, std::memory_order_acq_rel);
            }
            if (!text || !*text) {
                return true;
            }
            if (g_state == State::kOn && Take(text)) {
                SKSE::log::debug("[notifications] took tutorial hint \"{}\"", text);
                return true;
            }
            g_hintPassedThrough.store(true, std::memory_order_release);
            return false;
        }

        Core::MovieTap g_hintTap{ "notifications", { { "ShowTutorialHintText", ShowTutorialHint } } };

        // Runs inside HUDMenu::ProcessMessage, on whichever thread delivers the message.
        bool HudTap::OnHudMessage(RE::HUDMenu& a_menu, RE::UIMessage& a_message)
        {
            State state = g_state.load();
            if (state == State::kRemoving) {
                Unwrap(a_menu);
                // Unless the surface was switched on again in the meantime, this was the tap's last message.
                // The hook is given back on the game thread, where the surface is switched, so the two
                // cannot cross.
                if (g_state.compare_exchange_strong(state, State::kOff)) {
                    SKSE::GetTaskInterface()->AddTask([] {
                        if (g_state == State::kOff) {
                            Core::Hud::Unuse(g_tap);
                        }
                    });
                }
                return false;
            }
            if (state != State::kOn) {
                return false;
            }

            Wrap(a_menu);
            if (g_wrapped.load() == a_menu.uiMovie.get()) {
                return false;  // ShowMessage does the taking
            }
            // A HUD movie that could not be wrapped: take the line here, before the menu passes it on.
            const auto* data = Core::Hud::AsHudData(a_message);
            if (!data) {
                return false;
            }
            const auto type = data->type.underlying();
            if (type == kNotification) {
                return Take(data->text.c_str());
            }
            if (type == kShowHintText) {
                if (!data->show) {
                    return !g_hintPassedThrough.exchange(false, std::memory_order_acq_rel);
                }
                if (Take(data->text.c_str())) {
                    return true;
                }
                g_hintPassedThrough.store(true, std::memory_order_release);
            }
            return false;
        }
    }

    bool Install()
    {
        ReadWords();
        static const bool listening = [] {
            auto* ui = RE::UI::GetSingleton();
            if (ui) {
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_loadingEar);
            }
            return ui != nullptr;
        }();
        if (!listening) {
            SKSE::log::warn("[notifications] no UI to hear the loading screen by: a save's line is shown at once");
        }
        g_state = State::kOn;
        if (!Core::Hud::Use(g_tap)) {
            g_state = State::kOff;
            return false;
        }
        if (!g_hintTap.Install()) {
            SKSE::log::warn("[notifications] could not install ShowTutorialHintText tap");
        }
        return true;
    }

    void Remove()
    {
        g_hintTap.Remove();
        State on = State::kOn;
        g_state.compare_exchange_strong(on, State::kRemoving);
    }

    void Saved()
    {
        if (g_state != State::kOn) {
            return;
        }
        // SKSE tells of a save before the game writes it. A task runs at the game's next turn of tasks, once
        // the save is written.
        SKSE::GetTaskInterface()->AddTask([] {
            auto* ui = RE::UI::GetSingleton();
            if (ui && ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) {
                SKSE::log::debug("[notifications] a save was written on a loading screen: its line waits for the screen to close");
                g_savedWaiting = true;
                return;
            }
            ShowSaved();
        });
    }

    void Loading()
    {
        g_savedWaiting = false;
        g_hintPassedThrough.store(false, std::memory_order_release);
        g_wrapped = nullptr;
        g_attempts = 0;
    }

    bool Push(const char* a_text)
    {
        return a_text && *a_text && g_state == State::kOn && Take(a_text);
    }
}
