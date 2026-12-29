#include "surfaces/nameplates/Nameplates.h"

#include "core/Frame.h"
#include "core/Hud.h"
#include "core/HudView.h"
#include "core/Tdm.h"
#include "core/TrueHud.h"
#include "surfaces/nameplates/Plates.h"

namespace Lodestar::Nameplates
{
    namespace
    {
        // How often the actors near the player are gone through for who gets a plate: the costly part, with a
        // question of hostility for each. Between two choosings only the chosen are read, every frame.
        constexpr auto kChooseEvery = std::chrono::milliseconds(150);

        // The actors the game is asked about each frame: can the player see them. With twelve plates up each
        // is asked about every sixth frame.
        constexpr std::size_t kAskedAFrame = 2;

        // The whole screen, click-through. Shown only while there is a plate.
        Core::HudView g_view{ "nameplates", { .fullscreen = true, .clickThrough = true } };

        // Visibility settings, updated from Lodestar Settings.
        std::atomic_bool      g_walls{ true };
        std::atomic<ShowMode> g_mode{ ShowMode::kDefault };
        std::atomic_bool      g_followers{ true };
        std::atomic_bool      g_dirty{ false };

        // One actor that is followed until the next choosing. What cannot change from frame to frame is read
        // once, here.
        struct Tracked
        {
            RE::ActorHandle  handle;
            std::uint32_t    id = 0;  // the reference's form id: the plate's id on the page
            std::string_view tone;
            std::string      name;
            int              level = 0;
            bool             aimed = false;
            bool             logged = false;  // what the game gave for it is in the log
        };

        // One plate of this frame.
        struct Row
        {
            std::uint32_t            id = 0;
            float                    distance = 0.0f;  // from the camera
            bool                     aimed = false;
            Spot                     spot;
            float                    health = 0.0f;
            bool                     hasSpecial = false;
            float                    special = 0.0f;
            Core::TrueHudRules::BarVisual specialVis;
            Core::TrueHudRules::BarVisual healthVis;
            const Tracked*           who = nullptr;
            RE::NiPointer<RE::Actor> actor;
        };

        // Quantized plate snapshot compared before building JSON, avoiding work on still frames.
        struct SentPlate
        {
            std::uint32_t    id = 0;
            int              x = 0;      // 1/2000th of screen (~0.5 px at 1080p)
            int              y = 0;
            int              scale = 0;  // 1/1000th
            int              health = 0; // 1/1000th
            std::string_view tone;
            bool             barOnly = false;
            bool             aimed = false;
            std::string      name;
            int              level = 0;
            bool             hasSpecial = false;
            int              special = 0;  // 1/1000th
            std::optional<std::uint32_t> specialColor;
            std::uint64_t    specialFlash = 0;
            bool             specialFlashLong = false;
            std::optional<std::uint32_t> healthColor;
            std::uint64_t    healthFlash = 0;
            bool             healthFlashLong = false;

            bool operator==(const SentPlate&) const = default;
        };

        // Game thread, all of it.
        std::vector<Tracked>                  g_tracked;
        Sight                                 g_sight;
        std::vector<SentPlate>                g_sentPlates;
        std::string                           g_sent;  // what the page has now
        std::uint32_t                         g_aimed = 0;   // who the crosshair was on at the last choosing
        std::uint32_t                         g_locked = 0;  // who TDM target lock held at the last choosing
        std::chrono::steady_clock::time_point g_chosen;
        bool                                  g_noCamera = false;  // said once in the log

        // The HUD modes in which the game draws its own meters and compass: the plates are up with them, and
        // down in a menu, in dialogue, on the map. Unknown (no hook on the HUD) counts as up.
        bool ModeShows(const std::string& a_mode)
        {
            constexpr std::string_view kShown[] = { "", "All", "StealthMode", "Favor", "Swimming", "HorseMode", "WarHorseMode" };
            return std::ranges::find(kShown, std::string_view{ a_mode }) != std::end(kShown);
        }

        Vec3 At(const RE::NiPoint3& a_point)
        {
            return { a_point.x, a_point.y, a_point.z };
        }

        // The world's camera, or null. Read from the scene graph, where each step can be checked.
        RE::NiCamera* Camera()
        {
            auto* root = RE::Main::WorldRootNode();
            return root ? root->BSSceneGraph::GetRuntimeData().camera.get() : nullptr;
        }

