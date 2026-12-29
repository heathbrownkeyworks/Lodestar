#include "core/Tdm.h"

#include <array>
#include <atomic>
#include <type_traits>

namespace Lodestar::Core::Tdm
{
    namespace
    {
        // Minimal ABI-verified subset of TrueDirectionalMovementAPI.h (IVTDM1, slots 0..3).
        enum class InterfaceVersion : std::uint8_t
        {
            V1 = 0,
            V2 = 1,
            V3 = 2,
        };

        class IVTDM1
        {
        public:
            virtual unsigned long   GetTDMThreadId() const noexcept = 0;
            virtual bool            GetDirectionalMovementState() const noexcept = 0;
            virtual bool            GetTargetLockState() const noexcept = 0;
            virtual RE::ActorHandle GetCurrentTarget() const noexcept = 0;
        };

        // MSVC x64 returns non-aggregate structs via hidden RDX pointer, matching TDM's compiled GetCurrentTarget ABI.
        static_assert(sizeof(RE::ActorHandle) == 4 && !std::is_aggregate_v<RE::ActorHandle>);

        using RequestPluginAPIFn = void* (*)(InterfaceVersion);

        std::atomic_bool g_probed{ false };
        IVTDM1*          g_api = nullptr;

        IVTDM1* Api()
        {
            if (g_probed.load(std::memory_order_acquire)) {
                return g_api;
            }
            const auto mod = REX::W32::GetModuleHandleW(L"TrueDirectionalMovement.dll");
            if (mod) {
                const auto req = reinterpret_cast<RequestPluginAPIFn>(REX::W32::GetProcAddress(mod, "RequestPluginAPI"));
                if (req) {
                    g_api = static_cast<IVTDM1*>(req(InterfaceVersion::V1));
                    if (g_api) {
                        SKSE::log::info("[compat] True Directional Movement (TrueDirectionalMovement.dll) API obtained: target lock reticle enabled");
                    } else {
                        SKSE::log::warn("[compat] TrueDirectionalMovement.dll RequestPluginAPI(V1) returned null");
                    }
                } else {
                    SKSE::log::warn("[compat] TrueDirectionalMovement.dll loaded without RequestPluginAPI export");
                }
            }
            g_probed.store(true, std::memory_order_release);
            return g_api;
        }

        TdmRules::Vec3 FromNi(const RE::NiPoint3& a_point)
        {
            return { a_point.x, a_point.y, a_point.z };
        }

        RE::NiCamera* Camera()
        {
            auto* root = RE::Main::WorldRootNode();
            return root ? root->BSSceneGraph::GetRuntimeData().camera.get() : nullptr;
        }

        // Preferred torso/center bone names in priority order (matches TDM's default target point bones).
        constexpr std::array<const char*, 5> kTargetBones{
            "NPC Spine2 [Spn2]",
            "NPC Spine1 [Spn1]",
            "NPC Spine [Spn0]",
            "MagicEffectsNode",
            "NPC Head",
        };
    }

    bool Available()
    {
        return Api() != nullptr;
    }

    bool Locked()
    {
        auto* api = Api();
        return api && api->GetTargetLockState();
    }

    RE::NiPointer<RE::Actor> Target()
    {
        auto* api = Api();
        if (!api || !api->GetTargetLockState()) {
            return nullptr;
        }
        auto actor = api->GetCurrentTarget().get();
        if (!actor || actor->IsPlayerRef() || actor->IsDead() || !actor->Is3DLoaded()) {
            return nullptr;
        }
        return actor;
    }

    TdmRules::Vec3 WorldPoint(RE::Actor& a_actor)
    {
        const TdmRules::Vec3 feet = FromNi(a_actor.GetPosition());
        const TdmRules::Vec3 look = FromNi(a_actor.GetLookingAtLocation());
        const float          height = a_actor.TESObjectREFR::GetHeight();

        std::optional<TdmRules::Vec3> bone;
        for (const char* name : kTargetBones) {
            if (auto* node = a_actor.GetNodeByName(name)) {
                bone = FromNi(node->world.translate);
                break;
            }
        }
        return TdmRules::AnchorPoint(feet, look, height, bone);
    }

    std::optional<TdmRules::ReticleSpot> Project(RE::Actor& a_actor)
    {
        auto* camera = Camera();
        if (!camera) {
            return std::nullopt;
        }
        const TdmRules::Vec3 point = WorldPoint(a_actor);
        float                x = 0.0f;
        float                y = 0.0f;
        float                z = 0.0f;
        const bool           front = camera->WorldPtToScreenPt3(RE::NiPoint3{ point.x, point.y, point.z }, x, y, z, 1e-5f);
        const float          distance = TdmRules::Distance(FromNi(camera->world.translate), point);
        return TdmRules::PlaceReticle(front, x, y, distance);
    }
}
