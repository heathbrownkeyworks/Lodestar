#pragma once

#include "surfaces/map/PaperTable.h"

#include <optional>
#include <string_view>

namespace Lodestar::Map::PaperRules
{
    inline constexpr std::string_view kFwmfPlugin = "FWMF for Fantasy Paper Maps.esp";

    struct WorldPlan
    {
        bool                              detachMap = false;
        std::optional<PaperTable::Camera> camera;
        std::optional<PaperTable::Offset> offset;
        const char*                       source = nullptr;

        [[nodiscard]] constexpr bool Any() const
        {
            return detachMap || camera.has_value() || offset.has_value();
        }
    };

    struct WorldInputs
    {
        bool ownPaper = false;    // world itself has textures\terrain\<world>\back.dds
        bool parentPaper = false; // MapWorld(world) has textures\terrain\<mapWorld>\back.dds
        bool packLoaded = false;  // row.plugin (when non-FWMF) is active in the load order
        bool allowDetach = true;  // false for DLC1HunterHQWorld when Tamriel lacks a Dayspring marker
    };

    // Decides whether a PaperTable row should detach its worldspace from its parent's map
    // (clearing ParentUseFlag::kUseMapData) and which camera/offset values to apply.
    //
    // Detachable worldspaces (Blackreach, Soul Cairn, Forgotten Vale, Dayspring Canyon, Sovngarde,
    // Skuldafn, Deepwood Vale, Apocrypha) have two modes:
    //   1. Standalone paper map (ownPaper or packLoaded, and allowDetach): detach from parent's map
    //      so its markers stay off Tamriel/Solstheim and its own paper map displays inside it, using
    //      the pack's camera and standalone offset.
    //   2. Kept attached to its parent's paper map (no own paper, or Dayspring Canyon without a
    //      Tamriel Dayspring marker): preserve kUseMapData and apply FWMF's parent-attached offset
    //      (preserving regional XY offsets such as Fort Dawnguard's southeast placement) when the
    //      parent map is paper.
    [[nodiscard]] constexpr WorldPlan PlanWorld(const PaperTable::Row& a_row, const WorldInputs& a_in)
    {
        if (a_row.detachMap) {
            if ((a_in.ownPaper || a_in.packLoaded) && a_in.allowDetach) {
                return {
                    .detachMap = true,
                    .camera = a_row.camera,
                    .offset = a_row.offset,
                    .source = a_row.plugin,
                };
            }
            if (a_in.parentPaper && a_row.parentOffset) {
                return {
                    .detachMap = false,
                    .camera = std::nullopt,
                    .offset = a_row.parentOffset,
                    .source = kFwmfPlugin.data(),
                };
            }
            return {};
        }

        if (a_row.camera) {
            if (!a_in.ownPaper && !a_in.packLoaded) {
                return {};
            }
            return {
                .detachMap = false,
                .camera = a_row.camera,
                .offset = a_row.offset,
                .source = a_row.plugin,
            };
        }

        if (!a_in.parentPaper && !a_in.packLoaded) {
            return {};
        }
        return {
            .detachMap = false,
            .camera = std::nullopt,
            .offset = a_row.offset,
            .source = a_row.plugin,
        };
    }
}