        // Whoever the crosshair is on, or null.
        // Belief, not seen running: CrosshairPickData's "targetActor" is the actor under the crosshair at any
        // distance, and "target" only what is near enough to activate. So the first is asked, then the second.
        // If the first is something else, a plate comes up for the wrong actor or for none beyond arm's
        // length; the "[nameplates] the crosshair" lines in the log say what each handle held.
        RE::NiPointer<RE::TESObjectREFR> Aimed(std::uint32_t& a_actorHandle, std::uint32_t& a_activateHandle)
        {
            auto* pick = RE::CrosshairPickData::GetSingleton();
            if (!pick) {
                return nullptr;
            }
            // This CommonLib is built for every runtime at once and lays the class out as VR has it, three
            // handles to a member. The same header gives SE and AE one handle each, with targetActor at 0x08;
            // VR's first is at 0x10.
            const auto actor = REL::RelocateMember<RE::ObjectRefHandle>(pick, 0x08, 0x10);
            const auto activate = pick->GetActiveTarget();
            a_actorHandle = actor.native_handle();
            a_activateHandle = activate.native_handle();
            auto ref = actor.get();
            return ref ? ref : activate.get();
        }

        // Vanilla Skyrim.esm keyword FormIDs for classifying non-aggressive animals.
        constexpr RE::FormID kKwActorTypeNPC = 0x00013794;
        constexpr RE::FormID kKwActorTypeCreature = 0x00013795;
        constexpr RE::FormID kKwActorTypeAnimal = 0x00013798;

        // True when a_actor is actively in combat with the player or one of the player's teammates
        // (or is a player teammate currently fighting in combat).
        bool InCombatWithPlayer(RE::Actor& a_actor, RE::PlayerCharacter& a_player)
        {
            if (!a_actor.IsInCombat()) {
                return false;
            }
            if (a_actor.IsPlayerTeammate()) {
                return true;
            }
            if (const auto target = a_actor.GetActorRuntimeData().currentCombatTarget.get()) {
                if (target.get() == &a_player || target->IsPlayerTeammate()) {
                    return true;
                }
            }
            if (auto* group = a_actor.GetCombatGroup()) {
                RE::BSReadLockGuard lock(group->lock);
                for (const auto& entry : group->targets) {
                    if (const auto target = entry.targetHandle.get()) {
                        if (target.get() == &a_player || target->IsPlayerTeammate()) {
                            return true;
                        }
                    }
                }
            }
            return false;
        }

        // Non-aggressive wildlife / livestock (deer, elk, foxes, rabbits, chickens, cows, goats, calm mammoths/netches):
        // an animal (or non-NPC creature) whose aggression is Unaggressive (0) or Calmed (< 0).
        // a_cowardly is true for fleeing prey (Confidence == Cowardly, 0) that never fight back even when struck.
        bool IsNonAggressiveAnimal(RE::Actor& a_actor, bool a_teammate, bool& a_cowardly)
        {
            a_cowardly = false;
            if (a_teammate) {
                return false;
            }
            static const auto* kwAnimal = RE::TESForm::LookupByID<RE::BGSKeyword>(kKwActorTypeAnimal);
            static const auto* kwCreature = RE::TESForm::LookupByID<RE::BGSKeyword>(kKwActorTypeCreature);
            static const auto* kwNpc = RE::TESForm::LookupByID<RE::BGSKeyword>(kKwActorTypeNPC);
            const bool         isAnimal = (kwAnimal && a_actor.HasKeyword(kwAnimal)) ||
                                  (kwCreature && a_actor.HasKeyword(kwCreature) && !(kwNpc && a_actor.HasKeyword(kwNpc)));
            if (!isAnimal) {
                return false;
            }
            const auto* values = a_actor.AsActorValueOwner();
            const float aggression = values ? values->GetActorValue(RE::ActorValue::kAggression) : 0.0f;
            if (aggression >= 1.0f) {
                return false;
            }
            const float confidence = values ? values->GetActorValue(RE::ActorValue::kConfidence) : 0.0f;
            a_cowardly = confidence < 1.0f;
            return true;
        }

        // Someone who will attack the player: hostile to them, angry with them, or actively targeting them or a teammate.
        bool Attacks(RE::Actor& a_actor, RE::PlayerCharacter& a_player, bool a_combatWithPlayer)
        {
            if (a_actor.IsHostileToActor(&a_player) || a_actor.IsAngryWithPlayer()) {
                return true;
            }
            return a_combatWithPlayer && !a_actor.IsPlayerTeammate();
        }

