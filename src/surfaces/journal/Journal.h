#pragma once

#include <memory>

#include "core/Settings.h"
#include "core/Surfaces.h"

namespace Lodestar::Journal
{
    // The Journal (docs/design/01-surface-map.md, sections 2.2 and 7): Lodestar's page in front of the game's
    // "Journal Menu", which stays open behind it, hidden. This is the frame: which tab is up, and the way
    // out. The three tabs are in files of their own (Tabs.h). Settings section "journal". a_settings is the
    // store the system tab's Lodestar Settings page reads and changes; it must outlive the game.
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface(Core::SettingsStore& a_settings);
}
