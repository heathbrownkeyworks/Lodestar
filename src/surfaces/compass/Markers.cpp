#include "surfaces/compass/Markers.h"

#include "core/QuestWords.h"

// The facts here (IDs, offsets, the manager's layout, the quest stub, how a walled city's places are let in) are
// Compass Navigation Overhaul's, by alexsylex, MIT: docs/design/14-compass-hooks.md says where each comes from.
// The code is Lodestar's own.
namespace Lodestar::Compass::Markers
{
    namespace
    {
        // ---- The game, AE 1.6.1130 to 1.7.104 (docs/design/14-compass-hooks.md §3) ------------------------------

        constexpr REL::ID        kAddMarker{ 51728 };  // HUDMarkerManager::AddMarker
        constexpr REL::ID        kUpdateQuests{ 51691 };
        constexpr std::ptrdiff_t kQuestCall = 0x180;  // its call to AddMarker, made with the quest target in rbx
        constexpr REL::ID        kUpdateLocations{ 51744 };
        constexpr std::ptrdiff_t kLocationCall = 0x473;
        constexpr std::ptrdiff_t kWorldCalls[] = { 0x13C, 0x24B };  // its two calls to TESObjectREFR::GetWorldspace
        constexpr REL::ID        kHudMessage{ 51612 };  // HUDMenu::ProcessMessage
        constexpr std::ptrdiff_t kEnemyCall = 0x1735;   // from 1.6.1130: 0x1695 before
        constexpr REL::ID        kCompassUpdate{ 51668 };
        constexpr std::ptrdiff_t kPlayerSetCall = 0xAE;  // SetMarkers is inlined here on AE
        constexpr REL::ID        kManager{ 406154 };    // the HUDMarkerManager itself (data, not a pointer to it)
        constexpr REL::ID        kFrames{ 406118 };     // the first frame of each kind of marker icon

        const REL::Version kOldest{ 1, 6, 1130, 0 };
        const REL::Version kNewest{ 1, 7, 104, 0 };

        // The two members of the game's HUDMarkerManager that are read.
        struct Manager
        {
            std::uint8_t  slots[0x14B8];        // 49 markers' data, their places and the location list
            float         sqRadiusToAddLocation;  // 14B8
            std::uint32_t currentMarkerIndex;     // 14BC: the slots filled so far in this update
        };
        static_assert(offsetof(Manager, currentMarkerIndex) == 0x14BC);

        struct IconFrames
        {
            std::uint32_t quest;
            std::uint32_t questDoor;
            std::uint32_t playerSet;
            std::uint32_t enemy;
            std::uint32_t location;
            std::uint32_t undiscoveredLocation;
        };

        using AddFn = bool (*)(Manager*, void*, RE::NiPoint3*, const RE::RefHandle&, std::uint32_t);
        using WorldFn = RE::TESWorldSpace* (*)(const RE::TESObjectREFR*);

        AddFn                 g_addQuest = nullptr;
        AddFn                 g_addLocation = nullptr;
        AddFn                 g_addEnemy = nullptr;
        AddFn                 g_addPlayerSet = nullptr;
        WorldFn               g_world = nullptr;
        bool                  g_installed = false;
        bool                  g_tried = false;
        std::atomic<bool>     g_recording = false;
        std::atomic<bool>     g_inside = true;
        std::mutex            g_lock;
        std::vector<Detail>   g_details;  // by the slot each marker took in this update

        // Cached marker text/identity (ref FormID + frame + quest target ptr) so quest objective walks and
        // alias text fills do not repeat every frame for static markers; refreshed every second.
        using Clock = std::chrono::steady_clock;
        struct CacheKey
        {
            RE::FormID     form = 0;
            std::uint32_t  frame = 0;
            std::uintptr_t target = 0;

            bool operator==(const CacheKey&) const = default;
            auto operator<=>(const CacheKey&) const = default;
        };
        struct CachedDetail
        {
            std::uint32_t     id = 0;
            Kind              kind = Kind::kOther;
            std::string       name;
            std::string       objective;
            Clock::time_point at;
        };
        constexpr auto                   kCacheTtl = std::chrono::seconds(1);
        constexpr std::size_t            kCacheMax = 256;
        std::map<CacheKey, CachedDetail> g_cache;  // under g_lock

