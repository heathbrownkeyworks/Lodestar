#pragma once

#include <memory>

#include "core/Surfaces.h"

namespace Lodestar::QuickLoot
{
    // Quick loot: a panel beside the crosshair with what the container or body it is on holds, to take an item
    // or all of them without opening the container menu, or to open it (docs/contracts/quickloot.md). Drawn by
    // the page "quickloot" in a view of its own. Settings section "quickloot".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // What the keys quick loot takes from the game do (Input.cpp). Game thread; each does nothing unless the
    // panel shows items.
    //   Take: every one of the item the page selected last, or nothing when it is no longer listed.
    //   TakeAll: everything listed.
    //   Search: the panel hides and the target is activated as the game would: the container menu opens.
    //   Move: the page moves its selection a row up or down ("lootkey").
    void Take();
    void TakeAll();
    void Search();
    void ReadSelectedBook();
    void Move(bool a_up);

    // Reads the target again at the next frame, for what an action changed.
    void Reread();

    // The panel shows a_reference's items, so Activate takes one: the prompt then shows no key. Game thread.
    [[nodiscard]] bool ShowsItemsFor(RE::ObjectRefHandle a_reference);
}