        // Goes through the actors near the player and keeps those that get a plate. An actor followed before
        // keeps its mark of having been logged.
        void Track(RE::PlayerCharacter& a_player, RE::Actor* a_aimed, RE::Actor* a_locked)
        {
            std::vector<RE::NiPointer<RE::Actor>> actors;
            std::vector<Who>                      all;
            std::vector<bool>                     passiveAnimals;
            const Vec3                            from = At(a_player.GetPosition());

            const auto add = [&](RE::NiPointer<RE::Actor> a_actor, bool a_pinned = false) {
                const bool isLocked = a_locked && a_actor.get() == a_locked;
                Who        who;
                who.distance = Distance(from, At(a_actor->GetPosition()));
                who.alive = !a_actor->IsDead();
                who.loaded = a_actor->Is3DLoaded();
                who.player = a_actor->IsPlayerRef();
                who.aimed = a_actor.get() == a_aimed || isLocked;
                who.pinned = a_pinned;

                const bool inReach = who.alive && who.loaded && !who.player && who.distance <= kReach;
                const bool teammate = inReach && a_actor->IsPlayerTeammate();
                who.teammate = teammate;
                bool       cowardlyAnimal = false;
                const bool passiveAnimal = inReach && IsNonAggressiveAnimal(*a_actor, teammate, cowardlyAnimal);
                const bool inCombat = inReach && InCombatWithPlayer(*a_actor, a_player);
                who.combat = inCombat || (inReach && isLocked);
                // Cowardly prey (deer, rabbits, foxes, livestock) never attack even when fleeing: keep them passive (gray).
                // Aggressive enemies / provoked non-cowardly creatures are marked hostile (red) and only appear once in combat.
                who.hostile = inReach && !teammate && !cowardlyAnimal && Attacks(*a_actor, a_player, inCombat);

                all.push_back(who);
                passiveAnimals.push_back(passiveAnimal);
                actors.push_back(std::move(a_actor));
            };

            // The actors the game is running in full: those in the loaded cells around the player.
            const auto pinned = Core::TrueHud::PinnedInfoBars();
            const auto isPinned = [&](RE::Actor& a_actor) {
                const auto native = a_actor.GetHandle().native_handle();
                return std::ranges::any_of(pinned, [native](const RE::ActorHandle& a_h) { return a_h.native_handle() == native; });
            };
            if (auto* lists = RE::ProcessLists::GetSingleton()) {
                for (const auto& handle : lists->highActorHandles) {
                    if (auto actor = handle.get()) {
                        const bool pin = isPinned(*actor);
                        add(std::move(actor), pin);
                    }
                }
            }
            for (const auto& handle : pinned) {
                if (auto actor = handle.get(); actor && std::ranges::none_of(actors, [&](const auto& a) { return a.get() == actor.get(); })) {
                    add(std::move(actor), true);
                }
            }
            if (a_aimed && std::ranges::none_of(actors, [&](const auto& a) { return a.get() == a_aimed; })) {
                const bool pin = isPinned(*a_aimed);
                add(RE::NiPointer<RE::Actor>{ a_aimed }, pin);
            }
            if (a_locked && a_locked != a_aimed && std::ranges::none_of(actors, [&](const auto& a) { return a.get() == a_locked; })) {
                const bool pin = isPinned(*a_locked);
                add(RE::NiPointer<RE::Actor>{ a_locked }, pin);
            }

            std::vector<Tracked>       next;
            std::vector<std::uint32_t> ids;
            const Filter               filter{ g_mode.load(), g_followers.load() };
            for (const std::size_t at : Choose(all, filter)) {
                RE::Actor&  actor = *actors[at];
                const char* name = actor.GetDisplayFullName();
                Tracked     tracked;
                tracked.handle = actor.GetHandle();
                tracked.id = actor.GetFormID();
                tracked.tone = Tone(all[at].hostile, actor.IsPlayerTeammate(), passiveAnimals[at]);
                tracked.name = name ? name : "";
                tracked.level = actor.GetLevel();
                tracked.aimed = all[at].aimed;
                const auto before = std::ranges::find(g_tracked, tracked.id, &Tracked::id);
                tracked.logged = before != g_tracked.end() && before->logged;
                ids.push_back(tracked.id);
                next.push_back(std::move(tracked));
            }
            g_tracked = std::move(next);
            g_sight.Keep(ids);
        }

        void Down()
        {
            Core::TrueHud::NoteVisiblePlates({});
            if (!g_sent.empty()) {
                g_sent.clear();
                g_sentPlates.clear();
                g_view.Hide();
                SKSE::log::debug("[nameplates] down");
            }
        }