        Manager* TheManager() { return reinterpret_cast<Manager*>(kManager.address()); }

        // ---- What a marker is ------------------------------------------------------------------------------------

        // Where a reference stands on its worldspace's map, so a place in a walled city and the player outside it
        // are measured on the same ground (the worldspace's ONAM offset and scale).
        RE::NiPoint3 OnMap(const RE::TESObjectREFR& a_ref)
        {
            RE::NiPoint3 at = a_ref.GetPosition();
            if (const auto* world = a_ref.GetWorldspace()) {
                const auto& offset = world->worldMapOffsetData;
                if (offset.mapScale != 0.0f) {
                    at.x += offset.mapOffsetX * offset.mapScale;
                    at.y += offset.mapOffsetY * offset.mapScale;
                    at.z += offset.mapOffsetZ * offset.mapScale;
                }
            }
            return at;
        }

        void Measure(const RE::TESObjectREFR& a_ref, Detail& a_detail)
        {
            const auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            const RE::NiPoint3 from = OnMap(*player);
            const RE::NiPoint3 to = OnMap(a_ref);
            a_detail.distance = from.GetDistance(to);
            a_detail.rise = to.z - from.z;
        }

        std::string MapName(const RE::TESObjectREFR& a_ref)
        {
            const auto* extra = a_ref.extraList.GetByType<RE::ExtraMapMarker>();
            const char* name = extra && extra->mapData ? extra->mapData->locationName.GetFullName() : nullptr;
            return name ? name : "";
        }

        // Who or where a reference is: a map marker's place, else its own name.
        std::string NameOf(RE::TESObjectREFR& a_ref)
        {
            if (std::string place = MapName(a_ref); !place.empty()) {
                return place;
            }
            const char* name = a_ref.GetDisplayFullName();
            return name ? name : "";
        }

        // Where a door leads: the cell on its far side, or that cell's worldspace.
        std::string Beyond(RE::TESObjectREFR& a_door)
        {
            const auto linked = a_door.extraList.GetTeleportLinkedDoor().get();
            const auto* cell = linked ? linked->GetParentCell() : nullptr;
            if (const char* name = cell ? cell->GetFullName() : nullptr; name && *name) {
                return name;
            }
            const auto* world = linked ? linked->GetWorldspace() : nullptr;
            const char* name = world ? world->GetFullName() : nullptr;
            return name ? name : "";
        }

