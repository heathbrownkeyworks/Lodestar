#pragma once

namespace Lodestar::Core::SceneDirector
{
    // True when Cinematic Conversation Camera (SceneDirector.dll) is loaded in the process.
    [[nodiscard]] bool Loaded();

    // Active top/bottom black-bar height as a fraction of screen height (0.0 when SceneDirector is not
    // loaded, disabled, or has letterbox bars off). Re-reads SD.ini / SD_user.ini / MCM settings on disk
    // whenever their timestamps or sizes change, so live SKSE Menu Framework edits take effect immediately.
    // Thread-safe.
    [[nodiscard]] double LetterboxFraction();

    // True when SceneDirector is loaded and currently filming a non-dialogue NPC conversation
    // (signalled via PhotoMode_IsActive >= 1.0). Game thread.
    [[nodiscard]] bool IsFilmingScene();
}
