#include "surfaces/hud/Look.h"

#include <array>

#include "surfaces/hud/Rules.h"

namespace Lodestar::HudLook
{
    namespace
    {
        // How often the ray is cast: often enough that the window keeps up with a turn of the head, seldom
        // enough to cost nothing.
        constexpr auto kCastEvery = std::chrono::milliseconds(100);

        float                                 g_pickLength = HudFacts::kPickLength;
        Sighting                              g_last;
        std::chrono::steady_clock::time_point g_castAt;
        bool                                  g_cast = false;  // g_last is from a cast, not a starting value
        std::uint32_t                         g_logged = 0;    // the reference last written to the log
        RE::ObjectRefHandle                   g_described;

        // A trade or a place at court, by the faction of Skyrim.esm that marks it, in the order they are said.
        struct Job
        {
            RE::FormID  faction;
            const char* word;
        };
        constexpr Job kJobs[] = {
            { 0x050920, "Jarl" },
            { 0x050922, "Steward" },
            { 0x05091E, "Court wizard" },
            { 0x05091F, "Housecarl" },
            { 0x05091D, "Blacksmith" },
            { 0x05091B, "Innkeeper" },
            { 0x05091C, "Apothecary" },
            { 0x050921, "Spell vendor" },
            { 0x051596, "Merchant" },
            { 0x051592, "Fletcher" },
            { 0x0806A8, "Tailor" },
            { 0x0806A9, "Jeweler" },
            { 0x07F6BE, "Street vendor" },
            { 0x051593, "Stablemaster" },
            { 0x0DDDA8, "Carriage driver" },
            { 0x05159A, "Priest" },
            { 0x053514, "Bard" },
        };
        constexpr RE::FormID kTrainerFaction = 0x0E3A49;   // JobTrainerFaction
        constexpr RE::FormID kMarriedFaction = 0x0C6472;   // PlayerMarriedFaction

        struct KnownFactions
        {
            std::array<RE::TESFaction*, std::size(kJobs)> jobs{};
            RE::TESFaction*                               trainer = nullptr;
            RE::TESFaction*                               married = nullptr;
        };

        const KnownFactions& Factions()
        {
            static const KnownFactions cached = [] {
                KnownFactions out;
                if (auto* data = RE::TESDataHandler::GetSingleton()) {
                    for (std::size_t i = 0; i < std::size(kJobs); ++i) {
                        out.jobs[i] = data->LookupForm<RE::TESFaction>(kJobs[i].faction, "Skyrim.esm");
                    }
                    out.trainer = data->LookupForm<RE::TESFaction>(kTrainerFaction, "Skyrim.esm");
                    out.married = data->LookupForm<RE::TESFaction>(kMarriedFaction, "Skyrim.esm");
                }
                return out;
            }();
            return cached;
        }

        std::string NameOf(const RE::TESForm* a_form)
        {
            const char* name = a_form ? a_form->GetName() : nullptr;
            return name ? name : "";
        }

        // The game's name for a skill (its actor value), as the skills menu shows it.
        std::string SkillName(RE::ActorValue a_skill)
        {
            return NameOf(RE::ActorValueList::GetActorValueInfo(a_skill));
        }

        // The world's camera, or null. Read from the scene graph, as the nameplates do.
        RE::NiCamera* Camera()
        {
            auto* root = RE::Main::WorldRootNode();
            return root ? root->BSSceneGraph::GetRuntimeData().camera.get() : nullptr;
        }

        // Where a load door leads: the room on the other side, or the place, or the land.
        std::string Destination(RE::TESObjectREFR& a_door)
        {
            const auto* teleport = a_door.extraList.GetByType<RE::ExtraTeleport>();
            const auto  linked = teleport && teleport->teleportData ? teleport->teleportData->linkedDoor.get() : nullptr;
            if (!linked) {
                return {};
            }
            if (const auto* cell = linked->GetParentCell(); cell && cell->IsInteriorCell()) {
                if (std::string name = NameOf(cell); !name.empty()) {
                    return name;
                }
            }
            if (std::string name = NameOf(linked->GetCurrentLocation()); !name.empty()) {
                return name;
            }
            return NameOf(linked->GetWorldspace());
        }

