#pragma once

// Replaces Skyrim's vanilla 3D world-space floating quest markers (`quest target_HUD` inside
// `_root.HUDMovieBaseInstance.FloatingQuestMarkerInstance`) with Lodestar's painted DDS markers.
namespace Lodestar::Compass::Floating
{
    void SetEnabled(bool a_on);
    void Reset();
}
