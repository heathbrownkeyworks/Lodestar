#pragma once

#include <optional>

#include "core/TdmRules.h"

namespace Lodestar::Core::Tdm
{
    // True when TrueDirectionalMovement.dll is loaded and its plugin API was obtained.
    [[nodiscard]] bool Available();

    // True when TDM currently has an active target lock. Game thread.
    [[nodiscard]] bool Locked();

    // The actor currently locked by TDM, or nullptr if not locked / dead / unloaded / player. Game thread.
    [[nodiscard]] RE::NiPointer<RE::Actor> Target();

    // World anchor point (torso/chest bone with fallback) for the target-lock reticle on a_actor. Game thread.
    [[nodiscard]] TdmRules::Vec3 WorldPoint(RE::Actor& a_actor);

    // Projects a_actor's target-lock anchor through the active world camera. Game thread.
    [[nodiscard]] std::optional<TdmRules::ReticleSpot> Project(RE::Actor& a_actor);
}
