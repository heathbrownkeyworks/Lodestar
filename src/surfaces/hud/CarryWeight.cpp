#include "surfaces/hud/CarryWeight.h"

#include <chrono>
#include <cmath>
#include <mutex>
#include <optional>

#include "core/Frame.h"
#include "core/Hud.h"
#include "core/Stillness.h"
#include "surfaces/hud/CarryWeightRules.h"
#include "surfaces/hud/Stage.h"

namespace Lodestar::CarryWeight
{
    namespace
    {
        constexpr int kDefaultThreshold = 75;

        std::mutex                           g_cfgLock;
        CarryWeightRules::Config             g_cfg{};
        CarryWeightRules::Watch              g_watch{};
        std::optional<CarryWeightRules::Output> g_last;

        double Now()
        {
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        CarryWeightRules::Config ReadConfig(const Core::Json& a_settings)
        {
            CarryWeightRules::Config cfg;
            if (a_settings.is_object()) {
                cfg.visibility = CarryWeightRules::ParseVisibility(a_settings.value("visibility", std::string{ "always" }));
                if (const auto it = a_settings.find("threshold"); it != a_settings.end() && it->is_number()) {
                    cfg.thresholdPct = std::clamp(static_cast<int>(std::lround(it->get<double>())), 50, 95);
                } else {
                    cfg.thresholdPct = kDefaultThreshold;
                }
            }
            return cfg;
        }

        CarryWeightRules::Reading ReadPlayer()
        {
            CarryWeightRules::Reading out;
            out.still = Stillness::Still();
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* values = player ? player->AsActorValueOwner() : nullptr;
            if (!values) {
                return out;
            }
            out.carried = values->GetActorValue(RE::ActorValue::kInventoryWeight);
            out.max = values->GetActorValue(RE::ActorValue::kCarryWeight);
            return out;
        }

        void Update()
        {
            CarryWeightRules::Config cfg;
            {
                const std::scoped_lock lock{ g_cfgLock };
                cfg = g_cfg;
            }
            auto out = CarryWeightRules::Evaluate(g_watch, ReadPlayer(), cfg, Now());
            if (!HudStage::InPlay() || !CarryWeightRules::Shown(Core::Hud::Mode())) {
                out.reset();
            }
            if (out == g_last) {
                return;
            }
            g_last = out;
            if (!out) {
                HudStage::Set(HudStage::Part::kCarryWeight, {});
            } else {
                HudStage::Set(HudStage::Part::kCarryWeight, CarryWeightRules::Format(*out));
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
            const auto next = ReadConfig(a_settings);
            const std::scoped_lock lock{ g_cfgLock };
            g_cfg = next;
        }

        class CarryWeightSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "carryweight"; }

            Core::Json Defaults() const override
            {
                return {
                    { "visibility", "always" },
                    { "threshold", kDefaultThreshold },
                };
            }

            Core::Json Panel() const override
            {
                using Core::Json;
                return {
                    { "title", "Carry weight" },
                    { "fields", Json::array({
                        Json{
                            { "key", "visibility" },
                            { "label", "Show" },
                            { "choices", Json::array({
                                { { "value", "always" }, { "label", "Always" } },
                                { { "value", "near" }, { "label", "Near full" } },
                                { { "value", "change" }, { "label", "On change" } },
                            }) },
                        },
                        Json{
                            { "key", "threshold" },
                            { "label", "Warning threshold" },
                            { "min", 50 },
                            { "max", 95 },
                            { "step", 5 },
                            { "unit", "%" },
                        },
                    }) },
                };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (!HudStage::Join(HudStage::Part::kCarryWeight)) {
                    return false;
                }
                ApplySettings(a_settings);
                g_watch = {};
                g_last.reset();
                Core::Frame::Use(g_clock);
                Stillness::Use();
                return true;
            }

            void Disable() override
            {
                Stillness::Unuse();
                Core::Frame::Unuse(g_clock);
                g_watch = {};
                g_last.reset();
                HudStage::Leave(HudStage::Part::kCarryWeight);
            }

            void Configure(const Core::Json& a_settings) override
            {
                ApplySettings(a_settings);
                g_last.reset();
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<CarryWeightSurface>();
    }

    void Reset()
    {
        g_watch = {};
        g_last.reset();
        HudStage::Set(HudStage::Part::kCarryWeight, {});
    }
}
