#include "surfaces/map/Paper.h"

#include "surfaces/map/PaperRules.h"
#include "surfaces/map/PaperTable.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace Lodestar::Map::Paper
{
    namespace
    {
        // A paper map is a flat picture laid in the world high over the land, in the worldspace's coarsest
        // terrain LOD mesh (meshes\terrain\<world>\<world>.32.X.Y.btr). Every map made for FWMF lays its
        // picture at this height and ships textures\terrain\<world>\back.dds, the ground round the picture's
        // edge, which no other mod has: that file says a worldspace has a paper map.
        constexpr float            kPaperHeight = 180000.0f;
        constexpr std::string_view kBack = "back.dds";

        constexpr const char* kFwmfPlugin = "FWMF for Fantasy Paper Maps.esp";
        constexpr const wchar_t* kFwmfMarkers = L"FlatMapMarkersSSE.dll";
        constexpr RE::FormID     kMapWeather = 0x000A6858;  // WorldMapWeather

        // FWMF's [MapMenu] settings (its "FWMF for Fantasy Paper Maps.ini"): the camera held nearly straight down,
        // no zoom over the mountains, faster zoom and pan, and the depth blur kept off the paper. Set only while
        // a paper map is open: a worldspace with the game's own 3D map keeps the game's settings (FWMF sets them
        // for every map, and Baka World Map Speed exists to slow its pan down again in Markarth and Skuldafn).
        struct IniValue
        {
            const char* name;
            float       value;
        };
        constexpr IniValue kIni[] = {
            { "fMapZoomMouseSpeed:MapMenu", 60.0f },
            { "fMapLookGamepadSpeed:MapMenu", 1.5f },
            { "fMapMoveKeyboardSpeed:MapMenu", 0.04f },
            { "fMapWorldZoomSpeed:MapMenu", 0.1f },
            { "fMapWorldMaxPanSpeed:MapMenu", 80000.0f },
            { "fWorldMapDepthBlurScale:MapMenu", 1.7f },
            { "fWorldMapMaximumDepthBlur:MapMenu", 5.0f },
            { "fWorldMapFocalDepth:MapMenu", 257000.0f },
            { "fWorldMapNearDepthBlurScale:MapMenu", 0.0f },
            { "fMapLookMouseSpeed:MapMenu", 3.0f },
            { "fMapWorldMaxPitch:MapMenu", 20.0f },
            { "fMapWorldMinPitch:MapMenu", 0.0f },
            { "fMapWorldYawRange:MapMenu", 10.0f },
            { "fMapWorldHeightAdjustmentForce:MapMenu", 0.0f },
        };

        // The map draws terrain LOD 32 only while this is 32; at 16 it loads LOD 16 and the paper is not drawn.
        constexpr const char*   kLockedLod = "uLockedTerrainLOD:MapMenu";
        constexpr std::uint32_t kLockedLodValue = 32;

        // Where the world map projects each marker onto the screen: a call in the map menu's marker update to
        // the map camera's WorldPtToScreenPt3. FlatMapMarkersSSE (AE) calls in at the same place: read from
        // its DLL, since its source is not published. Skyrim AE only: FlatMapMarkersSSE has no SE address
        // either, and no SE executable was at hand to find one. Where the markers cannot be lifted they would
        // lie hidden under the paper, so there Lodestar leaves the map as the game's own.
        constexpr REL::ID          kMarkerUpdateAE{ 53111 };
        constexpr std::ptrdiff_t   kProjectCallAE = 0x21F;
        constexpr REL::ID          kWorldPtToScreenPt3MemberAE{ 70639 };
        constexpr REL::ID          kWorldPtToScreenPt3StaticAE{ 70640 };
        const REL::Version         kOldestAE{ 1, 6, 1130, 0 };

        HMODULE g_standIn = nullptr;  // Lodestar's FlatMapMarkersSSE.dll, once Announce has loaded it

        // FWMF's own marker DLL is loaded (Lodestar's stand-in of the same name is not FWMF).
        bool FwmfLoaded()
        {
            const HMODULE markers = GetModuleHandleW(kFwmfMarkers);
            return markers && markers != g_standIn;
        }

        // The folder Lodestar.dll was loaded from (SKSE\Plugins).
        std::filesystem::path OwnFolder()
        {
            HMODULE self = nullptr;
            if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                    reinterpret_cast<LPCWSTR>(&OwnFolder), &self)) {
                return {};
            }
            std::wstring path(MAX_PATH, L'\0');
            DWORD        length = 0;
            while ((length = GetModuleFileNameW(self, path.data(), static_cast<DWORD>(path.size()))) == path.size()) {
                path.resize(path.size() * 2);
            }
            path.resize(length);
            return std::filesystem::path(path).parent_path();
        }

        std::unordered_set<RE::TESWorldSpace*> g_paper;          // worldspaces with a paper map. Written once, at load
        std::atomic_bool                       g_resolve{ false };  // the map opened: which worldspace it shows is not known yet
        std::atomic_bool                       g_lift{ false };     // the open map is paper: its markers are lifted onto it
        float                                  g_gameValues[std::size(kIni)]{};  // kIni's settings as the game had them
        std::mutex                             g_settingsLock;
        bool                                   g_paperSettings = false;          // kIni's values are the ones set now

        std::string Lower(std::string_view a_text)
        {
            std::string out{ a_text };
            std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return out;
        }

        // The worldspace whose map a_world shows: its parent's, for as long as it uses its parent's map.
        RE::TESWorldSpace* MapWorld(RE::TESWorldSpace* a_world)
        {
            while (a_world && a_world->parentWorld && a_world->parentUseFlags.any(RE::TESWorldSpace::ParentUseFlag::kUseMapData)) {
                a_world = a_world->parentWorld;
            }
            return a_world;
        }

        bool HasPaper(const RE::TESWorldSpace* a_world)
        {
            const char* id = a_world ? a_world->GetFormEditorID() : nullptr;
            if (!id || !*id) {
                return false;
            }
            RE::BSResourceNiBinaryStream file{ std::format("textures\\terrain\\{}\\{}", Lower(id), kBack) };
            return file.good();
        }

        // ---- The markers --------------------------------------------------------------------------------

        void UsePaperSettings(bool a_paper);
        void ApplyWeather();

        bool ProjectThunk(RE::NiCamera* a_camera, const RE::NiPoint3& a_point, float& a_x, float& a_y, float& a_z, float a_zeroTolerance);
        REL::Relocation<decltype(&ProjectThunk)> g_project;

        // The open map's worldspace and whether it is paper: its markers lifted and FWMF's settings used, or not.
        // a_why says who asked, for the log.
        void Resolve(RE::TESWorldSpace* a_shown, std::string_view a_why)
        {
            auto* shown = MapWorld(a_shown);
            g_lift = shown && g_paper.contains(shown);
            UsePaperSettings(g_lift);
            SKSE::log::info("[paper] the map shows {} ({}): {}", shown ? shown->GetFormEditorID() : "no worldspace", a_why,
                g_lift ? "paper, its markers lifted onto it" : "the game's own map and settings");
        }

        // Lifts the marker onto the paper before the camera projects it: the game places it on the land, far
        // under the paper, which hides it there and shifts it as the camera moves.
        bool ProjectThunk(RE::NiCamera* a_camera, const RE::NiPoint3& a_point, float& a_x, float& a_y, float& a_z, float a_zeroTolerance)
        {
            if (g_resolve.exchange(false)) {
                auto* ui = RE::UI::GetSingleton();
                const auto menu = ui ? ui->GetMenu<RE::MapMenu>() : nullptr;
                Resolve(menu ? menu->GetRuntimeData2()->worldSpace : nullptr, "its first marker");
            }
            if (g_lift) {
                RE::NiPoint3 lifted = a_point;
                lifted.z = kPaperHeight;
                return g_project(a_camera, lifted, a_x, a_y, a_z, a_zeroTolerance);
            }
            return g_project(a_camera, a_point, a_x, a_y, a_z, a_zeroTolerance);
        }

        class Ear final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event || a_event->menuName != RE::MapMenu::MENU_NAME) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->opening) {
                    // The settings are wanted before the camera first moves, and a map with no markers never
                    // reaches ProjectThunk: so a first guess from the player's worldspace (none indoors), made
                    // right again by the map's own worldspace at its first marker.
                    auto* player = RE::PlayerCharacter::GetSingleton();
                    if (auto* world = player ? player->GetWorldspace() : nullptr) {
                        Resolve(world, "the player's worldspace");
                    }
                    g_resolve = true;
                    // The map's weather put back as the paper wants it, on the game thread (this event may come
                    // on another on AE).
                    SKSE::GetTaskInterface()->AddTask([] { ApplyWeather(); });
                } else {
                    g_resolve = false;
                    g_lift = false;
                    UsePaperSettings(false);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        Ear g_ear;

        // Verifies that an internal call target inside SkyrimSE.exe is NiCamera::WorldPtToScreenPt3:
        // either the member overload (AE ID 70639, called directly by the map menu and inlining the
        // projection math on AE 1.6.1170), the static overload (AE ID 70640), or a short wrapper that
        // calls/tail-jumps to either.
        bool IsWorldPtToScreenPt3(std::uintptr_t a_fn, std::uintptr_t a_memberProj, std::uintptr_t a_staticProj,
            std::uintptr_t a_textStart, std::uintptr_t a_textEnd)
        {
            if (a_fn == a_memberProj || a_fn == a_staticProj) {
                return true;
            }
            if (a_fn < a_textStart || a_fn >= a_textEnd || a_textEnd - a_fn < 5) {
                return false;
            }
            const auto*       bytes = reinterpret_cast<const std::uint8_t*>(a_fn);
            const std::size_t limit = (std::min)(std::size_t{ 128 }, static_cast<std::size_t>(a_textEnd - a_fn));
            for (std::size_t offset = 0; offset + 5 <= limit; ++offset) {
                const std::uint8_t op = bytes[offset];
                if (op != 0xE8 && op != 0xE9) {
                    continue;
                }
                std::int32_t disp = 0;
                std::memcpy(&disp, bytes + offset + 1, sizeof(disp));
                const std::uintptr_t callee = a_fn + offset + 5 + disp;
                if (callee == a_memberProj || callee == a_staticProj) {
                    return true;
                }
            }
            return false;
        }

        // The call the markers are lifted at, or 0 where Lodestar does not know it.
        std::uintptr_t MarkerCall()
        {
            if (!REL::Module::IsAE()) {
                SKSE::log::warn("[paper] the markers can be lifted onto the paper on Skyrim AE only: on this runtime the world map stays the game's own");
                return 0;
            }
            const auto& module = REL::Module::get();
            if (const auto version = module.version(); version < kOldestAE) {
                SKSE::log::warn("[paper] Lodestar knows the map marker update from AE {} on, and this is {}: the world map stays the game's own",
                    kOldestAE.string(), version.string());
                return 0;
            }
            const std::uintptr_t imageBase = module.base();
            std::uintptr_t       imageEnd = imageBase;
            for (std::size_t i = 0; i < REL::Segment::total; ++i) {
                const auto seg = module.segment(static_cast<REL::Segment::Name>(i));
                if (seg.size() > 0) {
                    imageEnd = (std::max)(imageEnd, seg.address() + seg.size());
                }
            }
            const auto           textSeg = module.segment(REL::Segment::textx);
            const std::uintptr_t textStart = textSeg.address();
            const std::uintptr_t textEnd = textStart + textSeg.size();
            const std::uintptr_t at = kMarkerUpdateAE.address() + kProjectCallAE;
            if (at < textStart || at >= textEnd || textEnd - at < 5 || *reinterpret_cast<const std::uint8_t*>(at) != 0xE8) {
                SKSE::log::error("[paper] the map menu's marker update is not as Lodestar knows it (no call at +{:X}): the world map stays the game's own",
                    at - imageBase);
                return 0;
            }
            std::int32_t rel = 0;
            std::memcpy(&rel, reinterpret_cast<const std::uint8_t*>(at) + 1, sizeof(rel));
            const std::uintptr_t target = at + 5 + rel;
            const bool           external = imageEnd > imageBase && (target < imageBase || target >= imageEnd);
            if (!external &&
                !IsWorldPtToScreenPt3(target, kWorldPtToScreenPt3MemberAE.address(), kWorldPtToScreenPt3StaticAE.address(), textStart, textEnd)) {
                SKSE::log::error(
                    "[paper] the call at +{:X} targets +{:X}, not NiCamera::WorldPtToScreenPt3: the world map stays the game's own",
                    at - imageBase, target - imageBase);
                return 0;
            }
            return at;
        }

        void LiftMarkers(std::uintptr_t a_at)
        {
            g_project = SKSE::GetTrampoline().write_call<5>(a_at, ProjectThunk);
            RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(&g_ear);
            SKSE::log::info("[paper] map markers are lifted onto the paper (hook at +{:X})", a_at - REL::Module::get().base());
        }

        // ---- The worldspaces ----------------------------------------------------------------------------

        // True when Tamriel has its own Dayspring Canyon fast-travel marker (e.g. Atlas Map Markers or a
        // standalone Dayspring Canyon marker mod). Without one, detaching DLC1HunterHQWorld from Tamriel
        // would hide Fort Dawnguard from the Skyrim world map for vanilla Dawnguard players.
        bool HasDayspringTamrielMarker(RE::TESDataHandler& a_data, const RE::TESWorldSpace* a_tamriel)
        {
            if (a_data.LookupLoadedModByName("atlas map markers.esp")) {
                return true;
            }
            if (!a_tamriel || !a_tamriel->persistentCell) {
                return false;
            }
            constexpr float kEntranceX = 200108.0f;
            constexpr float kEntranceY = -108165.0f;
            constexpr float kNearRadiusSq = 3000.0f * 3000.0f;
            bool            found = false;
            a_tamriel->persistentCell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
                if (!a_ref || a_ref->IsDisabled() || a_ref->IsDeleted()) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const auto* extra = a_ref->extraList.GetByType<RE::ExtraMapMarker>();
                if (!extra || !extra->mapData) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                if (const char* name = extra->mapData->locationName.GetFullName(); name && *name) {
                    if (Lower(name).find("dayspring") != std::string::npos) {
                        found = true;
                        return RE::BSContainer::ForEachResult::kStop;
                    }
                }
                const auto  pos = a_ref->GetPosition();
                const float dx = pos.x - kEntranceX;
                const float dy = pos.y - kEntranceY;
                if (dx * dx + dy * dy <= kNearRadiusSq) {
                    found = true;
                    return RE::BSContainer::ForEachResult::kStop;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            return found;
        }

        void SetWorlds(RE::TESDataHandler& a_data)
        {
            std::unordered_map<std::string, RE::TESWorldSpace*> byId;
            for (auto* world : a_data.GetFormArray<RE::TESWorldSpace>()) {
                const char* id = world ? world->GetFormEditorID() : nullptr;
                if (id && *id) {
                    byId.emplace(Lower(id), world);
                }
                if (HasPaper(world)) {
                    g_paper.insert(world);
                    SKSE::log::info("[paper] {} has a paper map", id);
                }
            }

            const auto  tamrielIt = byId.find("tamriel");
            const auto* tamriel = tamrielIt != byId.end() ? tamrielIt->second : nullptr;
            const bool  hasDayspringTamriel = HasDayspringTamrielMarker(a_data, tamriel);

            for (const auto& row : PaperTable::kRows) {
                const auto found = byId.find(Lower(row.world));
                if (found == byId.end()) {
                    continue;  // not in this load order
                }
                auto*      world = found->second;
                const bool ownPaper = g_paper.contains(world);
                const bool parentPaper = g_paper.contains(MapWorld(world));
                const bool pack = std::string_view{ row.plugin } != kFwmfPlugin && a_data.LookupLoadedModByName(row.plugin);
                const bool isDayspring = std::string_view{ row.world } == "DLC1HunterHQWorld";
                const bool allowDetach = !isDayspring || hasDayspringTamriel || pack;
                if (isDayspring && ownPaper && !allowDetach) {
                    SKSE::log::info(
                        "[paper] DLC1HunterHQWorld: no Dayspring Canyon marker on Tamriel, keeping Fort Dawnguard attached to Tamriel's map");
                }
                const auto plan = PaperRules::PlanWorld(row, {
                    .ownPaper = ownPaper,
                    .parentPaper = parentPaper,
                    .packLoaded = pack,
                    .allowDetach = allowDetach,
                });
                if (!plan.Any()) {
                    continue;
                }
                if (plan.detachMap) {
                    world->parentUseFlags.reset(RE::TESWorldSpace::ParentUseFlag::kUseMapData);
                    if (world->parentUseFlags == RE::TESWorldSpace::ParentUseFlag::kNone) {
                        world->parentWorld = nullptr;
                    }
                }
                if (plan.camera) {
                    auto& map = world->worldMapData;
                    map.nwCellX = plan.camera->nwX;
                    map.nwCellY = plan.camera->nwY;
                    map.seCellX = plan.camera->seX;
                    map.seCellY = plan.camera->seY;
                    map.cameraData.minHeight = plan.camera->minHeight;
                    map.cameraData.maxHeight = plan.camera->maxHeight;
                    map.cameraData.initialPitch = plan.camera->pitch;
                }
                if (plan.offset) {
                    auto& offset = world->worldMapOffsetData;
                    offset.mapScale = plan.offset->scale;
                    offset.mapOffsetX = plan.offset->x;
                    offset.mapOffsetY = plan.offset->y;
                    offset.mapOffsetZ = plan.offset->z;
                }
                SKSE::log::info("[paper] {}: {}{}{}set as {} has it", row.world,
                    plan.detachMap ? "detached from parent map, " : "",
                    plan.camera ? "map camera and " : "",
                    plan.offset ? "map offset " : "",
                    plan.source ? plan.source : row.plugin);
            }
        }

        // ---- The map's weather, settings and image space ------------------------------------------------

        RE::TESImageSpace* g_image = nullptr;  // the map's own image space, made once; no plugin or CS override names it

        // The paper's image space: FWMF's light and depth of field, but not its colour and not its sun. FWMF
        // brightens the paper by half again, adds saturation and contrast and tints it red, which washes the
        // paper out under Community Shaders (Lumina's own patch of FWMF takes the same out; ENB had hidden it);
        // the paper lights itself, so the sun only lifts it.
        void MakeImage()
        {
            auto* factory = RE::IFormFactory::GetConcreteFormFactoryByType<RE::TESImageSpace>();
            g_image = factory ? factory->Create() : nullptr;
            if (!g_image) {
                SKSE::log::warn("[paper] no image space could be made for the map: it keeps the weather's own");
                return;
            }
            static_assert(sizeof(g_image->data) == PaperTable::kImageSpace.size());
            std::memcpy(&g_image->data, PaperTable::kImageSpace.data(), PaperTable::kImageSpace.size());
            g_image->data.cinematic = { .saturation = 1.0f, .brightness = 1.0f, .contrast = 1.0f };
            g_image->data.tint.amount = 0.0f;
            g_image->data.hdr.sunlightScale = 0.0f;
        }

        // The world map's weather as FWMF has it. At load, and again each time the map opens: a weather or
        // shader mod may write the record after the game's data has loaded (Community Shaders' editor puts back
        // a list's saved weather on the first frame), and the paper must not take a list's map weather.
        void ApplyWeather()
        {
            auto* weather = RE::TESForm::LookupByID<RE::TESWeather>(kMapWeather);
            if (!weather) {
                return;
            }
            static_assert(sizeof(weather->cloudColorData) == PaperTable::kCloudColors.size());
            static_assert(sizeof(weather->cloudAlpha) == PaperTable::kCloudAlphas.size());
            static_assert(sizeof(weather->colorData) == PaperTable::kColors.size());
            static_assert(sizeof(weather->fogData) == PaperTable::kFog.size());
            static_assert(sizeof(weather->directionalAmbientLightingColors) == PaperTable::kAmbient.size());
            std::memcpy(weather->cloudColorData, PaperTable::kCloudColors.data(), PaperTable::kCloudColors.size());
            std::memcpy(weather->cloudAlpha, PaperTable::kCloudAlphas.data(), PaperTable::kCloudAlphas.size());
            // FWMF's colours and alphas are for its own layers: the layers it switches off stay off, or a weather
            // mod's cloud textures draw near white at full alpha.
            weather->cloudLayerDisabledBits = PaperTable::kCloudsOff;
            std::memcpy(weather->colorData, PaperTable::kColors.data(), PaperTable::kColors.size());
            std::memcpy(&weather->fogData, PaperTable::kFog.data(), PaperTable::kFog.size());
            std::memcpy(weather->directionalAmbientLightingColors, PaperTable::kAmbient.data(), PaperTable::kAmbient.size());
            // No god rays and no sun flare over the paper, as FWMF's weather has none. A weather mod's own map
            // weather may have them (NAT's, through Lumina's weather patch, links volumetric lighting for every
            // time of day), and Community Shaders draws that as a bright haze over the whole map.
            std::ranges::fill(weather->volumetricLighting, nullptr);
            weather->sunGlareLensFlare = nullptr;
            if (g_image) {
                std::ranges::fill(weather->imageSpaces, g_image);
            }
        }

        void SetWeather()
        {
            if (!RE::TESForm::LookupByID<RE::TESWeather>(kMapWeather)) {
                SKSE::log::warn("[paper] the world map's weather (WorldMapWeather) is missing: the map keeps its clouds and fog");
                return;
            }
            MakeImage();
            ApplyWeather();
            SKSE::log::info("[paper] the world map's weather has no fog, clouds, god rays or sun flare and an even light{}; set again each time the map opens",
                g_image ? ", with a neutral, sunless image space" : "");
        }

        RE::Setting* IniSetting(const char* a_name)
        {
            if (auto* ini = RE::INISettingCollection::GetSingleton()) {
                if (auto* setting = ini->GetSetting(a_name)) {
                    return setting;
                }
            }
            auto* prefs = RE::INIPrefSettingCollection::GetSingleton();
            return prefs ? prefs->GetSetting(a_name) : nullptr;
        }

        void UsePaperSettings(bool a_paper)
        {
            const std::scoped_lock lock{ g_settingsLock };
            if (a_paper == g_paperSettings) {
                return;
            }
            g_paperSettings = a_paper;
            for (std::size_t i = 0; i < std::size(kIni); ++i) {
                if (auto* setting = IniSetting(kIni[i].name); setting && setting->GetType() == RE::Setting::Type::kFloat) {
                    setting->data.f = a_paper ? kIni[i].value : g_gameValues[i];
                }
            }
        }

        void SetSettings()
        {
            for (std::size_t i = 0; i < std::size(kIni); ++i) {
                if (auto* setting = IniSetting(kIni[i].name); setting && setting->GetType() == RE::Setting::Type::kFloat) {
                    g_gameValues[i] = setting->data.f;
                } else {
                    SKSE::log::warn("[paper] the game has no setting {}", kIni[i].name);
                }
            }
            if (auto* lod = IniSetting(kLockedLod); lod && lod->GetType() == RE::Setting::Type::kUnsignedInteger) {
                if (lod->data.u != kLockedLodValue) {
                    SKSE::log::info("[paper] {} was {}: set to {}, or the map would not draw the paper", kLockedLod, lod->data.u, kLockedLodValue);
                    lod->data.u = kLockedLodValue;
                }
            } else {
                SKSE::log::warn("[paper] the game has no setting {}", kLockedLod);
            }
            // How high a quest's marker floats over its place on the map, as FWMF has it.
            if (auto* games = RE::GameSettingCollection::GetSingleton()) {
                if (auto* floatHeight = games->GetSetting("fFloatQuestMarkerFloatHeight")) {
                    floatHeight->data.f = 20.0f;
                }
            }
        }
    }

    void Announce()
    {
        if (!REL::Module::IsAE()) {
            return;
        }
        if (GetModuleHandleW(kFwmfMarkers)) {
            return;  // FWMF's own: Community Shaders knows already, and Start leaves the map to FWMF
        }
        // Skyrim's own map has paper: the same file Start looks for, loose (the game's archives are not open yet).
        const auto own = OwnFolder();
        const auto dataDir = own.empty() ? std::filesystem::path("Data") : own.parent_path().parent_path();
        std::error_code missing;
        if (!std::filesystem::exists(dataDir / "textures" / "terrain" / "tamriel" / std::string(kBack), missing)) {
            return;
        }
        const auto standIn = own / "Lodestar" / "FlatMapMarkersSSE.dll";
        g_standIn = LoadLibraryW(standIn.c_str());
        if (g_standIn) {
            SKSE::log::info("[paper] FlatMapMarkersSSE.dll stand-in loaded: Community Shaders keeps its post-processing off the paper map");
        } else {
            SKSE::log::warn("[paper] {} could not be loaded ({}): under Community Shaders an ENB preset's grade may wash the paper map out",
                standIn.string(), GetLastError());
        }
    }

    void Start()
    {
        if (FwmfLoaded()) {
            SKSE::log::info("[paper] Flat World Map Framework's FlatMapMarkersSSE is installed: the paper map is left to it");
            return;
        }
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            return;
        }
        if (data->LookupLoadedModByName(kFwmfPlugin)) {
            SKSE::log::info("[paper] {} is active: the paper map is left to it", kFwmfPlugin);
            return;
        }
        const auto markerCall = MarkerCall();
        if (!markerCall) {
            return;
        }
        SetWorlds(*data);
        if (g_paper.empty()) {
            SKSE::log::info("[paper] no worldspace has a paper map installed: the world map is the game's own");
            return;
        }
        SetWeather();
        SetSettings();
        LiftMarkers(markerCall);
    }
}
