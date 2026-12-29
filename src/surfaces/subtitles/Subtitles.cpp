#include "surfaces/subtitles/Subtitles.h"

#include <chrono>
#include <format>

#include "core/Frame.h"
#include "core/HudMovie.h"
#include "core/HudView.h"
#include "core/SceneDirector.h"
#include "surfaces/mcm/Translate.h"
#include "surfaces/subtitles/Gate.h"
#include "surfaces/subtitles/Watch.h"

namespace Lodestar::Subtitles
{
    namespace
    {
        // The whole screen, so the page can put the line where it likes. Shown only while a line is up.
        Core::HudView g_view{ "subtitles", { .fullscreen = true, .clickThrough = true } };

        // Lines come and go wherever the game calls its HUD movie, and the page answers on Magelight's page
        // thread, so the state below is guarded.
        using Clock = std::chrono::steady_clock;

        std::mutex       g_lock;
        bool             g_ours = false;  // the line on screen is the page's
        std::string      g_last;  // what the page was sent last on 'subtitle'
        bool             g_listening = false;
        Gate             g_gate;
        Watch::CardWatch g_card;
        double           g_sentLetterbox = 0.0;  // last fraction sent on 'letterbox' (page starts at 0)

        Clock::time_point g_lastFrame{};  // game thread
        bool              g_hasFrame = false;

        // Active letterbox bar fraction while SceneDirector is filming an NPC-to-NPC conversation or while
        // DialogueMenu is open; 0.0 during ordinary gameplay or when SceneDirector is absent/off.
        double ActiveLetterbox()
        {
            const double bar = Core::SceneDirector::LetterboxFraction();
            if (bar <= 0.0) {
                return 0.0;
            }
            auto*      ui = RE::UI::GetSingleton();
            const bool inDialogue = ui && ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME);
            return (inDialogue || Core::SceneDirector::IsFilmingScene()) ? bar : 0.0;
        }

        // Sends the active letterbox bar height to the shown subtitles view when it changed (or on reveal).
        // Caller holds g_lock.
        void SyncLetterboxLocked(double a_bar, bool a_force)
        {
            if (!a_force && a_bar == g_sentLetterbox) {
                return;
            }
            const std::string payload = std::format("{:.4f}", a_bar);
            if (g_view.Send("letterbox", payload.c_str())) {
                g_sentLetterbox = a_bar;
            }
        }

        // The movie's own switch, which the game sets from its subtitle options (and switches off while
        // DialogueMenu is open): a HUD movie without the switch shows every line.
        bool Enabled(const RE::GFxValue& a_hud)
        {
            RE::GFxValue field;
            RE::GFxValue enabled;
            return !(a_hud.GetMember("SubtitleText", &field) && field.IsObject() && field.GetMember("enabled", &enabled) &&
                     enabled.IsBool() && !enabled.GetBool());
        }

        // Clears vanilla HUDMenu's SubtitleText so SetSubtitlesEnabled(true) or HUD mode transitions
        // can never reveal stale vanilla subtitle text.
        void ClearVanillaField(RE::GFxValue& a_field)
        {
            RE::GFxValue args[2]{ RE::GFxValue{ " " }, RE::GFxValue{ true } };
            if (!a_field.Invoke("SetText", nullptr, args, 2)) {
                a_field.SetMember("htmlText", RE::GFxValue{ " " });
            }
            a_field.SetMember("_visible", RE::GFxValue{ false });
        }

        void ClearVanilla(RE::GFxValue& a_hud)
        {
            RE::GFxValue field;
            if (a_hud.GetMember("SubtitleText", &field) && field.IsObject()) {
                ClearVanillaField(field);
            }
        }

        // Mirrors HUDMenu.swf's SetSubtitlesEnabled(true) switch update without letting the movie reveal
        // vanilla SubtitleText. False when the HUD movie has no SubtitleText object.
        bool EnableVanillaHidden(RE::GFxValue& a_hud)
        {
            RE::GFxValue field;
            if (!a_hud.GetMember("SubtitleText", &field) || !field.IsObject()) {
                return false;
            }
            field.SetMember("enabled", RE::GFxValue{ true });
            ClearVanillaField(field);
            return true;
        }

        // Scaleform's HUD movie translates "$KEY" tokens through BSScaleformTranslator when setting
        // the subtitle text field; preserve surrounding speaker markup.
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

