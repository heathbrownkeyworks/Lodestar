#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::Bestiary
{
    // The Dragonborn's Bestiary (docs/design/11-bestiary.md, docs/contracts/bestiary.md): Lodestar's page in front
    // of its menu, "BestiaryMenu". The menu opens as it always does and stays open behind the page, hidden.
    // Lodestar's functions stand in for the four its DLL calls on the movie as the menu opens, so the plugin has
    // what the DLL hands it; the creatures' files are read through the game's files; the page's answers go to the
    // Bestiary's own delegate callbacks (MarkEntryRead, CloseMenu).
    //
    // Installs the BestiaryMenu wrapper once DragonbornsBestiary.dll registers it: passes through untouched when
    // the surface is off and bestiarymenu.swf loaded, and guards against DragonbornsBestiary.dll's null-uiMovie
    // CTD when SkyUI is absent. Safe to call more than once.
    void Start();

    // Without the Bestiary it does nothing. Settings section "bestiary".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();
}
