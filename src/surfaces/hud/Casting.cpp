#include "surfaces/hud/Casting.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <optional>

#include "core/Frame.h"
#include "core/Hud.h"
#include "surfaces/hud/CastingRules.h"
#include "surfaces/hud/Stage.h"

namespace Lodestar::Casting
{
    namespace
    {
        std::atomic_bool g_spells = true;
        std::atomic_bool g_shouts = true;
        std::atomic_bool g_bows = true;

        std::atomic_bool   g_shoutHeld = false;
        std::atomic<float> g_shoutHeldSec = 0.0f;

        CastingRules::Watch                 g_watch;  // game thread
        std::optional<CastingRules::Output> g_last;   // game thread
        bool                                g_paused = false;
        double                              g_pauseAt = 0.0;

        double Now()
        {
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        double FloatGmst(const char* a_name, double a_fallback)
        {
            if (auto* gmst = RE::GameSettingCollection::GetSingleton()) {
                if (const auto* s = gmst->GetSetting(a_name)) {
                    const double v = static_cast<double>(s->GetFloat());
                    if (std::isfinite(v) && v > 0.0) {
                        return v;
                    }
                }
            }
            return a_fallback;
        }

        // Tracks live hold duration of the player's mapped Shout key/button (input thread).
        class ShoutHoldSink final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                const auto* map = RE::ControlMap::GetSingleton();
                const auto* events = RE::UserEvents::GetSingleton();
                auto*       ui = RE::UI::GetSingleton();
                if (!map || !events || !ui || ui->GameIsPaused() || !HudStage::InPlay()) {
                    g_shoutHeld.store(false, std::memory_order_relaxed);
                    g_shoutHeldSec.store(0.0f, std::memory_order_relaxed);
                    return RE::BSEventNotifyControl::kContinue;
                }
                for (const auto* event = a_events ? *a_events : nullptr; event; event = event->next) {
                    const auto* button = event->AsButtonEvent();
                    if (!button) {
                        continue;
                    }
                    const auto code = button->GetIDCode();
                    const auto mapped = map->GetMappedKey(events->shout, button->GetDevice());
                    if (mapped == RE::ControlMap::kInvalid || code != mapped) {
                        continue;
                    }
                    if (button->IsUp()) {
                        g_shoutHeld.store(false, std::memory_order_relaxed);
                        g_shoutHeldSec.store(0.0f, std::memory_order_relaxed);
                    } else if (button->IsPressed()) {
                        g_shoutHeld.store(true, std::memory_order_relaxed);
                        g_shoutHeldSec.store(button->HeldDuration(), std::memory_order_relaxed);
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        ShoutHoldSink g_shoutSink;

        CastingRules::SpellInput ReadCaster(RE::PlayerCharacter& a_player, RE::MagicSystem::CastingSource a_source, bool a_dual)
        {
            CastingRules::SpellInput out;
            auto*                    caster = a_player.GetMagicCaster(a_source);
            if (!caster || !caster->currentSpell) {
                return out;
            }
            auto*      spell = caster->currentSpell;
            const auto state = caster->state.get();

            const bool isConcentration = spell->GetCastingType() == RE::MagicSystem::CastingType::kConcentration;
            const bool charging = state == RE::MagicCaster::State::kCharging ||
                                  (state == RE::MagicCaster::State::kUnk02 && caster->castingTimer > 0.0f);
            const bool ready = state == RE::MagicCaster::State::kReady;
            const bool channeling = state == RE::MagicCaster::State::kCasting && isConcentration;

            if (!charging && !ready && !channeling) {
                return out;
            }

            const char* rawName = spell->GetName();
            if (!rawName || rawName[0] == '\0') {
                return out;
            }

            int resistAv = -1;
            int schoolAv = static_cast<int>(spell->GetAssociatedSkill());
            if (const auto* costliest = spell->GetCostliestEffectItem(); costliest && costliest->baseEffect) {
                resistAv = static_cast<int>(costliest->baseEffect->data.resistVariable);
                if (const auto effSchool = static_cast<int>(costliest->baseEffect->data.associatedSkill); effSchool > 0) {
                    schoolAv = effSchool;
                }
            }
            const bool isScroll = spell->GetFormType() == RE::FormType::Scroll;
            const bool isStaff = spell->GetSpellType() == RE::MagicSystem::SpellType::kStaffEnchantment;
            const auto visual = CastingRules::SpellVisual(resistAv, schoolAv, isScroll, isStaff);

            out.active = true;
            out.charging = charging;
            out.ready = ready;
            out.channeling = channeling;
            out.dual = a_dual || caster->GetIsDualCasting();
            out.remaining = static_cast<double>(caster->castingTimer);
            out.chargeTime = static_cast<double>(spell->GetChargeTime());
            out.name = rawName;
            out.icon = std::string{ visual.icon };
            out.tone = std::string{ visual.tone };
            return out;
        }

        CastingRules::ShoutInput ReadShout(RE::PlayerCharacter& a_player)
        {
            CastingRules::ShoutInput out;
            if (!g_shoutHeld.load(std::memory_order_relaxed)) {
                return out;
            }
            const auto& runtime = a_player.GetActorRuntimeData();
            auto*       process = runtime.currentProcess;
            if (process && process->GetVoiceRecoveryTime() > 0.0f) {
                return out;
            }
            const auto* selected = runtime.selectedPower;
            const auto* shout = selected ? selected->As<RE::TESShout>() : nullptr;
            if (!shout) {
                return out;
            }
            const char* name = shout->GetFullName();
            if (!name || name[0] == '\0') {
                return out;
            }

            int known = 0;
            for (int i = 0; i < 3; ++i) {
                const auto* word = shout->variations[i].word;
                if (word && word->GetKnown()) {
                    ++known;
                    const char* wName = word->GetFullName();
                    out.words[static_cast<std::size_t>(i)] = (wName && wName[0] != '\0') ? wName : "";
                } else {
                    break;
                }
            }
            if (known <= 0) {
                return out;
            }

            out.active = true;
            out.held = static_cast<double>(g_shoutHeldSec.load(std::memory_order_relaxed));
            out.time1 = FloatGmst("fShoutTime1", 0.2);
            out.time2 = FloatGmst("fShoutTime2", 0.9);
            out.knownWords = known;
            out.name = name;
            return out;
        }

        CastingRules::BowInput ReadBow(RE::PlayerCharacter& a_player)
        {
            CastingRules::BowInput out;
            const auto*            state = a_player.AsActorState();
            if (!state) {
                return out;
            }
            const auto attack = state->GetAttackState();
            const bool drawing = attack == RE::ATTACK_STATE_ENUM::kBowDraw || attack == RE::ATTACK_STATE_ENUM::kBowAttached;
            const bool full = attack == RE::ATTACK_STATE_ENUM::kBowDrawn;
            if (!drawing && !full) {
                return out;
            }
            const auto* equipped = a_player.GetEquippedObject(false);
            const auto* weapon = equipped ? equipped->As<RE::TESObjectWEAP>() : nullptr;
            if (!weapon || !weapon->IsBow()) {
                return out;
            }

            // Vanilla Skyrim bow draw duration scales inversely with weapon speed and Quick Shot bow speed bonus.
            const double weapSpeed = weapon->GetSpeed() > 0.05f ? static_cast<double>(weapon->GetSpeed()) : 0.75;
            double       bonus = 1.0;
            if (auto* av = a_player.AsActorValueOwner()) {
                const double bowBonus = static_cast<double>(av->GetActorValue(RE::ActorValue::kBowSpeedBonus));
                if (bowBonus > 0.0) {
                    bonus = 1.0 + bowBonus;
                }
            }
            const double drawBase = FloatGmst("fBowDrawTime", 1.0);
            out.drawing = drawing;
            out.full = full;
            out.estDrawTime = std::clamp(drawBase / (weapSpeed * bonus), 0.35, 3.5);
            const char* name = weapon->GetName();
            out.name = (name && name[0] != '\0') ? name : "Bow";
            return out;
        }

        void Update()
        {
            const double                        now = Now();
            const bool                          inPlay = HudStage::InPlay();
            std::optional<CastingRules::Output> out;
            if (!inPlay) {
                if (!g_paused) {
                    g_paused = true;
                    g_pauseAt = now;
                }
                g_shoutHeld.store(false, std::memory_order_relaxed);
                g_shoutHeldSec.store(0.0f, std::memory_order_relaxed);
            } else {
                if (g_paused) {
                    g_paused = false;
                    const double paused = (std::max)(0.0, now - g_pauseAt);
                    if (g_watch.bowDrawing) {
                        g_watch.bowStart += paused;
                        g_watch.at += paused;
                    }
                }
                if (CastingRules::Shown(Core::Hud::Mode())) {
                    if (auto* player = RE::PlayerCharacter::GetSingleton(); player && !player->IsDead()) {
                        const auto* process = player->GetActorRuntimeData().currentProcess;
                        const bool  dual = process && process->high && process->high->isDualCasting;

                        const CastingRules::Settings settings{
                            .spells = g_spells.load(std::memory_order_relaxed),
                            .shouts = g_shouts.load(std::memory_order_relaxed),
                            .bows = g_bows.load(std::memory_order_relaxed),
                        };

                        const auto left = settings.spells ? ReadCaster(*player, RE::MagicSystem::CastingSource::kLeftHand, dual) : CastingRules::SpellInput{};
                        const auto right = settings.spells ? ReadCaster(*player, RE::MagicSystem::CastingSource::kRightHand, dual) : CastingRules::SpellInput{};
                        const auto shout = settings.shouts ? ReadShout(*player) : CastingRules::ShoutInput{};
                        const auto bow = settings.bows ? ReadBow(*player) : CastingRules::BowInput{};

                        out = CastingRules::Evaluate(g_watch, left, right, shout, bow, settings, now);
                    }
                } else {
                    g_shoutHeld.store(false, std::memory_order_relaxed);
                    g_shoutHeldSec.store(0.0f, std::memory_order_relaxed);
                }
            }
            if (out == g_last) {
                return;
            }
            g_last = std::move(out);
            if (!g_last) {
                HudStage::Set(HudStage::Part::kCasting, {});
            } else {
                HudStage::Set(HudStage::Part::kCasting, CastingRules::Format(*g_last));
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
            g_spells = a_settings.value("spells", true);
            g_shouts = a_settings.value("shouts", true);
            g_bows = a_settings.value("bows", true);
        }

        class CastingSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "casting"; }
            Core::Json       Defaults() const override { return { { "spells", true }, { "shouts", true }, { "bows", true } }; }
            Core::Json       Panel() const override
            {
                using Core::Json;
                return { { "title", "Casting bar" },
                    { "fields", Json::array({
                                    { { "key", "spells" }, { "label", "Spell casting" } },
                                    { { "key", "shouts" }, { "label", "Shout charging" } },
                                    { { "key", "bows" }, { "label", "Bow draw" } },
                                }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (!HudStage::Join(HudStage::Part::kCasting)) {
                    return false;
                }
                ApplySettings(a_settings);
                g_watch = {};
                g_last.reset();
                g_paused = false;
                g_pauseAt = 0.0;
                g_shoutHeld = false;
                g_shoutHeldSec = 0.0f;
                if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
                    input->AddEventSink(&g_shoutSink);
                }
                Core::Frame::Use(g_clock);
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_clock);
                if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
                    input->RemoveEventSink(&g_shoutSink);
                }
                g_shoutHeld = false;
                g_shoutHeldSec = 0.0f;
                g_watch = {};
                g_last.reset();
                g_paused = false;
                g_pauseAt = 0.0;
                HudStage::Leave(HudStage::Part::kCasting);
            }

            void Configure(const Core::Json& a_settings) override { ApplySettings(a_settings); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<CastingSurface>();
    }

    void Reset()
    {
        g_watch = {};
        g_last.reset();
        g_paused = false;
        g_pauseAt = 0.0;
        g_shoutHeld.store(false, std::memory_order_relaxed);
        g_shoutHeldSec.store(0.0f, std::memory_order_relaxed);
        HudStage::Set(HudStage::Part::kCasting, {});
    }
}