        // ShowSubtitle(text): the text as the game made it, the speaker's name marked up in front of the line.
        bool Show(const RE::GFxFunctionHandler::Params& a_call)
        {
            const char* raw = a_call.argCount > 0 && a_call.args[0].IsString() ? a_call.args[0].GetString() : nullptr;
            if (!raw || !a_call.thisPtr) {
                return false;
            }
            const bool        enabled = Enabled(*a_call.thisPtr);
            const bool        ready = g_view.Ready();
            const bool        menusShowing = Core::Host::MenusShowing();
            const std::string translated = (ready && menusShowing) ? Translated(raw) : std::string{};

            Gate::Decision decision;
            {
                const double     bar = (ready && menusShowing && enabled) ? ActiveLetterbox() : 0.0;
                std::scoped_lock lock(g_lock);
                decision = g_gate.OnShow(translated, enabled, ready, menusShowing);
                switch (decision.action) {
                case Gate::Action::kPassToVanilla:
                    return false;
                case Gate::Action::kHide:
                    // ToggleMenus (`tm`) is hiding all UI: suppress this subtitle cleanly without queuing a hidden card.
                    g_ours = false;
                    g_last.clear();
                    g_card.OnHidden();
                    g_view.Hide();
                    break;
                case Gate::Action::kSuppressOnly:
                    // Subtitles are currently disabled (e.g. DialogueMenu is open): hold the line for re-enable
                    // and keep vanilla SubtitleText empty so exiting dialogue mid-sentence never flashes vanilla text.
                    break;
                case Gate::Action::kShow:
                    if (!g_view.Show("subtitle", decision.text)) {
                        g_gate.Reset();
                        return false;
                    }
                    g_ours = true;
                    g_last = decision.text;
                    g_card.OnShown(decision.text);
                    SyncLetterboxLocked(bar, bar > 0.0);
                    break;
                }
            }

            ClearVanilla(*a_call.thisPtr);
            if (decision.action == Gate::Action::kShow) {
                Watch::NoteShown(decision.text);
                SKSE::log::debug("[subtitles] \"{}\"", decision.text);
            } else if (decision.action == Gate::Action::kSuppressOnly) {
                SKSE::log::debug("[subtitles] held while disabled: \"{}\"", translated);
            }
            return true;
        }

        // The line the page has up is over: the page is sent an empty text and lets the line go with its own
        // fade. The view stays up until the page says 'idle'. If the page cannot be told, or menus are hidden
        // via `tm` (so CSS fade animations are paused), the view goes now.
        void Let(bool a_clearPending)
        {
            std::scoped_lock lock(g_lock);
            if (a_clearPending) {
                g_gate.OnHide();
            } else {
                (void)g_gate.OnSetEnabled(false, true, true);
            }
            g_card.OnHidden();
            if (!g_ours) {
                return;
            }
            g_ours = false;
            g_last.clear();
            if (!Core::Host::MenusShowing() || !g_view.Show("subtitle", "")) {
                g_view.Hide();
            }
        }

        // HideSubtitle(): the movie's own runs as well, which clears a line the game drew itself.
        bool Hide(const RE::GFxFunctionHandler::Params&)
        {
            Let(true);
            return false;
        }

        // SetSubtitlesEnabled(enable): the movie keeps its switch, a visible Lodestar card fades out on disable,
        // and on re-enable any still-active line held while disabled is shown on Lodestar's view instead of vanilla.
        bool SetEnabled(const RE::GFxFunctionHandler::Params& a_call)
        {
            if (a_call.argCount == 0 || !a_call.args[0].IsBool()) {
                return false;
            }
            if (!a_call.args[0].GetBool()) {
                Let(false);
                return false;
            }
            if (!a_call.thisPtr) {
                return false;
            }
            const bool ready = g_view.Ready();
            const bool menusShowing = Core::Host::MenusShowing();

            Gate::Decision decision;
            {
                const double     bar = (ready && menusShowing) ? ActiveLetterbox() : 0.0;
                std::scoped_lock lock(g_lock);
                decision = g_gate.OnSetEnabled(true, ready, menusShowing);
                switch (decision.action) {
                case Gate::Action::kPassToVanilla:
                    return false;
                case Gate::Action::kHide:
                    g_ours = false;
                    g_last.clear();
                    g_card.OnHidden();
                    g_view.Hide();
                    break;
                case Gate::Action::kSuppressOnly:
                    break;
                case Gate::Action::kShow:
                    if (!g_view.Show("subtitle", decision.text)) {
                        g_gate.Reset();
                        return false;
                    }
                    g_ours = true;
                    g_last = decision.text;
                    g_card.OnShown(decision.text);
                    SyncLetterboxLocked(bar, bar > 0.0);
                    break;
                }
            }

            const bool tookVanilla = EnableVanillaHidden(*a_call.thisPtr);
            if (decision.action == Gate::Action::kShow) {
                Watch::NoteShown(decision.text);
                SKSE::log::debug("[subtitles] resumed on re-enable: \"{}\"", decision.text);
            }
            return tookVanilla;
        }