        // Once a frame, on the game thread.
        void Update()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* ui = RE::UI::GetSingleton();
            // Nothing while a menu pauses the game, while the game draws no HUD, or in a HUD mode without meters.
            if (!player || !ui || ui->GameIsPaused() || !Core::Hud::Visible() || !ModeShows(Core::Hud::Mode()) || !player->Is3DLoaded()) {
                Down();
                return;
            }
            if (!g_view.Ready()) {
                g_view.Wake();
                return;
            }
            auto* camera = Camera();
            if (!camera) {
                if (!g_noCamera) {
                    g_noCamera = true;
                    SKSE::log::warn("[nameplates] the world has no camera to place a plate with: none is drawn");
                }
                Down();
                return;
            }

            std::uint32_t       actorHandle = 0;
            std::uint32_t       activateHandle = 0;
            const auto          aimedRef = Aimed(actorHandle, activateHandle);
            RE::Actor*          aimed = aimedRef ? aimedRef->As<RE::Actor>() : nullptr;
            const std::uint32_t aimedId = aimed && !aimed->IsPlayerRef() ? aimed->GetFormID() : 0;
            const auto          locked = Core::Tdm::Target();
            const std::uint32_t lockedId = locked ? locked->GetFormID() : 0;
            const auto          now = std::chrono::steady_clock::now();
            if (g_dirty.exchange(false) || aimedId != g_aimed || lockedId != g_locked || now - g_chosen >= kChooseEvery) {
                if (aimedId != g_aimed && aimedId) {
                    const char* name = aimed->GetDisplayFullName();
                    SKSE::log::debug("[nameplates] the crosshair is on {:08X} \"{}\", {:.0f} units off: the actor handle is {:08X}, the activate handle {:08X}",
                        aimedId, name ? name : "", Distance(At(player->GetPosition()), At(aimed->GetPosition())), actorHandle, activateHandle);
                }
                g_aimed = aimedId;
                g_locked = lockedId;
                g_chosen = now;
                Track(*player, aimedId ? aimed : nullptr, locked.get());
            }
            if (g_tracked.empty()) {
                Down();
                return;
            }

            const Vec3       eye = At(camera->world.translate);
            const bool       walls = g_walls;
            std::vector<Row> rows;
            rows.reserve(g_tracked.size());
            for (Tracked& who : g_tracked) {
                auto actor = who.handle.get();
                // Someone who died or was unloaded since the choosing loses the plate at once.
                if (!actor || !actor->Is3DLoaded() || actor->IsDead()) {
                    continue;
                }
                // Belief, not seen running: for an actor the looking-at point is its head or eyes, as the game
                // has them this frame, so the plate follows the head. Above() falls back on the bound when the
                // point is far from the actor. If it is not the head, plates stand off their actors: the first
                // line in the log for each actor has the place, the point and the height.
                const Vec3  feet = At(actor->GetPosition());
                const Vec3  look = At(actor->GetLookingAtLocation());
                const float height = actor->TESObjectREFR::GetHeight();
                const Vec3  point = Above(feet, look, height);

                // Belief, not seen running: the camera's function returns true for a point in front of the
                // camera, and gives x from the left edge and y from the bottom edge, each 0 to 1 across the
                // view. If y runs the other way the plates are upside down on the screen: an actor above the
                // middle has its plate below it. The same log line has what the function gave.
                float      x = 0.0f;
                float      y = 0.0f;
                float      z = 0.0f;
                const bool front = camera->WorldPtToScreenPt3(RE::NiPoint3{ point.x, point.y, point.z }, x, y, z, 1e-5f);
                const float distance = Distance(eye, point);

                // Belief, not seen running: the most health an actor can have now is its permanent value and
                // its temporary modifier together. If it is not, a whole actor's bar is short of full.
                float health = 0.0f;
                float most = 0.0f;
                if (auto* values = actor->AsActorValueOwner()) {
                    health = values->GetActorValue(RE::ActorValue::kHealth);
                    most = values->GetPermanentActorValue(RE::ActorValue::kHealth) +
                           actor->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kHealth);
                }

