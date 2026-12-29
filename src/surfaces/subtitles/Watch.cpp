#include "surfaces/subtitles/Watch.h"

#include <chrono>
#include <mutex>

#include "core/Frame.h"

namespace Lodestar::Subtitles::Watch
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        int               g_users = 0;
        Tracker           g_tracker;
        Clock::time_point g_last{};
        bool              g_hasLast = false;

        std::vector<std::uint32_t> g_activeSpeakers;
        bool                       g_hasLive = false;

        // Written from HUDMenu::ProcessMessage (ShowSubtitle); consumed on the game thread.
        std::mutex               g_shownLock;
        std::vector<std::string> g_pendingShown;

        struct RawEntry
        {
            RE::ObjectRefHandle speaker;
            std::string         text;
        };

        Sample Inspect(const RawEntry& a_entry, const RE::MenuTopicManager* a_topics)
        {
            Sample sample;
            sample.speaker = a_entry.speaker.native_handle();
            sample.text = a_entry.text;
            sample.inDialogue = a_topics && a_topics->IsCurrentSpeaker(a_entry.speaker);

            const auto ref = a_entry.speaker.get();
            if (!ref) {
                sample.gone = a_entry.speaker.native_handle() != 0;
                return sample;
            }
            if (ref->IsDisabled() || ref->IsDeleted()) {
                sample.gone = true;
                return sample;
            }

            auto* actor = ref->As<RE::Actor>();
            if (!actor) {
                return sample;
            }

            sample.isActor = true;
            sample.gone = !actor->Is3DLoaded();

            const auto* state = actor->AsActorState();
            const auto  life = state ? state->GetLifeState() : RE::ACTOR_LIFE_STATE::kAlive;
            sample.dead = actor->IsDead() || life == RE::ACTOR_LIFE_STATE::kDead || life == RE::ACTOR_LIFE_STATE::kDying;

            if (const auto* proc = actor->GetActorRuntimeData().currentProcess; proc && proc->high) {
                const auto& voice = proc->high->soundHandles[0];
                sample.playing = voice.IsValid() && voice.IsPlaying();
            }
            return sample;
        }

        // Game thread, once a frame.
        void Update()
        {
            const auto now = Clock::now();

            std::vector<std::string> shown;
            {
                std::scoped_lock lock(g_shownLock);
                shown.swap(g_pendingShown);
            }
            for (const std::string& text : shown) {
                g_tracker.NoteShown(text);
            }

            auto* ui = RE::UI::GetSingleton();
            if (!ui || ui->GameIsPaused()) {
                // Freeze timers while paused so checking a menu mid-sentence never expires a subtitle.
                g_last = now;
                g_hasLast = true;
                return;
            }

            const double dt = g_hasLast ? std::chrono::duration<double>(now - g_last).count() : 0.0;
            g_last = now;
            g_hasLast = true;

            auto* subtitles = RE::SubtitleManager::GetSingleton();
            if (!subtitles) {
                g_tracker.Reset();
                g_activeSpeakers.clear();
                g_hasLive = false;
                return;
            }

            // Copy out under SubtitleManager's spinlock and release it before inspecting actors or
            // calling KillSubtitles() (which acquires the same spinlock).
            std::vector<RawEntry> raw;
            {
                RE::BSSpinLockGuard guard(subtitles->lock);
                raw.reserve(subtitles->subtitles.size());
                for (const auto& line : subtitles->subtitles) {
                    const char* text = line.subtitle.c_str();
                    raw.push_back({ line.speaker, text ? text : "" });
                }
            }

            const auto*         topics = RE::MenuTopicManager::GetSingleton();
            std::vector<Sample> samples;
            samples.reserve(raw.size());
            for (const RawEntry& entry : raw) {
                samples.push_back(Inspect(entry, topics));
            }

            const StepResult result = g_tracker.Step(samples, dt);

            g_activeSpeakers = result.activeSpeakers;
            g_hasLive = result.hasActive;

            if (result.killAll) {
                SKSE::log::debug("[subtitles] clearing {} lingering subtitle(s)", raw.size());
                subtitles->KillSubtitles();
                g_activeSpeakers.clear();
                g_hasLive = false;
            }
        }

        class Ticker final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        Ticker g_ticker;
    }

    void Use()
    {
        if (++g_users == 1) {
            g_tracker.Reset();
            g_hasLast = false;
            g_activeSpeakers.clear();
            g_hasLive = false;
            Core::Frame::Use(g_ticker);
        }
    }

    void Unuse()
    {
        if (g_users > 0 && --g_users == 0) {
            Core::Frame::Unuse(g_ticker);
            g_tracker.Reset();
            g_hasLast = false;
            g_activeSpeakers.clear();
            g_hasLive = false;
            std::scoped_lock lock(g_shownLock);
            g_pendingShown.clear();
        }
    }

    void Reset()
    {
        g_tracker.Reset();
        g_hasLast = false;
        g_activeSpeakers.clear();
        g_hasLive = false;
        std::scoped_lock lock(g_shownLock);
        g_pendingShown.clear();
    }

    void NoteShown(std::string_view a_text)
    {
        std::scoped_lock lock(g_shownLock);
        g_pendingShown.emplace_back(a_text);
    }

    std::vector<std::uint32_t> ActiveSpeakers()
    {
        return g_activeSpeakers;
    }

    bool HasLive()
    {
        return g_hasLive;
    }
}
