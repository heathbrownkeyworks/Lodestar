#include "surfaces/console/Pick.h"

#include "surfaces/console/Model.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace Lodestar::Console::Pick
{
    namespace
    {
        std::string RefName(RE::TESObjectREFR* a_ref)
        {
            if (!a_ref) {
                return {};
            }
            if (const char* name = a_ref->GetDisplayFullName(); name && *name) {
                return name;
            }
            if (const auto* base = a_ref->GetBaseObject()) {
                if (const char* bname = base->GetName(); bname && *bname) {
                    return bname;
                }
                if (const char* edid = base->GetFormEditorID(); edid && *edid) {
                    return edid;
                }
                return std::string{ RE::FormTypeToString(base->GetFormType()) };
            }
            return "Reference";
        }

        const char* RefCategory(const RE::TESObjectREFR* a_ref)
        {
            if (!a_ref) {
                return "Other";
            }
            if (a_ref->IsPlayerRef()) {
                return "Player";
            }
            if (a_ref->As<RE::Actor>()) {
                return "Actor";
            }
            const auto* base = a_ref->GetBaseObject();
            if (!base) {
                return "Other";
            }
            switch (base->GetFormType()) {
            case RE::FormType::Container:
                return "Container";
            case RE::FormType::Door:
                return "Door";
            case RE::FormType::Activator:
            case RE::FormType::Furniture:
                return "Activator";
            case RE::FormType::Weapon:
            case RE::FormType::Armor:
            case RE::FormType::Book:
            case RE::FormType::AlchemyItem:
            case RE::FormType::Ingredient:
            case RE::FormType::Misc:
            case RE::FormType::KeyMaster:
            case RE::FormType::Ammo:
            case RE::FormType::Scroll:
            case RE::FormType::SoulGem:
                return "Item";
            default:
                return "Object";
            }
        }
        bool IsIgnoredPickLayer(RE::COL_LAYER a_layer)
        {
            switch (a_layer) {
            case RE::COL_LAYER::kTrigger:
            case RE::COL_LAYER::kNonCollidable:
            case RE::COL_LAYER::kCloudTrap:
            case RE::COL_LAYER::kPortal:
            case RE::COL_LAYER::kAcousticSpace:
            case RE::COL_LAYER::kActorZone:
            case RE::COL_LAYER::kProjectileZone:
            case RE::COL_LAYER::kGasTrap:
            case RE::COL_LAYER::kInvisibleWall:
            case RE::COL_LAYER::kAvoidBox:
            case RE::COL_LAYER::kCollisionBox:
            case RE::COL_LAYER::kCameraSphere:
            case RE::COL_LAYER::kDoorDetection:
            case RE::COL_LAYER::kConeProjectile:
            case RE::COL_LAYER::kSpellExplosion:
                return true;
            default:
                return false;
            }
        }
    }

    std::vector<Hit> RayPick(float a_nx, float a_ny)
    {
        std::vector<Hit> results;
        auto*            camera = RE::Main::WorldRootCamera();
        auto*            player = RE::PlayerCharacter::GetSingleton();
        auto*            cell = player ? player->GetParentCell() : nullptr;
        auto*            bhkWorld = cell ? cell->GetbhkWorld() : nullptr;
        if (!camera || !bhkWorld) {
            return results;
        }

        const auto* state = RE::BSGraphics::State::GetSingleton();
        const float screenW = state && state->screenWidth > 0 ? static_cast<float>(state->screenWidth) : 1920.0f;
        const float screenH = state && state->screenHeight > 0 ? static_cast<float>(state->screenHeight) : 1080.0f;

        const float nx = std::clamp(a_nx, 0.0f, 1.0f);
        const float ny = std::clamp(a_ny, 0.0f, 1.0f);

        auto castScreenRay = [&](float a_yNorm, RE::NiPoint3& a_orig, RE::NiPoint3& a_dir) -> bool {
            const auto px = static_cast<std::int32_t>(nx * screenW);
            const auto py = static_cast<std::int32_t>(a_yNorm * screenH);
            return camera->WindowPointToRay(px, py, a_orig, a_dir, screenW, screenH);
        };

        RE::NiPoint3 origin{};
        RE::NiPoint3 dir{};
        if (!castScreenRay(ny, origin, dir)) {
            return results;
        }

        // Verify Y orientation against NiCamera::WorldPtToScreenPt3 (bottom-up sy: top-left ny == 1 - sy).
        float              sx = 0.0f;
        float              sy = 0.0f;
        float              sz = 0.0f;
        const RE::NiPoint3 probe = origin + dir * 500.0f;
        if (camera->WorldPtToScreenPt3(probe, sx, sy, sz, 1e-5f)) {
            const float errDirect = std::abs((1.0f - sy) - ny);
            const float errFlipped = std::abs(sy - ny);
            if (errFlipped + 0.02f < errDirect) {
                castScreenRay(1.0f - ny, origin, dir);
            }
        }

        constexpr float    kMaxRange = 8192.0f;
        constexpr float    kMinCameraDist = 32.0f;
        const float        scale = RE::bhkWorld::GetWorldScale();
        const RE::NiPoint3 end = origin + dir * kMaxRange;

        using HitsBase = RE::hkArrayBase<RE::hkpWorldRayCastOutput>;
        RE::hkpAllRayHitCollector collector{};
        collector.hits._data = collector.hits.storage;
        collector.hits._size = 0;
        collector.hits._capacityAndFlags = static_cast<std::int32_t>(8u | HitsBase::kDontDeallocFlag);
        RE::bhkPickData           pick{};
        pick.rayInput.from = RE::hkVector4(origin.x * scale, origin.y * scale, origin.z * scale, 0.0f);
        pick.rayInput.to = RE::hkVector4(end.x * scale, end.y * scale, end.z * scale, 0.0f);
        pick.rayInput.enableShapeCollectionFilter = false;
        pick.ray = RE::hkVector4((end.x - origin.x) * scale, (end.y - origin.y) * scale, (end.z - origin.z) * scale, 0.0f);
        pick.allRayHitCollector = &collector;

        {
            RE::BSReadLockGuard lock(bhkWorld->worldLock);
            bhkWorld->PickObject(pick);
        }

        auto*      playerCam = RE::PlayerCamera::GetSingleton();
        const bool firstPerson = playerCam && playerCam->IsInFirstPerson();

        struct RawHit
        {
            RE::TESObjectREFR* ref;
            float              fraction;
            RE::COL_LAYER      layer;
        };
        const std::size_t rawHitCount = static_cast<std::size_t>(collector.hits.size());
        std::vector<RawHit> raw;
        raw.reserve(rawHitCount);

        for (const auto& hit : collector.hits) {
            if (!hit.rootCollidable) {
                continue;
            }
            const auto layer = hit.rootCollidable->broadPhaseHandle.collisionFilterInfo.GetCollisionLayer();
            if (IsIgnoredPickLayer(layer)) {
                continue;
            }
            const float dist = hit.hitFraction * kMaxRange;
            if (dist < kMinCameraDist) {
                continue;
            }
            auto* ref = RE::TESHavokUtilities::FindCollidableRef(*hit.rootCollidable);
            if (!ref || ref->IsDisabled() || ref->IsDeleted()) {
                continue;
            }
            if (ref->IsPlayerRef()) {
                // Never self-pick in first person; in third person, ignore the wide invisible character controller
                // capsule so clicking past the player's shoulder targets the NPC/object behind it.
                if (firstPerson || layer != RE::COL_LAYER::kBiped) {
                    continue;
                }
            }
            raw.push_back({ ref, hit.hitFraction, layer });
        }

        // Release any Havok heap allocation if PickObject grew collector.hits beyond its 8-slot inplace buffer.
        if (collector.hits._data &&
            (static_cast<std::uint32_t>(collector.hits._capacityAndFlags) & HitsBase::kDontDeallocFlag) == 0) {
            const auto cap = static_cast<std::int32_t>(
                static_cast<std::uint32_t>(collector.hits._capacityAndFlags) & HitsBase::kCapacityMask);
            if (auto* alloc = RE::hkContainerHeapAllocator::GetSingleton(); alloc && cap > 0) {
                alloc->BufFree(collector.hits._data, cap * static_cast<std::int32_t>(sizeof(RE::hkpWorldRayCastOutput)));
            }
            collector.hits._data = nullptr;
            collector.hits._size = 0;
            collector.hits._capacityAndFlags = 0;
        }

        std::ranges::sort(raw, [](const RawHit& a, const RawHit& b) { return a.fraction < b.fraction; });

        std::unordered_set<RE::FormID> seen;
        for (const auto& item : raw) {
            if (!item.ref || !seen.insert(item.ref->GetFormID()).second) {
                continue;
            }
            const auto handle = item.ref->GetHandle();
            if (handle) {
                results.push_back(Hit{ handle, item.fraction * kMaxRange });
            }
        }

        if (!results.empty()) {
            const auto topRef = results[0].handle.get();
            SKSE::log::info("[console] pick ({:.3f}, {:.3f}) -> {} hits (raw {}), selected {} [{:08X}] at {:.1f}u",
                nx, ny, results.size(), rawHitCount,
                topRef ? RefName(topRef.get()) : "?",
                topRef ? topRef->GetFormID() : 0u,
                results[0].distance);
        } else {
            SKSE::log::info("[console] pick ({:.3f}, {:.3f}) -> 0 hits (raw {})", nx, ny, collector.hits.size());
        }
        return results;
    }

    Core::Json NearbyRefs(float a_maxDistance, std::size_t a_limit)
    {
        Core::Json out = Core::Json::array();
        auto*      player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return out;
        }
        const auto playerPos = player->GetPosition();

        struct Entry
        {
            int                priority;  // 0 = crosshair, 1 = player, 2 = actor, 3 = interactive, 4 = other
            float              dist;
            RE::TESObjectREFR* ref;
            const char*        tag;
        };
        std::vector<Entry>             entries;
        std::unordered_set<RE::FormID> seen;

        // Crosshair target first if present
        if (auto* cross = RE::CrosshairPickData::GetSingleton()) {
            if (const auto target = cross->GetActiveTarget().get()) {
                if (seen.insert(target->GetFormID()).second) {
                    entries.push_back({ 0, playerPos.GetDistance(target->GetPosition()), target.get(), "Crosshair" });
                }
            }
        }

        // Player always included
        if (seen.insert(player->GetFormID()).second) {
            entries.push_back({ 1, 0.0f, player, "Player" });
        }

        // Loaded nearby references
        if (auto* tes = RE::TES::GetSingleton()) {
            tes->ForEachReferenceInRange(player, a_maxDistance, [&](RE::TESObjectREFR* a_ref) {
                if (!a_ref || a_ref->IsDisabled() || a_ref->IsDeleted()) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                if (!seen.insert(a_ref->GetFormID()).second) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const auto* base = a_ref->GetBaseObject();
                if (!base) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const auto ft = base->GetFormType();
                // Skip generic scenery clutter unless it has a name or is interactive
                const bool isActor = a_ref->As<RE::Actor>() != nullptr;
                const bool isInteractive = ft == RE::FormType::Container || ft == RE::FormType::Door ||
                                           ft == RE::FormType::Activator || ft == RE::FormType::Furniture ||
                                           ft == RE::FormType::Weapon || ft == RE::FormType::Armor ||
                                           ft == RE::FormType::Book || ft == RE::FormType::AlchemyItem ||
                                           ft == RE::FormType::Misc || ft == RE::FormType::KeyMaster;
                if (!isActor && !isInteractive) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const float dist = playerPos.GetDistance(a_ref->GetPosition());
                entries.push_back({ isActor ? 2 : 3, dist, a_ref, RefCategory(a_ref) });
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }

        std::ranges::sort(entries, [](const Entry& a, const Entry& b) {
            if (a.priority != b.priority) {
                return a.priority < b.priority;
            }
            return a.dist < b.dist;
        });

        const std::size_t n = (std::min)(entries.size(), a_limit);
        for (std::size_t i = 0; i < n; ++i) {
            auto*       ref = entries[i].ref;
            const auto* base = ref->GetBaseObject();
            const auto* file = ref->GetFile(-1);
            out.push_back({
                { "id", Model::FormatFormId(ref->GetFormID()) },
                { "baseId", base ? Model::FormatFormId(base->GetFormID()) : "" },
                { "name", RefName(ref) },
                { "category", entries[i].tag },
                { "type", base ? std::string{ RE::FormTypeToString(base->GetFormType()) } : "REFR" },
                { "distance", std::round(entries[i].dist / 70.0f * 10.0f) / 10.0f },  // ~meters (70 units ~= 1m)
                { "mod", file ? std::string{ file->GetFilename() } : std::string{} },
            });
        }
        return out;
    }
}
