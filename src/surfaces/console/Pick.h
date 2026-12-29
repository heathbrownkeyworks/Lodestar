#pragma once

#include <vector>

#include "core/Settings.h"

namespace Lodestar::Console::Pick
{
    struct Hit
    {
        RE::ObjectRefHandle handle;
        float               distance = 0.0f;
    };

    // Ray-casts from normalized screen coordinates (a_nx, a_ny in [0..1], top-left origin)
    // and returns all unique hit TESObjectREFRs along the ray, sorted nearest-first.
    [[nodiscard]] std::vector<Hit> RayPick(float a_nx, float a_ny);

    // Returns a JSON array of nearby loaded references (player, crosshair target, nearby actors,
    // containers, doors, activators, items) sorted by distance for controller/mouse selection.
    [[nodiscard]] Core::Json NearbyRefs(float a_maxDistance = 2048.0f, std::size_t a_limit = 60);
}
