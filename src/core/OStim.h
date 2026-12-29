#pragma once

#include <cstdint>

namespace Lodestar::Core::OStim
{
    // True when OStim Standalone (OStim.dll) is loaded in the process.
    [[nodiscard]] bool Loaded();

    // Initializes OStim scene detection and menu suppression at kDataLoaded. No-op when OStim.dll is absent.
    void Start();

    // Clears cached scene state on game load / new game transitions.
    void OnGameMessage(std::uint32_t a_type);

    // True while the player is in an active OStim Standalone scene (thread 0). Lock-free, safe from any thread.
    [[nodiscard]] bool IsSceneRunning();
}
