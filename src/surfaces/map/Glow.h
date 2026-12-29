#pragma once

// The glow round a place found on the world map (docs/contracts/map.md, "The found place's glow"): one picked in
// Lodestar's location search, or a quest's target the Journal's Show on map opened the map on. Drawn in the
// map's movie, in a clip of its own just under the markers, put on the marker's icon every frame. It lights up
// once the camera has come to rest and goes as soon as the map moves after that, or the map closes.
namespace Lodestar::Map::Glow
{
    // The search picked marker a_index, of markerType a_type and named a_name: it glows once the camera has
    // brought it to rest. Game thread.
    void Mark(int a_index, int a_type, std::string_view a_name);

    // The Journal's Show on map: the quest's target nearest the middle of the map glows once the camera is at
    // rest. Game thread, before the map opens.
    void MarkTarget();

    // Each frame after the movie's own, on the thread that runs the movie (the map menu's AdvanceMovie).
    void Advance(const RE::MapMenu& a_menu, RE::GFxMovieView& a_movie);

    // The movie made a new set of markers, as it does going back from its search: the marker that glows is
    // looked for again, by its type and name, and the glow stays where it was meanwhile. On the thread that
    // runs the movie.
    void Forget();

    // The map closed, or the surface gave it back: the glow goes at once. a_movie, the map's movie if it is
    // still open. Game thread.
    void End(RE::GFxMovie* a_movie);
}