                if (!who.logged) {
                    who.logged = true;
                    SKSE::log::debug("[nameplates] {:08X} \"{}\" level {} {}: at ({:.0f}, {:.0f}, {:.0f}), looked at ({:.0f}, {:.0f}, {:.0f}), height {:.0f}; "
                                     "the camera, {:.0f} units off, gave front {} x {:.4f} y {:.4f} z {:.4f}; health {:.1f} of {:.1f}",
                        who.id, who.name, who.level, who.tone, feet.x, feet.y, feet.z, look.x, look.y, look.z, height, distance, front, x, y, z, health, most);
                }

                const auto spot = Place(front, x, y, distance, who.aimed);
                if (!spot) {
                    continue;
                }
                Row& row = rows.emplace_back();
                row.id = who.id;
                row.distance = distance;
                row.aimed = who.aimed;
                row.spot = *spot;
                row.health = Share(health, most);
                if (Core::TrueHud::Active()) {
                    row.healthVis = Core::TrueHud::QueryBarVisual(who.handle, RE::ActorValue::kHealth);
                    const auto special = Core::TrueHud::QuerySpecial(*actor, false, actor->IsInCombat() || who.tone == "foe");
                    if (special.visible) {
                        row.hasSpecial = true;
                        row.special = special.share;
                        row.specialVis = special.visual;
                    }
                }
                row.who = &who;
                row.actor = std::move(actor);
            }

            if (walls) {
                // Whoever the crosshair is on can be seen. The game is asked about a few of the rest.
                // Belief, not seen running: asked of the player, HasLineOfSight says whether the actor is in
                // the camera's view with nothing in the way, and may be asked here, where the game polls its
                // input. If it says no to actors in plain view, only the aimed one has a plate: switch "Hide
                // behind walls" off. The "[nameplates] ... seen" lines in the log have its answers.
                std::vector<std::uint32_t> unsure;
                for (const Row& row : rows) {
                    if (row.aimed) {
                        g_sight.Note(row.id, true);
                    } else {
                        unsure.push_back(row.id);
                    }
                }
                for (const std::uint32_t id : g_sight.Due(unsure, kAskedAFrame)) {
                    const auto row = std::ranges::find(rows, id, &Row::id);
                    const bool before = g_sight.Shows(id);
                    bool       unused = false;
                    g_sight.Note(id, player->HasLineOfSight(row->actor.get(), unused));
                    if (const bool shows = g_sight.Shows(id); shows != before) {
                        SKSE::log::debug("[nameplates] {:08X} \"{}\" {}", id, row->who->name, shows ? "is seen" : "is no longer seen");
                    }
                }
                std::erase_if(rows, [](const Row& a_row) { return !g_sight.Shows(a_row.id); });
            }
            Keep(rows);
            if (rows.empty()) {
                Down();
                return;
            }

            std::vector<std::uint32_t> visibleHandles;
            visibleHandles.reserve(rows.size());
            std::vector<SentPlate> nextPlates;
            nextPlates.reserve(rows.size());
            for (const Row& row : rows) {
                visibleHandles.push_back(row.who->handle.native_handle());
                SentPlate p;
                p.id = row.id;
                p.x = static_cast<int>(std::lround(row.spot.x * 2000.0f));
                p.y = static_cast<int>(std::lround(row.spot.y * 2000.0f));
                p.scale = static_cast<int>(std::lround(row.spot.scale * 1000.0f));
                p.health = static_cast<int>(std::lround(row.health * 1000.0f));
                p.tone = row.who->tone;
                p.barOnly = row.spot.barOnly;
                p.aimed = row.aimed;
                if (!row.spot.barOnly) {
                    p.name = row.who->name;
                    p.level = row.who->level;
                }
                if (row.hasSpecial) {
                    p.hasSpecial = true;
                    p.special = static_cast<int>(std::lround(row.special * 1000.0f));
                    p.specialColor = row.specialVis.bar;
                    p.specialFlash = row.specialVis.flashSeq;
                    p.specialFlashLong = row.specialVis.flashSeq > 0 && row.specialVis.flashLong;
                }
                p.healthColor = row.healthVis.bar;
                p.healthFlash = row.healthVis.flashSeq;
                p.healthFlashLong = row.healthVis.flashSeq > 0 && row.healthVis.flashLong;
                nextPlates.push_back(std::move(p));
            }
            Core::TrueHud::NoteVisiblePlates(visibleHandles);
            if (!g_sent.empty() && nextPlates == g_sentPlates) {
                return;
            }

