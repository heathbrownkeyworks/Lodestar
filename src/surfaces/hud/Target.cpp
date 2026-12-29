#include "surfaces/hud/Target.h"

#include "core/Frame.h"
#include "core/Hud.h"
#include "core/HudVeil.h"
#include "core/Tdm.h"
#include "core/TrueHud.h"
#include "surfaces/hud/Art.h"
#include "surfaces/hud/Look.h"
#include "surfaces/hud/Rules.h"
#include "surfaces/hud/Stage.h"

namespace Lodestar::Target
{
    namespace
    {
        // The game's enemy health bar with its name. The game's HUD menu drives it itself, with no function
        // of the movie to stand in for, and the headers do not lay out the object it drives it with. So the
        // bar is made clear, and the page's is drawn from the actors themselves.
        Core::HudVeil g_veil{ "target", { "EnemyHealth_mc" } };

        // How long the foe struck last keeps the bar with no further blow and no crosshair on them.
        constexpr auto kFought = std::chrono::seconds(5);

        // Whom the player struck last, and when. The game tells of a blow on whichever thread it lands.
        std::mutex                            g_lock;
        RE::ObjectRefHandle                   g_struck;
        std::chrono::steady_clock::time_point g_struckAt;

        std::uint32_t g_drawn = 0;  // the handle of whoever the bar is drawn for, for the log

        struct TargetSnap
        {
            std::uint32_t handle = 0;
            std::string   name;
            std::string   tone;
            std::string   art;
            std::uint16_t level = 0;
            bool          hasHealth = false;
            int           value = 0;
            int           max = 0;
            Core::TrueHudRules::BarVisual healthVis;
            bool          hasSpecial = false;
            int           specialVal = 0;
            int           specialMax = 0;
            Core::TrueHudRules::BarVisual specialVis;

            bool operator==(const TargetSnap&) const = default;
        };

        void AppendVisual(Core::Json& a_obj, const Core::TrueHudRules::BarVisual& a_vis)
        {
            if (a_vis.bar) {
                a_obj["color"] = Core::TrueHudRules::HexColor(*a_vis.bar);
            }
            if (a_vis.phantom) {
                a_obj["trail"] = Core::TrueHudRules::HexColor(*a_vis.phantom);
            }
            if (a_vis.background) {
                a_obj["bg"] = Core::TrueHudRules::HexColor(*a_vis.background);
            }
            if (a_vis.flash) {
                a_obj["flashColor"] = Core::TrueHudRules::HexColor(*a_vis.flash);
            }
            if (a_vis.flashSeq > 0) {
                a_obj["flash"] = a_vis.flashSeq;
                if (a_vis.flashLong) {
                    a_obj["flashLong"] = true;
                }
            }
        }

        TargetSnap g_snap;
        bool       g_hasSnap = false;

        class HitEar final : public RE::BSTEventSink<RE::TESHitEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                if (a_event && a_event->cause && a_event->target && a_event->cause->IsPlayerRef() && !a_event->target->IsPlayerRef() &&
                    a_event->target->Is(RE::FormType::ActorCharacter)) {
                    std::scoped_lock lock(g_lock);
                    g_struck = a_event->target->GetHandle();
                    g_struckAt = std::chrono::steady_clock::now();
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        HitEar g_hits;

        // Someone whose bar can be drawn: there, alive, and not the player.
        bool Drawable(RE::Actor* a_actor)
        {
            return a_actor && !a_actor->IsPlayerRef() && !a_actor->IsDead() && a_actor->Is3DLoaded();
        }

        // The actor the crosshair is on, and whether the prompt names them already: they are what it would
        // activate, or the prompt's window describes them from further off.
        // Belief, not seen running: the crosshair's pick keeps the actor it is on apart from what it would
        // activate, and at a longer reach.
        RE::NiPointer<RE::Actor> Aimed(bool& a_named)
        {
            a_named = false;
            auto* pick = RE::CrosshairPickData::GetSingleton();
            if (!pick) {
                return nullptr;
            }
            // The headers put that actor at 0x08 on SE and AE and at 0x10 on VR. This build carries VR's
            // layout of the pick, so the member is reached by its place.
            const auto& handle = REL::RelocateMember<RE::ObjectRefHandle>(pick, 0x08, 0x10);
            const auto  reference = handle.get();
            auto*       actor = reference ? reference->As<RE::Actor>() : nullptr;
            if (!Drawable(actor)) {
                return nullptr;
            }
            a_named = handle == pick->GetActiveTarget() || handle == HudLook::Described();
            return RE::NiPointer<RE::Actor>(actor);
        }

        // The foe struck last, while they still count as being fought.
        RE::NiPointer<RE::Actor> Fought(RE::PlayerCharacter& a_player)
        {
            RE::ObjectRefHandle handle;
            {
                std::scoped_lock lock(g_lock);
                if (!g_struck || std::chrono::steady_clock::now() - g_struckAt > kFought) {
                    return nullptr;
                }
                handle = g_struck;
            }
            const auto reference = handle.get();
            auto*      actor = reference ? reference->As<RE::Actor>() : nullptr;
            return Drawable(actor) && actor->IsHostileToActor(&a_player) ? RE::NiPointer<RE::Actor>(actor) : nullptr;
        }

        // Game thread, once a frame.
        void Update()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !HudStage::InPlay() || !HudRules::Shows(HudRules::Piece::kEnemy, Core::Hud::Mode())) {
                if (g_hasSnap) {
                    g_hasSnap = false;
                    g_drawn = 0;
                    Core::TrueHud::NoteTargetHandle(0);
                    HudStage::Set(HudStage::Part::kTarget, {});
                }
                return;
            }

