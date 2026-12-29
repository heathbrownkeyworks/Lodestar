#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "core/TrueHudRules.h"

namespace Lodestar::Core::TrueHud
{
    struct SpecialBar
    {
        int                     value = 0;
        int                     max = 0;
        float                   share = 0.0f;
        bool                    visible = false;
        bool                    specialMode = false;
        TrueHudRules::BarVisual visual;
    };

    // Loads SKSE\Plugins\Lodestar\TrueHUD.dll and installs Lodestar's IVTrueHUD1..IVTrueHUD4 provider
    // when real SKSE\Plugins\TrueHUD.dll is absent. Call in SKSEPluginLoad (before any kPostLoad).
    void Announce();

    // True when real TrueHUD.dll was already loaded or present in SKSE\Plugins\.
    [[nodiscard]] bool RealDllPresent();

    // True when Lodestar's TrueHUD.dll stand-in is loaded and serving RequestPluginAPI().
    [[nodiscard]] bool Active();

    // Updates main thread ID on kDataLoaded and clears per-session actor state on kPreLoadGame / kNewGame.
    void OnGameMessage(std::uint32_t a_type);

    [[nodiscard]] bool HasSpecialProvider();

    // Queries the registered special resource callbacks (lock-free, exception-guarded) and evaluates
    // visibility and visual overrides. Game thread.
    [[nodiscard]] SpecialBar QuerySpecial(RE::Actor& a_actor, bool a_isPlayer, bool a_inCombat, bool a_alwaysShow = false);

    // Returns color overrides and flash state for a standard actor value bar (Health/Magicka/Stamina).
    [[nodiscard]] TrueHudRules::BarVisual QueryBarVisual(RE::ActorHandle a_handle, RE::ActorValue a_av);

    // Returns the valid, living, 3D-loaded non-player actor set via SetTarget(), or nullptr.
    [[nodiscard]] RE::NiPointer<RE::Actor> TargetOverride();

    // Returns the first valid, living, 3D-loaded non-player actor in the AddBoss() queue (Option A), or nullptr.
    [[nodiscard]] RE::NiPointer<RE::Actor> BossFallback();

    [[nodiscard]] bool IsBoss(RE::ActorHandle a_handle);

    // Explicit actor info bar handles added via AddActorInfoBar().
    [[nodiscard]] std::vector<RE::ActorHandle> PinnedInfoBars();

    // Reports currently visible plate / target native handles so HasInfoBar() returns accurate answers.
    void NoteVisiblePlates(std::span<const std::uint32_t> a_plateHandles);
    void NoteTargetHandle(std::uint32_t a_targetHandle);
}
