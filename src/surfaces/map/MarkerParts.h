#pragma once

#include <atomic>
#include <cstddef>
#include <string>
#include <string_view>

// The parts of one of the world map's markers that Lodestar paints (Map.cpp) and glows round (Glow.cpp), in
// either of the two map movies Lodestar knows: the clip Lodestar's icon goes in, and the movie's own icon in it,
// which Lodestar hides.
//
// SkyUI's map movie, and the movies made from it, make every marker from one symbol and draw its icon as a frame
// of IconClip.iconHolder.icon. The game's own movie (Interface/map.swf in Skyrim - Interface.bsa) makes each
// marker from a symbol of its own per type (Map.MapMarker.IconTypes: CityMarker, TownMarker...), its picture
// IconClip, Icon for the player's YouAreHereMarker, or an unnamed icon sprite at timeline depth 1 (ActionScript
// depth -16383) for PlayerSetMarker and QuestTarget*Marker; Lodestar's icon goes beside it, in the marker itself.
namespace Lodestar::Map
{
    // The open map's movie is the game's own. Set on the game thread as the map opens, before Lodestar paints
    // any of its markers; read on the thread that runs the movie.
    inline std::atomic_bool g_gameMovie{ false };

    [[nodiscard]] inline std::string MarkerClip(std::size_t a_index)
    {
        return "_root.MarkerClips.Marker" + std::to_string(a_index);
    }

    // Marker a_index's holder (where Lodestar's icon, "lodestar", goes) and the movie's own icon. False while
    // the movie has not made them.
    [[nodiscard]] inline bool MarkerParts(RE::GFxMovie& a_movie, std::size_t a_index, RE::GFxValue& a_holder, RE::GFxValue& a_icon)
    {
        const std::string marker = MarkerClip(a_index);
        if (!g_gameMovie) {
            return a_movie.GetVariable(&a_holder, (marker + ".IconClip.iconHolder").c_str()) && a_holder.IsDisplayObject() &&
                   a_holder.GetMember("icon", &a_icon) && a_icon.IsDisplayObject();
        }
        if (!a_movie.GetVariable(&a_holder, marker.c_str()) || !a_holder.IsDisplayObject()) {
            return false;
        }
        if ((a_holder.GetMember("IconClip", &a_icon) && a_icon.IsDisplayObject()) ||
            (a_holder.GetMember("Icon", &a_icon) && a_icon.IsDisplayObject())) {
            return true;
        }
        // PlayerSetMarker (custom destination), QuestTargetMarker, QuestTargetDoorMarker, and
        // MultipleQuestTargetMarker place their icon sprite unnamed at SWF timeline depth 1 (AS2 depth -16383).
        // EmptyMarker places HitAreaClip at depth 1 and has no icon.
        const RE::GFxValue depth[] = { RE::GFxValue{ -16383.0 } };
        if (a_holder.Invoke("getInstanceAtDepth", &a_icon, depth, 1) && a_icon.IsDisplayObject()) {
            RE::GFxValue name;
            if (a_icon.GetMember("_name", &name) && name.IsString()) {
                const std::string_view n{ name.GetString() };
                if (n == "HitAreaClip" || n == "TextClip") {
                    return false;
                }
            }
            return true;
        }
        return false;
    }
}
