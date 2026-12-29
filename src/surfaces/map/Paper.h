#pragma once

namespace Lodestar::Map::Paper
{
    // The paper map (docs/design/05-paper-map.md): Flat World Map Framework's method, done by Lodestar at run
    // time. Once the game's data is loaded: the map camera and map offset of each worldspace with a paper map
    // installed, the world map's weather, the map's INI settings, and the markers lifted onto the paper. Left
    // alone if FWMF itself is installed.
    void Start();

    // While Lodestar loads, before SKSE's PostPostLoad: when a Lodestar paper map is installed and FWMF's
    // FlatMapMarkersSSE.dll is not loaded, loads Lodestar's module of that name (src/standin/FlatMapMarkers.cpp),
    // so Community Shaders treats the world map as flat art, as it does for FWMF: no ENB-preset grade, post-
    // processing, linear lighting or height fog over the paper, which otherwise turn it milky white.
    void Announce();
}
