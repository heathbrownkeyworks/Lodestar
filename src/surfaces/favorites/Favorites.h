#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Favorites
{
    // The Favorites menu, the engine's FavoritesMenu. The game's own menu opens hidden (Core::Shadow) and
    // Lodestar's page stands in front of it (Core::MenuShell). The page lists what the game gave its own movie
    // and uses a favorite through the game's own callback, so the game does the equipping and other mods see
    // the events they always did. Settings section "favorites".
    //
    // So far (docs/design/01-surface-map.md, step 3): the list by kind, using a favorite, putting one on a
    // hotkey, and the eight favorite groups (Groups.h): what is in each, and using one (GroupUse.h) from the
    // menu or with its own key during play. Those keys are the settings "groupKey1" to "groupKey8", each the
    // name a page sees for a key ("F1", "KeyG") or "" for none; F1 to F4 use the first four unless changed.
    // Each group also has its hands (which of its favorites goes right and which left) and two options,
    // changed from the rows under the group's tab. The item card is still to come.
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // The favorite groups belong to the save game. main.cpp hands the co-save here whether the surface is on
    // or off, so switching it off loses nothing.
    void Save(SKSE::SerializationInterface* a_save);

    // False when a_type is not this surface's record. Otherwise the record is read.
    bool Load(SKSE::SerializationInterface* a_save, std::uint32_t a_type, std::uint32_t a_version);

    // A new game or another save is coming: the groups start empty.
    void Revert();
}
