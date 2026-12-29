#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Watches Skyrim's SubtitleManager for lingering subtitles whose speakers have finished talking without
// the engine firing SubtitleManager::HideSubtitle (a known engine bug, especially on combat barks and
// interrupted lines). Shared by the Subtitles surface (bottom-center card) and the Followers surface
// (golden talking glow) so both stay in sync and gracefully fade out together.
//
// The pure-logic Tracker and CardWatch have no game headers so LodestarTests builds them directly;
// the game-thread reader lives in Watch.cpp.
namespace Lodestar::Subtitles::Watch
{
    // Cap per-frame delta so a hitch, load screen, or alt-tab never expires a live line in one step.
    inline constexpr double kLongestFrame = 0.25;

    // Unpaused silence after a speaker's voice audio stops (or after a speaker dies/unloads with no audio
    // playing) before a still-present SubtitleManager entry counts as lingering.
    inline constexpr double kPostAudioGrace = 1.25;

    // Fallback reading-time window for an actor whose voice sound handle was never observed playing
    // (e.g. unvoiced line without Fuz Ro D-oh, or out of audio range).
    inline constexpr double kActorBase = 3.5;
    inline constexpr double kActorPerChar = 0.065;
    inline constexpr double kActorMinFallback = 4.5;
    inline constexpr double kActorMaxFallback = 14.0;

    // Generous fallback for non-actor speakers (Daedric TalkingActivators, etc.) that have no Actor audio handle.
    inline constexpr double kNonActorBase = 8.0;
    inline constexpr double kNonActorPerChar = 0.12;
    inline constexpr double kNonActorMinFallback = 10.0;
    inline constexpr double kNonActorMaxFallback = 25.0;

    // Unpaused grace before an orphan HUD subtitle card fades after SubtitleManager has emptied.
    inline constexpr double kOrphanAfterLiveGrace = 0.75;

    // Minimum interval between consecutive KillSubtitles() calls if something prevents clearing.
    inline constexpr double kKillCooldown = 0.5;

    // Count visible characters of a subtitle line, ignoring Flash HTML tags (<font ...>, </font>, etc.).
    [[nodiscard]] inline std::size_t VisibleChars(std::string_view a_text)
    {
        std::size_t count = 0;
        bool        inTag = false;
        for (char c : a_text) {
            if (c == '<') {
                inTag = true;
            } else if (c == '>') {
                inTag = false;
            } else if (!inTag) {
                ++count;
            }
        }
        return count;
    }

    [[nodiscard]] inline double ReadingTime(std::string_view a_text, bool a_isActor = true)
    {
        const double chars = static_cast<double>(VisibleChars(a_text));
        if (a_isActor) {
            return std::clamp(kActorBase + kActorPerChar * chars, kActorMinFallback, kActorMaxFallback);
        }
        return std::clamp(kNonActorBase + kNonActorPerChar * chars, kNonActorMinFallback, kNonActorMaxFallback);
    }

    struct Sample
    {
        std::uint32_t speaker = 0;       // ObjectRefHandle::native_handle()
        std::string   text;              // SubtitleInfo::subtitle
        bool          isActor = false;   // speaker resolves to a RE::Actor
        bool          inDialogue = false;  // DialogueMenu is open and this speaker is the conversation partner
        bool          gone = false;      // ref missing, disabled, deleted, or actor !Is3DLoaded()
        bool          dead = false;      // actor is dead or dying
        bool          playing = false;   // actor HighProcessData::soundHandles[0].IsPlaying()
    };

    struct StepResult
    {
        std::vector<std::uint32_t> activeSpeakers;  // non-expired speaker handles (non-zero)
        bool                       hasActive = false;  // any non-expired entry in SubtitleManager
        bool                       killAll = false;    // entries exist and every one is expired
    };

    class Tracker
    {
    public:
        // Note a fresh ShowSubtitle call so re-speaking the exact same line resets its timers.
        void NoteShown(std::string_view a_text)
        {
            for (Entry& entry : m_entries) {
                if (a_text.empty() || entry.text.empty() || a_text.find(entry.text) != std::string_view::npos) {
                    entry.visibleSec = 0.0;
                    entry.silentSec = 0.0;
                    entry.goneSec = 0.0;
                    entry.sawPlaying = false;
                    entry.expired = false;
                }
            }
        }

        void Reset()
        {
            m_entries.clear();
            m_killCooldown = 0.0;
        }

