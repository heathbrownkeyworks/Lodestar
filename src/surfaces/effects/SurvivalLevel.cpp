#include "surfaces/effects/SurvivalLevel.h"

#include "surfaces/effects/SurvivalLevelRules.h"

#include <Windows.h>
#undef GetObject

#include <cstdint>
#include <cstring>
#include <mutex>
#include <span>

namespace Lodestar::Effects::SurvivalLevel
{
    namespace
    {
        std::once_flag g_resolveOnce;
        std::uintptr_t g_callSite = 0;

        std::uintptr_t ResolveCallSite()
        {
            std::call_once(g_resolveOnce, [] {
                if (REL::Module::IsVR()) {
                    return;
                }
                const REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_StatsMenu[0] };
                const auto* slots = reinterpret_cast<const std::uintptr_t*>(vtable.address());
                if (!slots || !slots[4]) {
                    return;
                }
                const std::uintptr_t fnAddr = slots[4];
                MEMORY_BASIC_INFORMATION mbi{};
                if (!::VirtualQuery(reinterpret_cast<LPCVOID>(fnAddr), &mbi, sizeof(mbi)) ||
                    mbi.State != MEM_COMMIT ||
                    (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0) {
                    return;
                }
                const auto regionEnd = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
                const std::size_t maxScan = 0x1600;
                const std::size_t avail = regionEnd > fnAddr ? regionEnd - fnAddr : 0;
                const std::size_t scanLen = avail < maxScan ? avail : maxScan;
                const auto bytes = std::span<const std::uint8_t>{
                    reinterpret_cast<const std::uint8_t*>(fnAddr), scanLen
                };
                if (const auto off = FindStatsMenuSleepCheckOffset(bytes)) {
                    g_callSite = fnAddr + *off;
                    SKSE::log::info("[survival] resolved StatsMenu sleep-to-level-up check at {:#x}", g_callSite);
                } else {
                    SKSE::log::warn("[survival] could not locate StatsMenu sleep-to-level-up check; using default-object fallback");
                }
            });
            return g_callSite;
        }

        bool VanillaToggleFallback()
        {
            if (REL::Module::IsVR()) {
                return false;
            }
            auto* dobj = RE::BGSDefaultObjectManager::GetSingleton();
            auto** toggle = dobj ? dobj->GetObject<RE::TESGlobal>(RE::DefaultObjectID::kSurvivalModeToggle) : nullptr;
            return toggle && *toggle && (*toggle)->value >= 1.0f;
        }

        bool PlayerHasXp()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* skills = player ? player->GetInfoRuntimeData().skills : nullptr;
            return skills && skills->data && skills->data->levelThreshold > 0.0f && skills->CanLevelUp();
        }
    }

    bool SleepToLevelUpRequired()
    {
        const std::uintptr_t site = ResolveCallSite();
        if (site) {
            const auto* code = reinterpret_cast<const std::uint8_t*>(site);
            if (code[0] == 0xE8) {
                std::int32_t rel = 0;
                std::memcpy(&rel, code + 1, sizeof(rel));
                const std::uintptr_t target = static_cast<std::uintptr_t>(
                    static_cast<std::intptr_t>(site + 5) + static_cast<std::intptr_t>(rel));
                if (target) {
                    return reinterpret_cast<bool (*)()>(target)();
                }
            }
            if (const auto patched = DecodeStaticPatch(code[0], code[1])) {
                return *patched;
            }
        }
        return VanillaToggleFallback();
    }

    bool IsPlayerSleeping()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        return player && player->GetPlayerFlags().sleeping;
    }

    bool CanLevelUpNow()
    {
        return CanLevelUpNow(PlayerHasXp(), SleepToLevelUpRequired(), IsPlayerSleeping());
    }

    bool NeedsSleepToLevelUp()
    {
        return NeedsSleepToLevelUp(PlayerHasXp(), SleepToLevelUpRequired(), IsPlayerSleeping());
    }
}