        // What a station is for, by its bench and, for one that makes things, the keyword of its kind.
        HudFacts::Bench BenchOf(const RE::TESFurniture& a_furniture)
        {
            using Type = RE::TESFurniture::WorkBenchData::BenchType;
            switch (a_furniture.workBenchData.benchType.get()) {
            case Type::kCreateObject:
                if (a_furniture.HasKeywordString("CraftingSmithingForge")) {
                    return HudFacts::Bench::kForge;
                }
                if (a_furniture.HasKeywordString("CraftingSmelter")) {
                    return HudFacts::Bench::kSmelter;
                }
                if (a_furniture.HasKeywordString("CraftingTanningRack")) {
                    return HudFacts::Bench::kTanningRack;
                }
                if (a_furniture.HasKeywordString("CraftingCookpot")) {
                    return HudFacts::Bench::kCookingPot;
                }
                return HudFacts::Bench::kOther;
            case Type::kSmithingWeapon: return HudFacts::Bench::kGrindstone;
            case Type::kSmithingArmor: return HudFacts::Bench::kWorkbench;
            case Type::kEnchanting:
            case Type::kEnchantingExperiment: return HudFacts::Bench::kEnchanter;
            case Type::kAlchemy:
            case Type::kAlchemyExperiment: return HudFacts::Bench::kAlchemyLab;
            default: return HudFacts::Bench::kNone;
            }
        }

        bool IsCoinPurse(const RE::TESBoundObject& a_base)
        {
            const auto* flora = a_base.As<RE::TESFlora>();
            if (!flora) {
                return false;
            }
            const auto* produce = flora->produceItem;
            const char* name = a_base.GetName();
            const char* editorId = a_base.GetFormEditorID();
            const char* produceEditorId = produce ? produce->GetFormEditorID() : nullptr;
            return HudFacts::IsCoinPurseFlora(
                produce && produce->IsGold(),
                name ? name : "",
                editorId ? editorId : "",
                produceEditorId ? produceEditorId : "");
        }

        // Whether a scene subgraph contains any non-culled geometry (honoring NiSwitchNode active child).
        bool HasVisibleGeometry(const RE::NiAVObject* a_object)
        {
            if (!a_object || a_object->GetAppCulled()) {
                return false;
            }
            auto* mutableObj = const_cast<RE::NiAVObject*>(a_object);
            if (mutableObj->AsGeometry() != nullptr) {
                return true;
            }
            if (auto* sw = mutableObj->AsSwitchNode()) {
                const auto& children = sw->GetChildren();
                if (sw->index >= 0 && static_cast<std::uint16_t>(sw->index) < children.size()) {
                    return HasVisibleGeometry(children[static_cast<std::uint16_t>(sw->index)].get());
                }
                return false;
            }
            if (auto* node = mutableObj->AsNode()) {
                for (const auto& child : node->GetChildren()) {
                    if (HasVisibleGeometry(child.get())) {
                        return true;
                    }
                }
            }
            return false;
        }

        // Skyrim keeps Havok collision on harvested coin purses and culled flora after hiding their mesh.
        bool IsHiddenHarvestedFlora(RE::TESObjectREFR& a_reference)
        {
            if ((a_reference.GetFormFlags() & RE::TESObjectREFR::RecordFlags::kHarvested) == 0) {
                return false;
            }
            auto* base = a_reference.GetBaseObject();
            if (!base || !base->Is(RE::FormType::Flora, RE::FormType::Tree)) {
                return false;
            }
            return HudFacts::ShouldHideHarvestedFlora(
                true,
                HasVisibleGeometry(a_reference.Get3D()),
                IsCoinPurse(*base));
        }

