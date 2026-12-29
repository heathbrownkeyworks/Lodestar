#pragma once

// Lodestar's location search on the map, in place of the map movie's own (docs/contracts/map.md, "The
// location search"). The map surface (Map.cpp) drives it. Game thread, all of it.
namespace Lodestar::Map::Finder
{
    // Creates the search's view, once. a_tell is the surface's: it sends the bar again, for a search that went
    // without the movie changing. False when the host refused the view: the movie's own search then stays.
    bool Start(void (*a_tell)());

    // The movie is in its location search (a_state 2) or not: Lodestar's search comes up in place of the
    // movie's, or goes. Called each time the bar is told (SkyUI-derived movies).
    void Follow(RE::GFxMovieView& a_movie, int a_state);

    // Opens Lodestar's standalone location search over vanilla map.swf (no SkyUI locationFinderFader),
    // populated directly from RE::MapMenu::mapMarkers and jumping via SKSE64's skse.ShowOnMap.
    void OpenStandalone(const RE::MapMenu& a_menu, RE::GFxMovieView& a_movie);

    // Lodestar's search goes, if it is up, and the movie's own is put back as it was: the map closed, or the
    // surface gave the map back.
    void End();

    // Lodestar's search is up.
    [[nodiscard]] bool Up();

    // Lodestar's search is up in standalone mode (vanilla map.swf).
    [[nodiscard]] bool Standalone();
}
