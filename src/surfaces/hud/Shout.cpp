#include "surfaces/hud/Shout.h"

#include <atomic>
#include <chrono>
#include <optional>

#include "core/Frame.h"
#include "core/Hud.h"
#include "surfaces/hud/ShoutRules.h"
#include "surfaces/hud/Stage.h"

namespace Lodestar::Shout
{
    namespace
    {
        std::atomic_bool                  g_on = false;
        ShoutRules::Watch                 g_watch;  // game thread
        std::optional<ShoutRules::Output> g_last;   // game thread
        std::atomic_bool                  g_pressed = false;  // the player pressed Shout since the last frame

        double Now()
        {
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        // The seconds until the player can shout again: the voice recovery time their process keeps (what the
        // game's own shout meter is drawn from). 0 without a process.
        double VoiceLeft()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* process = player ? player->GetActorRuntimeData().currentProcess : nullptr;
            return process ? process->GetVoiceRecoveryTime() : 0.0;
        }

        // Hears every key and pad button, and keeps a press of the one mapped to Shout. The frame counts it
        // only while the voice is not back (ShoutRules::Step): then the game flashes its meter instead of
        // shouting. Input thread.
        class ShoutKey final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                const auto* map = RE::ControlMap::GetSingleton();
                const auto* events = RE::UserEvents::GetSingleton();
                auto*       ui = RE::UI::GetSingleton();
                if (!map || !events || !ui || ui->GameIsPaused() || !HudStage::InPlay()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                for (const auto* event = a_events ? *a_events : nullptr; event; event = event->next) {
                    const auto* button = event->AsButtonEvent();
                    if (button && button->IsDown()) {
                        const auto code = button->GetIDCode();
                        const auto mapped = map->GetMappedKey(events->shout, button->GetDevice());
                        if (mapped != RE::ControlMap::kInvalid && code == mapped) {
                            g_pressed = true;
                        }
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        ShoutKey g_shoutKey;

        // Game thread, once a frame. The watch runs whether or not the gauge shows, so a wait that ends in a
        // HUD mode without it still begins and ends where it should.
        void Update()
        {
            auto out = ShoutRules::Evaluate(g_watch, VoiceLeft(), Now(), g_pressed.exchange(false));
            if (!HudStage::InPlay() || !ShoutRules::Shown(Core::Hud::Mode())) {
                out.reset();
            }
            if (out == g_last) {
                return;
            }
            g_last = out;
            if (!out) {
                HudStage::Set(HudStage::Part::kShout, {});
            } else {
                HudStage::Set(HudStage::Part::kShout, ShoutRules::Format(*out));
            }
        }

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        Clock g_clock;

        class ShoutSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "shout"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Shout cooldown" }, { "fields", Core::Json::array() } }; }

            bool Enable(const Core::Json&) override
            {
                if (!HudStage::Join(HudStage::Part::kShout)) {
                    return false;
                }
                g_watch = {};
                g_last.reset();
                g_pressed = false;
                if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
                    input->AddEventSink(&g_shoutKey);
                }
                Core::Frame::Use(g_clock);
                g_on = true;
                return true;
            }

            void Disable() override
            {
                g_on = false;
                Core::Frame::Unuse(g_clock);
                if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
                    input->RemoveEventSink(&g_shoutKey);
                }
                g_watch = {};
                g_last.reset();
                g_pressed = false;
                HudStage::Leave(HudStage::Part::kShout);
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<ShoutSurface>();
    }

    bool On()
    {
        return g_on;
    }

    void Reset()
    {
        g_watch = {};
        g_last.reset();
        g_pressed = false;
        HudStage::Set(HudStage::Part::kShout, {});
    }
}
