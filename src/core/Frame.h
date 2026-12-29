#pragma once

#include <chrono>
#include <functional>

namespace Lodestar::Core::Frame
{
    // A surface's clock: something to do once a frame. Make it a static: Core keeps a pointer to it while it
    // is in use.
    class Tick
    {
    public:
        // Called once for each frame the game polls its input in, on the game thread: in play, in a menu and
        // while the game is paused, but not through a load screen. Most calls should only compare what they
        // read with what they sent last.
        virtual void OnFrame() = 0;

    protected:
        ~Tick() = default;
    };

    // Use has a_tick called from the next frame on, and Unuse stops it. A tick may take itself out as it
    // runs. Game thread.
    void Use(Tick& a_tick);
    void Unuse(Tick& a_tick);

    // Runs a_fn once on the game thread after at least a_delay. Any thread may call. Never spawns a thread,
    // so it cannot wake during process shutdown.
    void After(std::chrono::milliseconds a_delay, std::function<void()> a_fn);
}