        HudFacts::Kind KindOf(RE::TESObjectREFR& a_reference)
        {
            using Kind = HudFacts::Kind;
            if (auto* actor = a_reference.As<RE::Actor>()) {
                return actor->IsDead() ? Kind::kCorpse : actor->HasKeywordString("ActorTypeNPC") ? Kind::kPerson : Kind::kCreature;
            }
            auto* base = a_reference.GetBaseObject();
            if (!base) {
                return Kind::kNone;
            }
            switch (base->GetFormType()) {
            case RE::FormType::Door: return Kind::kDoor;
            case RE::FormType::Container: return Kind::kContainer;
            case RE::FormType::Book: return Kind::kBook;
            case RE::FormType::Weapon:
            case RE::FormType::Armor:
            case RE::FormType::Ammo:
            case RE::FormType::Ingredient:
            case RE::FormType::AlchemyItem:
            case RE::FormType::Misc:
            case RE::FormType::KeyMaster:
            case RE::FormType::SoulGem:
            case RE::FormType::Scroll:
            case RE::FormType::Note: return Kind::kItem;
            case RE::FormType::Light: {
                const auto* light = base->As<RE::TESObjectLIGH>();
                return light && light->CanBeCarried() ? Kind::kItem : Kind::kNone;
            }
            case RE::FormType::Flora: {
                const auto* flora = base->As<RE::TESFlora>();
                return flora && flora->produceItem ? Kind::kPlant : Kind::kActivator;
            }
            case RE::FormType::Tree: {
                const auto* tree = base->As<RE::TESObjectTREE>();
                return tree && tree->produceItem ? Kind::kPlant : Kind::kNone;
            }
            case RE::FormType::Furniture: {
                const auto* furniture = base->As<RE::TESFurniture>();
                if (!furniture) {
                    return Kind::kNone;
                }
                if (BenchOf(*furniture) != HudFacts::Bench::kNone) {
                    return Kind::kStation;
                }
                // Chairs and benches are left out: a room full of them would raise a window at every turn.
                return furniture->furnFlags.any(RE::TESFurniture::ActiveMarker::kCanSleep) ? Kind::kBed : Kind::kNone;
            }
            case RE::FormType::Activator:
            case RE::FormType::TalkingActivator: return Kind::kActivator;
            default: return Kind::kNone;
            }
        }

        void ReadSomeone(RE::Actor& a_actor, RE::PlayerCharacter& a_player, HudFacts::Seen& a_seen)
        {
            a_seen.level = a_actor.GetLevel();
            a_seen.race = NameOf(a_actor.GetRace());
            a_seen.hostile = a_actor.IsHostileToActor(&a_player);
            a_seen.follower = a_actor.IsPlayerTeammate();
            a_seen.essential = a_actor.IsEssential();
            a_seen.protect = a_actor.IsProtected();

            auto* base = a_actor.GetActorBase();
            if (base && a_seen.follower) {
                a_seen.role = NameOf(base->npcClass);
            }

            // Belief, not seen running: the game keeps how someone stands with the player as a relationship
            // between their two NPC records, and one made in play (by a quest's SetRelationshipRank) is found
            // by the same lookup. If not, the standing of friends made in play is not shown.
            if (auto* self = a_player.GetActorBase(); base && self) {
                if (const auto* relationship = RE::BGSRelationship::GetRelationship(base, self)) {
                    a_seen.standing = static_cast<HudFacts::Standing>(relationship->level.underlying());
                }
            }

            const KnownFactions& factions = Factions();
            a_seen.spouse = factions.married && a_actor.IsInFaction(factions.married);

            // A trade by the faction of Skyrim.esm that marks it; a merchant of another plugin by the vendor
            // faction the game keeps their goods with. CurrentFollowerFaction carries the vendor flag in
            // Skyrim.esm even though it is not a shop, and VisitFactions visits base factions before runtime
            // removals, so each candidate is verified with IsInFaction as well.
            for (std::size_t i = 0; i < std::size(kJobs); ++i) {
                if (const auto* faction = factions.jobs[i]; faction && a_actor.IsInFaction(faction)) {
                    a_seen.services.emplace_back(kJobs[i].word);
                }
            }
            if (a_seen.services.empty()) {
                bool vendor = false;
                a_actor.VisitFactions([&a_actor, &vendor](RE::TESFaction* a_faction, std::int8_t a_rank) {
                    if (!a_faction || a_rank < 0) {
                        return false;
                    }
                    const auto& hours = a_faction->vendorData.vendorValues;
                    vendor = HudFacts::IsVendorFaction(a_faction->IsVendor(), a_faction->GetFormID(), hours.startHour, hours.endHour) &&
                             a_actor.IsInFaction(a_faction);
                    return vendor;
                });
                if (vendor) {
                    a_seen.services.emplace_back("Merchant");
                }
            }

            // A trainer teaches the skill of their class, as far as the class allows.
            const auto* trainers = factions.trainer;
            const auto* klass = base ? base->npcClass : nullptr;
            if (trainers && klass && klass->data.maximumTrainingLevel > 0 && a_actor.IsInFaction(trainers)) {
                const auto skill = static_cast<std::uint32_t>(klass->data.teaches.underlying());
                a_seen.trains = SkillName(static_cast<RE::ActorValue>(static_cast<std::uint32_t>(RE::ActorValue::kOneHanded) + skill));
                a_seen.trainsTo = klass->data.maximumTrainingLevel;
            }
        }

