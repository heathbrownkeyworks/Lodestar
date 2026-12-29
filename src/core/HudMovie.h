#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "core/Hud.h"

namespace Lodestar::Core
{
    // A surface's stand-ins for functions of the game's HUD movie: the functions of HUDMovieBaseInstance the
    // game calls to draw something (ShowSubtitle, HideSubtitle, ...). While the tap is on, each call comes to
    // the surface first, and the movie's own function runs only when the surface does not take it. The
    // movie's functions are kept beside the stand-ins on the same object, as Lodestar<name>, and put back when
    // the tap comes off.
    //
    // The game builds a new HUD movie whenever it rebuilds the HUD, so the functions are wrapped again at the
    // next HUD message. A HUD movie without one of the functions is left alone, and the game draws all of
    // them itself.
    //
    // Make it a static of the surface.
    class MovieTap final : public Hud::Tap
    {
    public:
        // Called in place of the movie's function, wherever the game calls it, with the call as the movie
        // would get it (thisPtr is HUDMovieBaseInstance). True takes the call: the movie's own does not run.
        using Take = bool (*)(const RE::GFxFunctionHandler::Params& a_call);

        struct Function
        {
            const char* name;
            Take        take;
        };

        // a_who names the surface in the log. a_object is the movie object that has the functions, for the
        // few the game calls on a part of the HUD instead of on HUDMovieBaseInstance.
        // a_optional suppresses the missing-function warning for mod-injected functions (e.g. Experience).
        MovieTap(const char* a_who, std::initializer_list<Function> a_functions,
            const char* a_object = "_root.HUDMovieBaseInstance", bool a_optional = false);
        ~MovieTap();

        // Starts taking calls. False when Core has no HUD hook to give. Game thread.
        bool Install();

        // Stops taking calls at once. The movie is put back as it was at the next HUD message, since it may
        // only be touched where the game itself touches it, and Core's hook is released right after.
        // Game thread.
        void Remove();

        bool OnHudMessage(RE::HUDMenu& a_menu, RE::UIMessage& a_message) override;

    private:
        class Handler;

        enum class State
        {
            kOff,
            kOn,
            kRemoving  // off, with the movie still to be put back
        };

        struct Entry
        {
            const char* name;
            Take        take;
            std::string kept;  // precomputed "Lodestar" + name
        };

        void Wrap(RE::HUDMenu& a_menu, RE::UIMessage& a_message);
        void Unwrap(RE::HUDMenu& a_menu);

        const char*                    _who;
        const char*                    _object;
        bool                           _optional = false;
        std::vector<Entry>             _entries;
        std::vector<RE::GPtr<Handler>> _handlers;  // made at the first wrap, one for each function
        std::atomic<State>             _state{ State::kOff };
        std::atomic<RE::GFxMovieView*> _wrapped{ nullptr };    // the movie whose functions are wrapped
        std::atomic<RE::GFxMovieView*> _lastMovie{ nullptr };  // last seen movie; a new movie resets _attempts
        std::atomic_int                _attempts{ 0 };
        std::atomic<std::int64_t>      _lastVerifyMs{ 0 };     // coarse cadence for verifying stand-ins
    };
}