            const auto  locked = Core::Tdm::Target();
            const auto  apiTarget = locked ? RE::NiPointer<RE::Actor>{} : Core::TrueHud::TargetOverride();
            const auto  forced = locked ? locked : apiTarget;
            bool        named = false;
            const auto  aimed = forced ? RE::NiPointer<RE::Actor>{} : Aimed(named);
            const bool  aimedIsFoe = aimed && aimed->IsHostileToActor(player);
            const auto  fought = (forced || aimedIsFoe) ? nullptr : Fought(*player);
            const auto  boss = (forced || aimedIsFoe || fought) ? RE::NiPointer<RE::Actor>{} : Core::TrueHud::BossFallback();
            const auto  who = forced ? HudRules::Who::kAimed : HudRules::Choose(!!aimed, aimedIsFoe, named, !!fought);
            RE::Actor*  actor = forced ? forced.get() : who == HudRules::Who::kAimed ? aimed.get() : who == HudRules::Who::kFought ? fought.get() : boss.get();
            const char* name = actor ? actor->GetDisplayFullName() : nullptr;
            if (!name || !*name) {
                if (g_hasSnap) {
                    g_hasSnap = false;
                    g_drawn = 0;
                    Core::TrueHud::NoteTargetHandle(0);
                    HudStage::Set(HudStage::Part::kTarget, {});
                }
                return;
            }

            // A foe is whoever would fight the player; a friend is whoever follows them. Anyone else is
            // drawn by name alone: their health is none of the player's business until it is.
            const auto  actorHandle = actor->GetHandle();
            const bool  isBoss = Core::TrueHud::IsBoss(actorHandle);
            const bool  foe = forced ? forced->IsHostileToActor(player) :
                              actor == boss.get() ? !actor->IsPlayerTeammate() :
                              (who == HudRules::Who::kFought || aimedIsFoe);
            const char* tone = foe || (isBoss && !actor->IsPlayerTeammate()) ? "foe" : actor->IsPlayerTeammate() ? "friend" : "calm";
            TargetSnap  snap;
            snap.handle = actorHandle.native_handle();
            snap.name = name;
            snap.tone = tone;
            snap.art = HudArt::Of(*actor);
            snap.level = actor->GetLevel();
            if (const auto* values = actor->AsActorValueOwner(); values && (foe || isBoss || actor->IsPlayerTeammate())) {
                const auto health = HudRules::Rounded(values->GetActorValue(RE::ActorValue::kHealth), actor->GetActorValueMax(RE::ActorValue::kHealth));
                if (health.max > 0) {
                    snap.hasHealth = true;
                    snap.value = health.value;
                    snap.max = health.max;
                }
            }
            if (snap.hasHealth && Core::TrueHud::Active()) {
                snap.healthVis = Core::TrueHud::QueryBarVisual(actorHandle, RE::ActorValue::kHealth);
                const auto special = Core::TrueHud::QuerySpecial(*actor, false, actor->IsInCombat() || foe || isBoss);
                if (special.visible) {
                    snap.hasSpecial = true;
                    snap.specialVal = special.value;
                    snap.specialMax = special.max;
                    snap.specialVis = special.visual;
                }
            }
            if (g_hasSnap && snap == g_snap) {
                return;
            }
            if (snap.handle != g_drawn) {
                SKSE::log::debug("[target] {} ({:08X}), {}, {}", name, actor->GetFormID(), tone, who == HudRules::Who::kAimed ? "under the crosshair" : "struck last");
                g_drawn = snap.handle;
            }
            Core::TrueHud::NoteTargetHandle(snap.handle);
            Core::Json message{ { "name", snap.name }, { "tone", snap.tone }, { "art", snap.art }, { "level", snap.level } };
            if (snap.hasHealth) {
                message["value"] = snap.value;
                message["max"] = snap.max;
                AppendVisual(message, snap.healthVis);
            }
            if (snap.hasSpecial) {
                Core::Json specialJson{ { "value", snap.specialVal }, { "max", snap.specialMax } };
                AppendVisual(specialJson, snap.specialVis);
                message["special"] = std::move(specialJson);
            }
            g_snap = std::move(snap);
            g_hasSnap = true;
            HudStage::Set(HudStage::Part::kTarget, message.dump(-1, ' ', false, Core::Json::error_handler_t::replace));
        }

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        Clock g_clock;

        class TargetSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "target"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Target bar" } }; }

            // Without the veil the game's bar would be drawn as well, so then the game keeps it.
            bool Enable(const Core::Json&) override
            {
                auto* events = RE::ScriptEventSourceHolder::GetSingleton();
                if (!events || !HudStage::Join(HudStage::Part::kTarget)) {
                    return false;
                }
                if (!g_veil.Install()) {
                    HudStage::Leave(HudStage::Part::kTarget);
                    return false;
                }
                events->AddEventSink<RE::TESHitEvent>(&g_hits);
                Core::Frame::Use(g_clock);
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_clock);
                {
                    std::scoped_lock lock(g_lock);
                    g_struck = {};
                    g_struckAt = {};
                }
                g_snap = {};
                g_hasSnap = false;
                g_drawn = 0;
                Core::TrueHud::NoteTargetHandle(0);
                if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) {
                    events->RemoveEventSink<RE::TESHitEvent>(&g_hits);
                }
                g_veil.Remove();
                HudStage::Leave(HudStage::Part::kTarget);
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<TargetSurface>();
    }

    void Reset()
    {
        {
            std::scoped_lock lock(g_lock);
            g_struck = {};
            g_struckAt = {};
        }
        g_snap = {};
        g_hasSnap = false;
        g_drawn = 0;
        Core::TrueHud::NoteTargetHandle(0);
        HudStage::Set(HudStage::Part::kTarget, {});
    }
}