        void ReadLock(RE::TESObjectREFR& a_reference, RE::PlayerCharacter& a_player, HudFacts::Seen& a_seen)
        {
            const auto* lock = a_reference.GetLock();
            if (!lock || !lock->IsLocked()) {
                return;
            }
            a_seen.lock = static_cast<int>(a_reference.GetLockLevel());
            if (auto* key = lock->key) {
                const auto counts = a_player.GetInventoryCounts([key](RE::TESBoundObject& a_object) { return &a_object == key; });
                a_seen.haveKey = std::ranges::any_of(counts, [](const auto& a_count) { return a_count.second > 0; });
            }
        }

        // Whose it is, when using it is a crime: their name, or the faction's.
        void ReadOwner(RE::TESObjectREFR& a_reference, HudFacts::Seen& a_seen)
        {
            a_seen.crime = a_reference.IsCrimeToActivate();
            if (a_seen.crime) {
                a_seen.owner = NameOf(a_reference.GetOwner());
            }
        }
    }

    void ReadReach()
    {
        // Belief, not seen running: fActivatePickLength is one of the game's settings; some guides put it in
        // the [Interface] section of Skyrim.ini instead, so that is asked next.
        const RE::Setting* setting = nullptr;
        if (auto* game = RE::GameSettingCollection::GetSingleton()) {
            setting = game->GetSetting("fActivatePickLength");
        }
        if (!setting) {
            if (auto* ini = RE::INISettingCollection::GetSingleton()) {
                setting = ini->GetSetting("fActivatePickLength:Interface");
            }
        }
        g_pickLength = setting && setting->GetType() == RE::Setting::Type::kFloat ? setting->GetFloat() : HudFacts::kPickLength;
        SKSE::log::info("[prompt] the activation reach is {} ({}): the window reaches {}", g_pickLength,
            setting ? "the game's setting" : "no setting found, the default", HudFacts::Reach(g_pickLength));
    }

