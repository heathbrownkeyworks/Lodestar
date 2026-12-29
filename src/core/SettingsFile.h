#pragma once

#include "core/Settings.h"

namespace Lodestar::Core::SettingsFile
{
    // Reads Data\SKSE\Plugins\Lodestar.json into a_store now, then again each time the file changes on disk,
    // for as long as the game runs. Every load happens on the game thread, and what it could not use is
    // written to the log. No file means every default.
    // Call once, on the game thread, after the sections have been declared. a_store must outlive the game.
    void Start(SettingsStore& a_store);

    // The store was changed with Set: the file is written to match promptly, off the game
    // thread, however many changes were made by then. It is written as plain JSON under a short heading, so
    // comments the player kept in it are lost. Game thread, after Start.
    void Save();

    // Synchronously writes any pending unsaved changes from the game thread (e.g. before Quit or on Journal
    // close) without waiting for the watcher thread or posting an SKSE task. Game thread, after Start.
    void Flush();
}
