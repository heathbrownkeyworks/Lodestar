#include "surfaces/hud/Oxygen.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <optional>

#include "core/Frame.h"
#include "core/Hud.h"
#include "surfaces/hud/OxygenRules.h"
#include "surfaces/hud/Stage.h"

namespace Lodestar::Oxygen
{
    namespace
    {
        std::atomic_bool                   g_showWaterbreathing = false;
        OxygenRules::Watch                 g_watch;  // game thread
        std::optional<OxygenRules::Output> g_last;   // game thread

        double Now()
        {
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        double BaseBreathSetting()
        {
            static const double cached = [] {
                if (auto* gmst = RE::GameSettingCollection::GetSingleton()) {
                    if (const auto* base = gmst->GetSetting("fActorSwimBreathBase")) {
                        const double val = static_cast<double>(base->GetFloat());
                        if (std::isfinite(val) && val > 1.0) {
                            return val;
                        }
                    }
                }
                return OxygenRules::kDefaultMax;
            }();
            return cached;
        }

        OxygenRules::Reading ReadPlayer()
        {
            OxygenRules::Reading out;
            out.gmstMax = BaseBreathSetting();
            out.left = out.gmstMax;

            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || player->IsDead()) {
                return out;
            }
            const auto& runtime = player->GetActorRuntimeData();
            out.underwater = runtime.boolFlags.any(RE::Actor::BOOL_FLAGS::kUnderwater);
            if (auto* av = player->AsActorValueOwner()) {
                out.waterbreathing = av->GetActorValue(RE::ActorValue::kWaterBreathing) > 0.0f;
            }
            if (const auto* process = runtime.currentProcess; process && process->high) {
                out.left = static_cast<double>(process->high->breathTimer);
            }
            return out;
        }

        void Update()
        {
            auto out = OxygenRules::Evaluate(g_watch, ReadPlayer(), Now(), g_showWaterbreathing.load(std::memory_order_relaxed));
            if (!HudStage::InPlay() || !OxygenRules::Shown(Core::Hud::Mode())) {
                out.reset();
            }
            if (out == g_last) {
                return;
            }
            g_last = out;
            if (!out) {
                HudStage::Set(HudStage::Part::kOxygen, {});
            } else {
                HudStage::Set(HudStage::Part::kOxygen, OxygenRules::Format(*out));
            }
        }

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        Clock g_clock;

        void ApplySettings(const Core::Json& a_settings)
        {
            g_showWaterbreathing = a_settings.value("waterbreathing", false);
        }

        class OxygenSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "oxygen"; }
            Core::Json       Defaults() const override { return { { "waterbreathing", false } }; }
            Core::Json       Panel() const override
            {
                return { { "title", "Oxygen meter" },
                    { "fields", Core::Json::array({ { { "key", "waterbreathing" }, { "label", "Show while waterbreathing" } } }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (!HudStage::Join(HudStage::Part::kOxygen)) {
                    return false;
                }
                ApplySettings(a_settings);
                g_watch = {};
                g_last.reset();
                Core::Frame::Use(g_clock);
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_clock);
                g_watch = {};
                g_last.reset();
                HudStage::Leave(HudStage::Part::kOxygen);
            }

            void Configure(const Core::Json& a_settings) override { ApplySettings(a_settings); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<OxygenSurface>();
    }

    void Reset()
    {
        g_watch = {};
        g_last.reset();
        HudStage::Set(HudStage::Part::kOxygen, {});
    }
}