        // Page thread: Magelight calls only, nothing from RE::. The page draws nothing now, and says which text
        // it was sent last. An answer about an older text comes after a newer line, which keeps the view up.
        void OnIdle(MAGELIGHT_API::ViewId, const char* a_argument, void*)
        {
            std::scoped_lock lock(g_lock);
            if ((a_argument ? a_argument : "") == g_last) {
                g_ours = false;
                if (g_last.empty()) {
                    g_gate.OnIdle();
                } else {
                    g_gate.Reset();
                }
                g_view.Hide();
            }
        }

        // Game thread: if the displayed subtitle card outlives SubtitleManager (e.g. a dropped HideSubtitle),
        // let it fade out gracefully.
        void OnTick()
        {
            const auto now = Clock::now();
            auto*      ui = RE::UI::GetSingleton();
            if (ui && !ui->IsShowingMenus()) {
                // ToggleMenus (`tm`) is hiding all UI: drop any active or pending subtitle card immediately so
                // it cannot reappear stale when menus are toggled back on.
                std::scoped_lock lock(g_lock);
                g_gate.Reset();
                if (g_ours) {
                    g_ours = false;
                    g_last.clear();
                    g_card.OnHidden();
                    g_view.Hide();
                }
                g_lastFrame = now;
                g_hasFrame = true;
                return;
            }
            if (!ui || ui->GameIsPaused()) {
                g_lastFrame = now;
                g_hasFrame = true;
                return;
            }
            const double dt = g_hasFrame ? std::chrono::duration<double>(now - g_lastFrame).count() : 0.0;
            g_lastFrame = now;
            g_hasFrame = true;

            const bool   live = Watch::HasLive();
            bool         expire = false;
            bool         shown = false;
            {
                std::scoped_lock lock(g_lock);
                shown = g_ours;
                expire = g_ours && g_card.Step(live, dt);
            }
            if (shown && !expire) {
                const double     bar = ActiveLetterbox();
                std::scoped_lock lock(g_lock);
                if (g_ours) {
                    SyncLetterboxLocked(bar, false);
                }
            }
            if (expire) {
                SKSE::log::debug("[subtitles] fading orphaned subtitle card");
                Let(true);
            }
        }

        class CardTicker final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { OnTick(); }
        };

        CardTicker g_cardTicker;

        Core::MovieTap g_tap{ "subtitles",
            { { "ShowSubtitle", Show }, { "HideSubtitle", Hide }, { "SetSubtitlesEnabled", SetEnabled } } };

        class SubtitlesSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "subtitles"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Subtitles" } }; }

            bool Enable(const Core::Json&) override
            {
                if (!g_view.Create()) {
                    return false;
                }
                if (!g_listening) {
                    g_view.Listen("idle", OnIdle);
                    g_listening = true;
                }
                if (!g_tap.Install()) {
                    return false;
                }
                g_hasFrame = false;
                Watch::Use();
                Core::Frame::Use(g_cardTicker);
                return true;
            }

            // A line the page has up goes at once; the game draws the next one.
            void Disable() override
            {
                Core::Frame::Unuse(g_cardTicker);
                Watch::Unuse();
                g_hasFrame = false;
                g_tap.Remove();
                std::scoped_lock lock(g_lock);
                g_ours = false;
                g_last.clear();
                g_gate.Reset();
                g_card.OnHidden();
                g_view.Hide();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<SubtitlesSurface>();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type != SKSE::MessagingInterface::kPreLoadGame && a_type != SKSE::MessagingInterface::kNewGame) {
            return;
        }
        Watch::Reset();
        g_hasFrame = false;
        std::scoped_lock lock(g_lock);
        g_ours = false;
        g_last.clear();
        g_sentLetterbox = 0.0;
        g_gate.Reset();
        g_card.OnHidden();
        g_view.Hide();
    }
}
