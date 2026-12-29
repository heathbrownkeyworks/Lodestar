#include "core/Frame.h"

#include "core/Hud.h"

namespace Lodestar::Core::Frame
{
    namespace
    {
        struct Delayed
        {
            std::chrono::steady_clock::time_point at;
            std::function<void()>                 fn;
        };

        std::vector<Tick*>   g_ticks;              // game thread
        int                  g_inFrame = 0;        // game thread: re-entrancy depth while iterating g_ticks
        bool                 g_ticksDirty = false; // game thread: true if Unuse tombstoned a slot mid-frame
        std::mutex           g_delayLock;
        std::vector<Delayed> g_delayed;
        bool                 g_sinkActive = false;  // game thread

        void SyncSink();

        // The game polls its input once a frame, on the game thread, and tells its sinks even when no key
        // moved.
        class Clock final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const*, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                Hud::BeginFrame();
                {
                    struct FrameScope
                    {
                        FrameScope() { ++g_inFrame; }
                        ~FrameScope()
                        {
                            if (--g_inFrame == 0 && g_ticksDirty) {
                                std::erase(g_ticks, nullptr);
                                g_ticksDirty = false;
                            }
                        }
                    } scope;

                    // Index up to initial size so ticks added via Use() mid-frame run starting next frame,
                    // and tombstoning via Unuse() mid-frame never shifts indices or skips later ticks.
                    const std::size_t count = g_ticks.size();
                    for (std::size_t i = 0; i < count; ++i) {
                        if (Tick* tick = g_ticks[i]) {
                            tick->OnFrame();
                        }
                    }
                }
                std::vector<std::function<void()>> due;
                {
                    const std::scoped_lock lock{ g_delayLock };
                    if (!g_delayed.empty()) {
                        const auto now = std::chrono::steady_clock::now();
                        for (auto it = g_delayed.begin(); it != g_delayed.end();) {
                            if (it->at <= now) {
                                due.push_back(std::move(it->fn));
                                it = g_delayed.erase(it);
                            } else {
                                ++it;
                            }
                        }
                    }
                }
                for (auto& fn : due) {
                    if (fn) {
                        fn();
                    }
                }
                SyncSink();
                Hud::EndFrame();
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        Clock g_clock;

        void SyncSink()
        {
            bool need = !g_ticks.empty();
            if (!need) {
                const std::scoped_lock lock{ g_delayLock };
                need = !g_delayed.empty();
            }
            if (need == g_sinkActive) {
                return;
            }
            if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
                if (need) {
                    input->AddEventSink(&g_clock);
                } else {
                    input->RemoveEventSink(&g_clock);
                }
                g_sinkActive = need;
            }
        }
    }

    void Use(Tick& a_tick)
    {
        if (std::ranges::find(g_ticks, &a_tick) != g_ticks.end()) {
            return;
        }
        g_ticks.push_back(&a_tick);
        SyncSink();
    }

    void Unuse(Tick& a_tick)
    {
        if (g_inFrame > 0) {
            for (Tick*& tick : g_ticks) {
                if (tick == &a_tick) {
                    tick = nullptr;
                    g_ticksDirty = true;
                }
            }
            return;
        }
        if (std::erase(g_ticks, &a_tick)) {
            SyncSink();
        }
    }

    void After(std::chrono::milliseconds a_delay, std::function<void()> a_fn)
    {
        if (!a_fn) {
            return;
        }
        {
            const std::scoped_lock lock{ g_delayLock };
            g_delayed.push_back({ std::chrono::steady_clock::now() + a_delay, std::move(a_fn) });
        }
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([] { SyncSink(); });
        }
    }
}
