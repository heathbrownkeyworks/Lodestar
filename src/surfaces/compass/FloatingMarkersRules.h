#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

// Pure geometry and classification helpers for replacing Skyrim's 3D world-space floating quest markers
// (`quest target_HUD` inside FloatingQuestMarkerInstance) with Lodestar's painted DDS markers.
// Kept game-free so LodestarTests can build and verify it directly.
namespace Lodestar::Compass::Floating
{
    inline constexpr double kMarkerTextureSide = 128.0;  // data/Interface/Lodestar/markers/*.dds
    inline constexpr double kHaloTextureSide = 256.0;    // data/Interface/Lodestar/map/found-halo.dds
    inline constexpr double kDefaultCenterX = 0.0;
    inline constexpr double kDefaultCenterY = -18.0;
    inline constexpr double kDefaultMeasured = 36.0;
    inline constexpr double kQuestSizeMult = 1.55;  // compensates for 0.72 fill ratio in quest-marker.dds
    inline constexpr double kDoorSizeMult = 1.85;   // compensates for 0.58 fill ratio in map-door.dds
    inline constexpr double kHaloSizeMult = 1.38;
    inline constexpr double kHaloAlpha = 76.0;

    enum class MarkerKind : std::uint8_t
    {
        kQuest,
        kDoor,
    };

    // Sprite 411 ("quest target_HUD") in hudmenu.swf: frame 1 = "Quest", frame 2 = "QuestDoor".
    [[nodiscard]] inline MarkerKind KindFromFrame(int a_currentFrame)
    {
        return a_currentFrame >= 2 ? MarkerKind::kDoor : MarkerKind::kQuest;
    }

    struct Bounds
    {
        double cx = kDefaultCenterX;
        double cy = kDefaultCenterY;
        double measured = kDefaultMeasured;
        bool   valid = false;
    };

    [[nodiscard]] inline std::optional<Bounds> MeasureBounds(double a_xMin, double a_yMin, double a_xMax, double a_yMax)
    {
        if (!std::isfinite(a_xMin) || !std::isfinite(a_yMin) || !std::isfinite(a_xMax) || !std::isfinite(a_yMax)) {
            return std::nullopt;
        }
        const double wide = a_xMax - a_xMin;
        const double tall = a_yMax - a_yMin;
        const double measured = (std::max)(wide, tall);
        if (!(measured > 4.0 && measured < 1000.0)) {
            return std::nullopt;
        }
        return Bounds{ (a_xMin + a_xMax) * 0.5, (a_yMin + a_yMax) * 0.5, measured, true };
    }

    struct Placement
    {
        double x = 0.0;
        double y = 0.0;
        double scalePct = 100.0;
    };

    struct OverlayLayout
    {
        Placement halo;
        Placement icon;
    };

    [[nodiscard]] inline OverlayLayout LayoutFor(const Bounds& a_bounds, MarkerKind a_kind)
    {
        const double mult = (a_kind == MarkerKind::kDoor) ? kDoorSizeMult : kQuestSizeMult;
        const double iconSide = a_bounds.measured * mult;
        const double haloSide = iconSide * kHaloSizeMult;
        return OverlayLayout{
            .halo = Placement{ a_bounds.cx - haloSide * 0.5, a_bounds.cy - haloSide * 0.5, (haloSide / kHaloTextureSide) * 100.0 },
            .icon = Placement{ a_bounds.cx - iconSide * 0.5, a_bounds.cy - iconSide * 0.5, (iconSide / kMarkerTextureSide) * 100.0 },
        };
    }
}
