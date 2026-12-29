#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "core/Hud.h"

namespace Lodestar::Core
{
    // Takes parts of the game's HUD movie out of sight while a Lodestar page draws them instead: clips of
    // HUDMovieBaseInstance, by name ("Health", "CompassShoutMeterHolder", "StealthMeterInstance", ...). A
    // veiled clip is made clear (_alpha 0), which the movie's own show and hide by HUD mode (_visible) leaves
    // alone, and its timelines run on, so the game is told what it waits for.
    //
    // This does not suit a clip whose _alpha the movie sets itself (the rollover text and its button, set at
    // every SetCrosshairTarget): take those calls with a MovieTap instead.
    //
    // The game builds a new HUD movie whenever it rebuilds the HUD, and the movie may only be touched where
    // the game itself touches it, so the clips are veiled at each HUD message, and shown again at the first
    // message after Remove. A clip the movie does not have is left out, with one line in the log.
    //
    // Make it a static of the surface.
    class HudVeil final : public Hud::Tap
    {
    public:
        // a_who names the surface in the log. a_clips are paths below _root.HUDMovieBaseInstance.
        HudVeil(const char* a_who, std::initializer_list<const char*> a_clips);

        // Starts veiling. False when Core has no HUD hook to give. Game thread.
        bool Install();

        // Stops veiling: the clips show again at the next HUD message, and Core's hook is released right
        // after. Game thread.
        void Remove();

        bool OnHudMessage(RE::HUDMenu& a_menu, RE::UIMessage& a_message) override;

    private:
        enum class State
        {
            kOff,
            kOn,
            kRemoving  // off, with the clips still to be shown again
        };

        void Set(RE::HUDMenu& a_menu, double a_alpha);

        const char*                    _who;
        std::vector<std::string>       _paths;  // "_root.HUDMovieBaseInstance.<clip>._alpha"
        std::atomic<State>             _state{ State::kOff };
        std::atomic<RE::GFxMovieView*> _told{ nullptr };    // the movie whose missing clips are in the log
        std::atomic<std::int64_t>      _lastAppliedMs{ 0 }; // throttled cadence for periodic re-veiling
    };
}