        // Advance one unpaused frame of a_dt seconds over the current SubtitleManager entries.
        [[nodiscard]] StepResult Step(std::span<const Sample> a_samples, double a_dt)
        {
            const double dt = (std::isfinite(a_dt) && a_dt > 0.0) ? (std::min)(a_dt, kLongestFrame) : 0.0;
            if (m_killCooldown > 0.0) {
                m_killCooldown = (std::max)(0.0, m_killCooldown - dt);
            }

            if (a_samples.empty()) {
                m_entries.clear();
                return {};
            }

            std::vector<Entry> next;
            next.reserve(a_samples.size());

            StepResult result;
            bool       allExpired = true;

            for (const Sample& sample : a_samples) {
                Entry entry = TakeOrNew(sample.speaker, sample.text);

                if (sample.inDialogue) {
                    entry.silentSec = 0.0;
                    entry.goneSec = 0.0;
                    entry.expired = false;
                } else if (sample.playing) {
                    entry.sawPlaying = true;
                    entry.visibleSec += dt;
                    entry.silentSec = 0.0;
                    entry.goneSec = 0.0;
                    entry.expired = false;
                } else if (!entry.expired) {
                    entry.visibleSec += dt;
                    entry.silentSec += dt;

                    const bool speakerDone = sample.gone || (sample.isActor && sample.dead);
                    if (speakerDone) {
                        entry.goneSec += dt;
                    } else {
                        entry.goneSec = 0.0;
                    }

                    if (entry.sawPlaying && entry.silentSec >= kPostAudioGrace) {
                        entry.expired = true;
                    } else if (speakerDone && entry.goneSec >= kPostAudioGrace) {
                        entry.expired = true;
                    } else if (entry.silentSec >= ReadingTime(sample.text, sample.isActor)) {
                        entry.expired = true;
                    }
                }

                if (!entry.expired) {
                    allExpired = false;
                    result.hasActive = true;
                    if (sample.speaker != 0 &&
                        std::ranges::find(result.activeSpeakers, sample.speaker) == result.activeSpeakers.end()) {
                        result.activeSpeakers.push_back(sample.speaker);
                    }
                }

                next.push_back(std::move(entry));
            }

            m_entries = std::move(next);

            if (allExpired && m_killCooldown <= 0.0) {
                result.killAll = true;
                m_killCooldown = kKillCooldown;
            }
            return result;
        }

    private:
        struct Entry
        {
            std::uint32_t speaker = 0;
            std::string   text;
            double        visibleSec = 0.0;
            double        silentSec = 0.0;
            double        goneSec = 0.0;
            bool          sawPlaying = false;
            bool          expired = false;
        };

        Entry TakeOrNew(std::uint32_t a_speaker, const std::string& a_text)
        {
            for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
                if (it->speaker == a_speaker && it->text == a_text) {
                    Entry found = std::move(*it);
                    m_entries.erase(it);
                    return found;
                }
            }
            return Entry{ a_speaker, a_text };
        }

        std::vector<Entry> m_entries;
        double             m_killCooldown = 0.0;
    };

    // Guards the bottom-center subtitle card if HUDMenu::HideSubtitle() is ever dropped or bypassed
    // (for instance when SubtitleManager empties without reaching the HUD movie, or a mod invokes
    // ShowSubtitle directly without a matching HideSubtitle).
    class CardWatch
    {
    public:
        void OnShown(std::string_view a_text)
        {
            m_shown = true;
            m_sawLive = false;
            m_emptySec = 0.0;
            m_limitSec = ReadingTime(a_text, true);
        }

        void OnHidden()
        {
            m_shown = false;
            m_sawLive = false;
            m_emptySec = 0.0;
            m_limitSec = 0.0;
        }

        // Advance one unpaused frame; returns true when the displayed card should gracefully fade out.
        [[nodiscard]] bool Step(bool a_hasLiveSubtitle, double a_dt)
        {
            if (!m_shown) {
                return false;
            }
            const double dt = (std::isfinite(a_dt) && a_dt > 0.0) ? (std::min)(a_dt, kLongestFrame) : 0.0;
            if (a_hasLiveSubtitle) {
                m_sawLive = true;
                m_emptySec = 0.0;
                return false;
            }
            m_emptySec += dt;
            const double limit = m_sawLive ? kOrphanAfterLiveGrace : m_limitSec;
            if (m_emptySec >= limit) {
                OnHidden();
                return true;
            }
            return false;
        }

    private:
        bool   m_shown = false;
        bool   m_sawLive = false;
        double m_emptySec = 0.0;
        double m_limitSec = 0.0;
    };

    // Game side (Watch.cpp). Reference-counted on the game thread, like Stillness.
    void Use();
    void Unuse();
    void Reset();

    // Thread-safe notification from Subtitles::Show so repeating an identical line resets its timers.
    void NoteShown(std::string_view a_text);

    // Non-expired speaker native handles currently in SubtitleManager. Game thread.
    [[nodiscard]] std::vector<std::uint32_t> ActiveSpeakers();

    // Whether SubtitleManager currently has at least one non-expired subtitle entry. Game thread.
    [[nodiscard]] bool HasLive();
}
