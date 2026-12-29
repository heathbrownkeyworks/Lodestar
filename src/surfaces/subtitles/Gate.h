#pragma once

#include <string>
#include <string_view>

namespace Lodestar::Subtitles
{
    // Pure state machine for HUDMenu's ShowSubtitle / HideSubtitle / SetSubtitlesEnabled interplay.
    //
    // Skyrim's HUDMenu.swf stores incoming ShowSubtitle text in SubtitleText.htmlText even while
    // SubtitleText.enabled is false (e.g. while DialogueMenu is open), and SetSubtitlesEnabled(true)
    // immediately sets SubtitleText._visible = true whenever htmlText != " ". If the player exits
    // dialogue before the speaker finishes (so HideSubtitle has not arrived yet), forwarding either
    // call to the vanilla movie flashes vanilla subtitle text instead of Lodestar's card.
    //
    // Keeping the active line here while subtitles are disabled lets Lodestar suppress the vanilla
    // movie on both ShowSubtitle and SetSubtitlesEnabled(true), then reveal the still-active line
    // on Lodestar's own subtitles view the moment subtitles are re-enabled.
    class Gate
    {
    public:
        enum class Action
        {
            kPassToVanilla,  // view not ready: let the HUD movie handle the call itself
            kSuppressOnly,   // take the call so vanilla stays clear; do not show the view yet
            kShow,           // take the call, clear vanilla, and show text on Lodestar's view
            kHide,           // fade out or hide any visible Lodestar card
        };

        struct Decision
        {
            Action      action = Action::kPassToVanilla;
            std::string text;  // populated when action == Action::kShow
        };

        // ShowSubtitle(text). a_enabled is the HUD movie's SubtitleText.enabled switch.
        [[nodiscard]] Decision OnShow(std::string_view a_text, bool a_enabled, bool a_ready, bool a_menusShowing)
        {
            if (!a_ready) {
                return { Action::kPassToVanilla, {} };
            }
            if (!a_menusShowing) {
                m_pending.clear();
                m_shown = false;
                return { Action::kHide, {} };
            }
            if (!a_text.empty() && a_text != " ") {
                m_pending.assign(a_text);
            } else {
                m_pending.clear();
            }
            if (!a_enabled) {
                m_shown = false;
                return { Action::kSuppressOnly, {} };
            }
            m_shown = true;
            return { Action::kShow, std::string{ a_text } };
        }

        // HideSubtitle(): clears the pending line and marks no card shown.
        void OnHide()
        {
            m_pending.clear();
            m_shown = false;
        }

        // SetSubtitlesEnabled(a_enable).
        // Disabling fades out any visible Lodestar card while preserving m_pending until HideSubtitle.
        // Enabling suppresses vanilla SubtitleText (so stale htmlText never flashes) and replays
        // m_pending on Lodestar's view if a line is still active and not already displayed.
        [[nodiscard]] Decision OnSetEnabled(bool a_enable, bool a_ready, bool a_menusShowing)
        {
            if (!a_enable) {
                m_shown = false;
                return { Action::kHide, {} };
            }
            if (!a_ready) {
                return { Action::kPassToVanilla, {} };
            }
            if (!a_menusShowing) {
                m_pending.clear();
                m_shown = false;
                return { Action::kHide, {} };
            }
            if (!m_shown && !m_pending.empty()) {
                m_shown = true;
                return { Action::kShow, m_pending };
            }
            return { Action::kSuppressOnly, {} };
        }

        // Orphan card expired, `tm` hid menus, or surface reset/disabled: drop any pending line too.
        void Reset()
        {
            m_pending.clear();
            m_shown = false;
        }

        // Page reported 'idle' after fading out. Preserves m_pending when hiding due to SetSubtitlesEnabled(false).
        void OnIdle()
        {
            m_shown = false;
        }

        [[nodiscard]] const std::string& Pending() const noexcept { return m_pending; }
        [[nodiscard]] bool               Shown() const noexcept { return m_shown; }

    private:
        std::string m_pending;
        bool        m_shown = false;
    };
}