    Sighting Now()
    {
        const auto now = std::chrono::steady_clock::now();
        if (g_cast && now - g_castAt < kCastEvery) {
            return g_last;
        }
        g_cast = true;
        g_castAt = now;
        g_last = {};

        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* cell = player && player->Is3DLoaded() ? player->GetParentCell() : nullptr;
        auto* world = cell ? cell->GetbhkWorld() : nullptr;
        auto* camera = Camera();
        if (!world || !camera) {
            return g_last;
        }

        // Belief, not seen running: a camera of the engine looks along the first axis of its own frame, so
        // the view is the first column of its rotation. If it is not, the window describes what is off to a
        // side of the crosshair, or nothing: the "[prompt] looking at" lines in the log name what the ray met
        // beside what the game's own pick holds, and the two should agree within arm's length.
        const RE::NiPoint3 from = camera->world.translate;
        RE::NiPoint3       ahead = camera->world.rotate.GetVectorX();
        if (const float length = ahead.Length(); length > 0.0f) {
            ahead = ahead / length;
        } else {
            return g_last;
        }

        // The reach is the player's, so in the third person the ray first crosses the way from the camera to
        // the player. Belief: for the player the looking-at point is the head.
        const RE::NiPoint3 head = player->GetLookingAtLocation();
        const float        reach = HudFacts::Reach(g_pickLength);
        const RE::NiPoint3 to = from + ahead * (from.GetDistance(head) + reach);

        // Belief, not seen running: a ray in the player's own collision group passes through the player, and
        // the item-pick layer meets what the game's pick meets: people, doors, chests, things on the ground.
        RE::CFilter filter{};
        player->GetCollisionFilterInfo(filter);
        const float     scale = RE::bhkWorld::GetWorldScale();
        RE::bhkPickData pick;
        pick.rayInput.from = RE::hkVector4(from * scale);
        pick.rayInput.to = RE::hkVector4(to * scale);
        pick.rayInput.filterInfo.filter = (filter.filter & 0xFFFF0000) | static_cast<std::uint32_t>(RE::COL_LAYER::kItemPick);
        {
            RE::BSReadLockGuard lock(world->worldLock);
            world->PickObject(pick);
        }

        RE::NiPointer<RE::TESObjectREFR> met;
        float                            distance = 0.0f;
        if (pick.rayOutput.HasHit() && pick.rayOutput.rootCollidable) {
            if (auto* found = RE::TESHavokUtilities::FindCollidableRef(*pick.rayOutput.rootCollidable)) {
                met.reset(found);
                distance = head.GetDistance(from + (to - from) * pick.rayOutput.hitFraction);
            }
        }
        // An actor the ray did not find (it may meet their character controller, which leads to no reference,
        // or pass through them to the wall behind) is the one the game's pick holds as under the crosshair.
        // Its place at 0x08 is as Target.cpp has it.
        if (!met || KindOf(*met) == HudFacts::Kind::kNone) {
            if (auto* crosshair = RE::CrosshairPickData::GetSingleton()) {
                if (auto actor = REL::RelocateMember<RE::ObjectRefHandle>(crosshair, 0x08, 0x10).get()) {
                    distance = head.GetDistance(actor->GetPosition());
                    met = std::move(actor);
                }
            }
        }
        if (!met || met.get() == player || met->IsDisabled() || met->IsDeleted() || !HudFacts::Within(distance, reach) ||
            KindOf(*met) == HudFacts::Kind::kNone || IsHiddenHarvestedFlora(*met)) {
            return g_last;
        }

        g_last = { met->GetHandle(), distance };
        if (const auto id = met->GetFormID(); id != g_logged) {
            g_logged = id;
            const auto* crosshair = RE::CrosshairPickData::GetSingleton();
            const auto  active = crosshair ? crosshair->GetActiveTarget().get() : nullptr;
            SKSE::log::debug("[prompt] looking at {:08X} \"{}\", {:.0f} units off, layer {}; the game's pick holds {:08X}", id,
                met->GetDisplayFullName() ? met->GetDisplayFullName() : "", distance,
                pick.rayOutput.rootCollidable ? static_cast<int>(pick.rayOutput.rootCollidable->GetCollisionLayer()) : -1,
                active ? active->GetFormID() : 0);
        }
        return g_last;
    }

    void Forget()
    {
        g_cast = false;
        g_last = {};
        g_logged = 0;
    }