            // Short keys and short numbers: this goes to the page only when a plate actually moved or changed.
            Core::Json list = Core::Json::array();
            for (const SentPlate& p : nextPlates) {
                Core::Json plate{ { "i", p.id },
                    { "x", static_cast<double>(p.x) / 2000.0 },
                    { "y", static_cast<double>(p.y) / 2000.0 },
                    { "s", static_cast<double>(p.scale) / 1000.0 },
                    { "h", static_cast<double>(p.health) / 1000.0 },
                    { "t", p.tone } };
                if (p.barOnly) {
                    plate["f"] = 1;
                } else {
                    plate["n"] = p.name;
                    plate["l"] = p.level;
                }
                if (p.aimed) {
                    plate["a"] = 1;
                }
                if (p.hasSpecial) {
                    plate["sp"] = static_cast<double>(p.special) / 1000.0;
                    if (p.specialColor) {
                        plate["sc"] = Core::TrueHudRules::HexColor(*p.specialColor);
                    }
                    if (p.specialFlash > 0) {
                        plate["sf"] = p.specialFlash;
                        if (p.specialFlashLong) {
                            plate["sl"] = 1;
                        }
                    }
                }
                if (p.healthColor) {
                    plate["hc"] = Core::TrueHudRules::HexColor(*p.healthColor);
                }
                if (p.healthFlash > 0) {
                    plate["hf"] = p.healthFlash;
                    if (p.healthFlashLong) {
                        plate["hl"] = 1;
                    }
                }
                list.push_back(std::move(plate));
            }
            std::string message = list.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
            // A page that is not up yet is tried again at the next frame.
            if (message != g_sent && g_view.Show("plates", message)) {
                if (g_sent.empty()) {
                    SKSE::log::debug("[nameplates] up: {}", message);
                }
                g_sent = std::move(message);
                g_sentPlates = std::move(nextPlates);
            }
        }

        class EachFrame final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        // Keeps Core's hook on the HUD in, so the HUD's mode is known. The plates are placed every frame, so a
        // change of mode is followed at the next one without being listened for.
        class ModeEar final : public Core::Hud::Tap
        {
        public:
            bool OnHudMessage(RE::HUDMenu&, RE::UIMessage&) override { return false; }
        };

        EachFrame g_eachFrame;
        ModeEar   g_modeEar;
        bool      g_hearing = false;

        void ApplySettings(const Core::Json& a_settings)
        {
            g_walls = a_settings.value("walls", true);
            g_mode = ParseShowMode(a_settings.value("mode", std::string{ "default" }));
            g_followers = a_settings.value("followers", true);
            g_dirty = true;
        }

        class NameplatesSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "nameplates"; }
            Core::Json       Defaults() const override { return { { "mode", "default" }, { "followers", true }, { "walls", true } }; }

            Core::Json Panel() const override
            {
                return {
                    { "title", "Nameplates" },
                    { "fields", Core::Json::array({
                        {
                            { "key", "mode" },
                            { "label", "Show bars" },
                            { "choices", Core::Json::array({
                                { { "value", "default" }, { "label", "Combat & aimed" } },
                                { { "value", "always" }, { "label", "Always" } },
                                { { "value", "combat" }, { "label", "In combat" } },
                                { { "value", "hostile" }, { "label", "Hostile only" } },
                            }) },
                        },
                        { { "key", "followers" }, { "label", "Show followers" } },
                        { { "key", "walls" }, { "label", "Hide behind walls" } },
                    }) },
                };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                g_view.OnReadyDo([] {
                    g_sent.clear();
                    g_sentPlates.clear();
                });
                if (!g_view.Create()) {
                    return false;
                }
                ApplySettings(a_settings);
                // Without the hook (VR) the plates cannot follow the HUD's modes, and stay up through them.
                g_hearing = Core::Hud::Use(g_modeEar);
                Core::Frame::Use(g_eachFrame);
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_eachFrame);
                if (g_hearing) {
                    Core::Hud::Unuse(g_modeEar);
                    g_hearing = false;
                }
                g_tracked.clear();
                g_sight.Clear();
                g_aimed = 0;
                g_locked = 0;
                g_sent.clear();
                g_sentPlates.clear();
                Core::TrueHud::NoteVisiblePlates({});
                g_view.Hide();
            }

            void Configure(const Core::Json& a_settings) override { ApplySettings(a_settings); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<NameplatesSurface>();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
            g_tracked.clear();
            g_sight.Clear();
            g_aimed = 0;
            g_locked = 0;
            g_chosen = {};
            g_sent.clear();
            g_sentPlates.clear();
            Core::TrueHud::NoteVisiblePlates({});
            g_view.Hide();
        }
    }
}