        // The objective that lists a_target among its targets, newest first, as the game shows them.
        const RE::BGSQuestObjective* ObjectiveFor(const RE::TESQuestTarget* a_target)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !a_target) {
                return nullptr;
            }
            const auto& shown = player->GetObjectives();
            for (auto at = shown.size(); at-- > 0;) {
                const auto* objective = shown[at].Objective;
                for (std::uint32_t i = 0; objective && objective->targets && i < objective->numTargets; ++i) {
                    if (objective->targets[i] == a_target) {
                        return objective;
                    }
                }
            }
            return nullptr;
        }

        // ---- Recording -------------------------------------------------------------------------------------------

        // Adds the marker as the game would, and records what it is against the slot it took. A marker the game
        // already had (two objectives on one target) takes no slot and keeps the first's detail.
        template <class Describe>
        bool Add(AddFn a_next, Manager* a_manager, void* a_data, RE::NiPoint3* a_pos, const RE::RefHandle& a_handle, std::uint32_t a_frame,
            std::uintptr_t a_targetKey, Describe&& a_describe)
        {
            const std::uint32_t before = a_manager->currentMarkerIndex;
            const bool          added = a_next(a_manager, a_data, a_pos, a_handle, a_frame);
            if (!added || !g_recording) {
                return added;
            }
            const std::uint32_t after = a_manager->currentMarkerIndex;
            if (after != before + 1) {
                return added;
            }
            std::scoped_lock lock(g_lock);
            // The slots before this one are this update's: any kept beyond it are an earlier update's, and any
            // missing were taken by a path no hook sees.
            g_details.resize(before);
            Detail detail;
            if (const auto ref = RE::TESObjectREFR::LookupByHandle(a_handle)) {
                const auto     now = Clock::now();
                const CacheKey key{ ref->GetFormID(), a_frame, a_targetKey };
                const auto     cached = g_cache.find(key);
                if (cached != g_cache.end() && now - cached->second.at < kCacheTtl) {
                    detail.id = cached->second.id;
                    detail.kind = cached->second.kind;
                    detail.name = cached->second.name;
                    detail.objective = cached->second.objective;
                } else {
                    detail.id = ref->GetFormID();
                    a_describe(*ref, detail);
                    if (g_cache.size() >= kCacheMax) {
                        g_cache.clear();
                    }
                    g_cache[key] = { detail.id, detail.kind, detail.name, detail.objective, now };
                }
                Measure(*ref, detail);
            }
            g_details.push_back(std::move(detail));
            return added;
        }

        // The quest's call: the stub below hands on the game's rbx, which points at the quest target.
        bool AddQuest(Manager* a_manager, void* a_data, RE::NiPoint3* a_pos, const RE::RefHandle& a_handle, std::uint32_t a_frame,
            RE::TESQuestTarget** a_target)
        {
            const auto targetKey = a_target ? reinterpret_cast<std::uintptr_t>(*a_target) : 0u;
            return Add(g_addQuest, a_manager, a_data, a_pos, a_handle, a_frame, targetKey, [&](RE::TESObjectREFR& a_ref, Detail& a_detail) {
                const auto* frames = reinterpret_cast<const IconFrames*>(kFrames.address());
                const bool  door = a_frame == frames->questDoor;
                a_detail.kind = door ? Kind::kQuestDoor : Kind::kQuest;
                a_detail.name = door ? Beyond(a_ref) : NameOf(a_ref);
                const auto* objective = a_target ? ObjectiveFor(*a_target) : nullptr;
                if (auto* quest = objective ? objective->ownerQuest : nullptr) {
                    // One id for each objective and target: an objective with two targets, or a quest marker
                    // and its door, are two markers to face.
                    a_detail.id = a_ref.GetFormID() ^ ((quest->GetFormID() * 0x9E3779B1u) + (static_cast<std::uint32_t>(objective->index) << 16));
                    if (auto words = Core::FilledObjective(*quest, objective->displayText.c_str())) {
                        a_detail.objective = std::move(*words);
                    }
                }
            });
        }

        bool AddLocation(Manager* a_manager, void* a_data, RE::NiPoint3* a_pos, const RE::RefHandle& a_handle, std::uint32_t a_frame)
        {
            // A walled city's place let in from outside (OutsideWorld below) is held to the game's own radius,
            // measured on the map, as the game measures the places of the player's own worldspace.
            const auto  ref = RE::TESObjectREFR::LookupByHandle(a_handle);
            const auto* player = RE::PlayerCharacter::GetSingleton();
            if (ref && player && ref->GetWorldspace() != player->GetWorldspace()) {
                const RE::NiPoint3 from = OnMap(*player);
                const RE::NiPoint3 to = OnMap(*ref);
                if (from.GetSquaredDistance(to) > a_manager->sqRadiusToAddLocation) {
                    return false;
                }
            }
            return Add(g_addLocation, a_manager, a_data, a_pos, a_handle, a_frame, 0u, [](RE::TESObjectREFR& a_ref, Detail& a_detail) {
                const auto* extra = a_ref.extraList.GetByType<RE::ExtraMapMarker>();
                const bool  found = extra && extra->mapData && extra->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo);
                a_detail.kind = found ? Kind::kLocation : Kind::kUndiscovered;
                a_detail.name = MapName(a_ref);
            });
        }

        bool AddEnemy(Manager* a_manager, void* a_data, RE::NiPoint3* a_pos, const RE::RefHandle& a_handle, std::uint32_t a_frame)
        {
            return Add(g_addEnemy, a_manager, a_data, a_pos, a_handle, a_frame, 0u, [](RE::TESObjectREFR& a_ref, Detail& a_detail) {
                a_detail.kind = Kind::kEnemy;
                const char* name = a_ref.GetDisplayFullName();
                a_detail.name = name ? name : "";
            });
        }

        bool AddPlayerSet(Manager* a_manager, void* a_data, RE::NiPoint3* a_pos, const RE::RefHandle& a_handle, std::uint32_t a_frame)
        {
            return Add(g_addPlayerSet, a_manager, a_data, a_pos, a_handle, a_frame, 0u, [](RE::TESObjectREFR&, Detail& a_detail) {
                a_detail.kind = Kind::kPlayerSet;
                a_detail.name = "Custom marker";
            });
        }

        // The location loop asks each map marker's worldspace and passes over those not the player's. A walled
        // city's worldspace, seen from the open world it stands in, is answered as the player's, so the game adds
        // its places like any other.
        RE::TESWorldSpace* OutsideWorld(const RE::TESObjectREFR* a_marker)
        {
            RE::TESWorldSpace* world = g_world(a_marker);
            if (!g_inside || !world) {
                return world;
            }
            const auto* player = RE::PlayerCharacter::GetSingleton();
            RE::TESWorldSpace* here = player ? player->GetWorldspace() : nullptr;
            if (here && here != world && !here->parentWorld && world->parentWorld == here) {
                return here;
            }
            return world;
        }

        // ---- Patching --------------------------------------------------------------------------------------------

        // Where the 5-byte call at a_at goes, or 0 when it is no call.
        std::uintptr_t CallTarget(std::uintptr_t a_at)
        {
            const auto* bytes = reinterpret_cast<const std::uint8_t*>(a_at);
            if (bytes[0] != 0xE8) {
                return 0;
            }
            std::int32_t offset;
            std::memcpy(&offset, bytes + 1, sizeof(offset));
            return a_at + 5 + offset;
        }

        std::string Where(std::uintptr_t a_at) { return std::format("+{:X}", a_at - REL::Module::get().base()); }

        // The stub the quest's call is turned into: it puts the game's rbx (the quest target) where a sixth
        // argument goes, calls AddQuest, and goes back to just after the call it replaced.
        //   mov [rsp+28h], rbx / call [rip+2] / jmp +8 / dq AddQuest / jmp [rip] / dq back
        void* QuestStub(std::uintptr_t a_back)
        {
            std::array<std::uint8_t, 5 + 6 + 2 + 8 + 6 + 8> code{ 0x48, 0x89, 0x5C, 0x24, 0x28, 0xFF, 0x15, 0x02, 0x00, 0x00, 0x00,
                0xEB, 0x08 };
            const auto handler = reinterpret_cast<std::uintptr_t>(&AddQuest);
            std::memcpy(code.data() + 13, &handler, 8);
            constexpr std::uint8_t kJump[] = { 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };
            std::memcpy(code.data() + 21, kJump, sizeof(kJump));
            std::memcpy(code.data() + 27, &a_back, 8);
            void* stub = SKSE::GetTrampoline().allocate(code.size());
            std::memcpy(stub, code.data(), code.size());
            return stub;
        }
    }

    // Five calls and a branch of 14 bytes each, and the quest's stub, with room to spare.
    std::size_t Room() { return 7 * 14 + 64; }

    bool Install()
    {
        if (g_tried) {
            return g_installed;
        }
        g_tried = true;
        const auto refuse = [](std::string_view a_why) {
            SKSE::log::warn("[compass] marker details are off: {}. The compass works without names and distances", a_why);
            return false;
        };
        if (!REL::Module::IsAE()) {
            return refuse("they are known on Skyrim AE only");
        }
        if (const auto version = REL::Module::get().version(); version < kOldest || version > kNewest) {
            return refuse(std::format("Lodestar knows the marker manager of 1.6.1130 to 1.7.104, and this is {}", version.string()));
        }
        if (REX::W32::GetModuleHandleW(L"CompassNavigationOverhaul.dll")) {
            return refuse("Compass Navigation Overhaul is loaded, and holds the same places");
        }

        // Every place is checked before any is patched. Each AddMarker call site chains to its
        // prior 0xE8 target so earlier SKSE write_call<5> hooks (e.g. ScrabsPapyrusExtender) keep working.
        const auto&          module = REL::Module::get();
        const std::uintptr_t imageBase = module.base();
        std::uintptr_t       imageEnd = imageBase;
        for (std::size_t i = 0; i < REL::Segment::total; ++i) {
            const auto seg = module.segment(static_cast<REL::Segment::Name>(i));
            if (seg.size() > 0) {
                imageEnd = (std::max)(imageEnd, seg.address() + seg.size());
            }
        }

        const std::uintptr_t add = kAddMarker.address();
        const std::uintptr_t quest = kUpdateQuests.address() + kQuestCall;
        const std::uintptr_t location = kUpdateLocations.address() + kLocationCall;
        const std::uintptr_t enemy = kHudMessage.address() + kEnemyCall;
        const std::uintptr_t playerSet = kCompassUpdate.address() + kPlayerSetCall;
        struct AddSite
        {
            std::uintptr_t at;
            const char*    what;
            AddFn*         next;
            std::uintptr_t target = 0;
        };
        AddSite sites[] = {
            { quest, "the quest markers' call", &g_addQuest },
            { location, "the places' call", &g_addLocation },
            { enemy, "the enemies' call", &g_addEnemy },
            { playerSet, "the custom marker's call", &g_addPlayerSet },
        };
        for (auto& site : sites) {
            site.target = CallTarget(site.at);
            if (!IsChainableCallTarget(site.target, add, imageBase, imageEnd)) {
                return refuse(std::format("{} at {} is not a call to AddMarker Lodestar can chain (another mod may hold it)", site.what,
                    Where(site.at)));
            }
        }
        const std::uintptr_t world[] = { kUpdateLocations.address() + kWorldCalls[0], kUpdateLocations.address() + kWorldCalls[1] };
        const std::uintptr_t worldFn = CallTarget(world[0]);
        if (worldFn == 0 || CallTarget(world[1]) != worldFn) {
            return refuse(std::format("the places' worldspace calls at {} and {} are not as Lodestar knows them", Where(world[0]),
                Where(world[1])));
        }

        for (const auto& site : sites) {
            *site.next = reinterpret_cast<AddFn>(site.target);
        }
        g_world = reinterpret_cast<WorldFn>(worldFn);
        auto& trampoline = SKSE::GetTrampoline();
        trampoline.write_branch<5>(quest, QuestStub(quest + 5));
        trampoline.write_call<5>(location, &AddLocation);
        trampoline.write_call<5>(enemy, &AddEnemy);
        trampoline.write_call<5>(playerSet, &AddPlayerSet);
        trampoline.write_call<5>(world[0], &OutsideWorld);
        trampoline.write_call<5>(world[1], &OutsideWorld);
        g_installed = true;
        const auto tag = [add](const AddSite& a_site) {
            return a_site.target == add ? Where(a_site.at) : std::format("{} (chained)", Where(a_site.at));
        };
        SKSE::log::info("[compass] marker details: the marker manager's calls are hooked (quests {}, places {}, enemies {}, custom {})",
            tag(sites[0]), tag(sites[1]), tag(sites[2]), tag(sites[3]));
        return true;
    }

    void SetRecording(bool a_on)
    {
        g_recording = a_on && g_installed;
        if (!a_on) {
            std::scoped_lock lock(g_lock);
            g_details.clear();
            g_cache.clear();
        }
    }

    void SetInside(bool a_on) { g_inside = a_on; }

    std::vector<Detail> Take()
    {
        if (!g_recording) {
            return {};
        }
        std::scoped_lock    lock(g_lock);
        std::vector<Detail> details = g_details;
        // A slot no hook saw (a marker some other path added) has no detail, but keeps its place.
        if (const auto* manager = TheManager(); manager->currentMarkerIndex > details.size()) {
            details.resize(manager->currentMarkerIndex);
        }
        return details;
    }

    void Reset()
    {
        std::scoped_lock lock(g_lock);
        g_details.clear();
        g_cache.clear();
    }
}