    HudFacts::Seen Read(RE::TESObjectREFR& a_reference)
    {
        HudFacts::Seen seen;
        auto*          player = RE::PlayerCharacter::GetSingleton();
        if (!player || IsHiddenHarvestedFlora(a_reference)) {
            return seen;
        }
        seen.kind = KindOf(a_reference);
        const char* name = a_reference.GetDisplayFullName();
        seen.name = name ? name : "";

        using Kind = HudFacts::Kind;
        auto* base = a_reference.GetBaseObject();
        switch (seen.kind) {
        case Kind::kPerson:
        case Kind::kCreature:
            ReadSomeone(*a_reference.As<RE::Actor>(), *player, seen);
            break;
        case Kind::kCorpse:
            break;
        case Kind::kDoor:
            // A load door is named, as the game names it, by where it leads.
            if (std::string where = Destination(a_reference); !where.empty()) {
                seen.name = std::move(where);
            }
            ReadLock(a_reference, *player, seen);
            ReadOwner(a_reference, seen);
            break;
        case Kind::kContainer:
            ReadLock(a_reference, *player, seen);
            ReadOwner(a_reference, seen);
            break;
        case Kind::kItem: {
            const auto* enchantable = base ? base->As<RE::TESEnchantableForm>() : nullptr;
            seen.enchanted = (enchantable && enchantable->formEnchanting) || a_reference.extraList.HasType(RE::ExtraDataType::kEnchantment);
            ReadOwner(a_reference, seen);
            break;
        }
        case Kind::kBook:
            if (auto* book = base->As<RE::TESObjectBOOK>()) {
                seen.read = book->IsRead();
                if (book->TeachesSpell()) {
                    auto* spell = book->GetSpell();
                    seen.spell = NameOf(spell);
                    seen.known = spell && player->HasSpell(spell);
                } else if (book->TeachesSkill()) {
                    seen.skill = SkillName(book->GetSkill());
                }
            }
            ReadOwner(a_reference, seen);
            break;
        case Kind::kPlant: {
            const auto* flora = base->As<RE::TESFlora>();
            const auto* tree = base->As<RE::TESObjectTREE>();
            seen.yields = NameOf(flora ? flora->produceItem : tree ? tree->produceItem : nullptr);
            seen.harvested = (a_reference.GetFormFlags() & RE::TESObjectREFR::RecordFlags::kHarvested) != 0;
            ReadOwner(a_reference, seen);
            break;
        }
        case Kind::kStation:
            seen.bench = BenchOf(*base->As<RE::TESFurniture>());
            ReadOwner(a_reference, seen);
            break;
        case Kind::kBed:
        case Kind::kActivator:
            ReadOwner(a_reference, seen);
            break;
        case Kind::kNone:
            break;
        }
        // Nothing nameless is described: a trigger, a marker.
        if (seen.name.empty()) {
            seen.kind = Kind::kNone;
        }
        return seen;
    }

    Core::Json Numbers(RE::TESObjectREFR& a_reference)
    {
        Core::Json numbers = Core::Json::array();
        auto*      base = a_reference.GetBaseObject();
        if (!base || KindOf(a_reference) != HudFacts::Kind::kItem && KindOf(a_reference) != HudFacts::Kind::kBook) {
            return numbers;
        }
        // The item's own numbers. The game's rollover, up close, shows them as the player would get them
        // (with perks and the player's skill), so they may change as the player walks up.
        if (const auto* weapon = base->As<RE::TESObjectWEAP>(); weapon && !weapon->IsStaff()) {
            numbers.push_back({ { "art", "damage" }, { "text", HudRules::Figure(weapon->GetAttackDamage(), 0) } });
        } else if (const auto* ammo = base->As<RE::TESAmmo>()) {
            numbers.push_back({ { "art", "damage" }, { "text", HudRules::Figure(ammo->GetRuntimeData().data.damage, 0) } });
        } else if (auto* armor = base->As<RE::TESObjectARMO>(); armor && armor->GetArmorRating() > 0.0f) {
            numbers.push_back({ { "art", "armor-rating" }, { "text", HudRules::Figure(armor->GetArmorRating(), 0) } });
        }
        numbers.push_back({ { "art", "weight" }, { "text", HudRules::Figure(base->GetWeight(), 1) } });
        numbers.push_back({ { "art", "value" }, { "text", HudRules::Figure(base->GetGoldValue(), 0) } });
        return numbers;
    }

    void Describe(RE::ObjectRefHandle a_reference)
    {
        g_described = a_reference;
    }

    RE::ObjectRefHandle Described()
    {
        return g_described;
    }
}
