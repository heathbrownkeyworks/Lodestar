#pragma once

#include <string_view>

// Optional lookup of custom map-marker icon names declared by CoMAP-format JSON files in Data/MapMarkers/*.json.
// Completely standalone: when Data/MapMarkers does not exist, every lookup is a fast no-op.
namespace Lodestar::Map::CustomIcons
{
    // Returns the custom iconName (e.g. "GlacialCaveMarker", "FortDawnguardMarker") configured for a_ref, or empty.
    [[nodiscard]] std::string_view IconNameFor(RE::RefHandle a_ref);
}
