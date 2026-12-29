#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "surfaces/portraits/Crop.h"

// Live camera-crop portraits (branch portrait-test, Option 1): instead of reading and re-skinning an actor's meshes
// in a custom lighting pass, projects the actor's live head into the world camera and crops that square straight out
// of the swap-chain backbuffer inside Lodestar's Present hook (before Magelight UI composites HUD/dialogue on top).
//
// Every function here runs in an SKSE task only (game thread). None of them touches the D3D11 immediate context:
// Evaluate checks whether an actor is well-framed and visible right now; Begin hands the projected crop points to
// PresentThunk, which copies, resamples to 512x512, and reads back a frame later on the main thread.
namespace Lodestar::Portraits::Render
{
    struct Image
    {
        std::uint32_t             width = 0;
        std::uint32_t             height = 0;
        std::vector<std::uint8_t> rgba;  // top row first, opaque RGBA8
    };

    struct Candidate
    {
        Projected center;
        Projected top;
        Projected bottom;
        CropRect  rect;
        float     distance = 0.0f;
        float     facingDot = 0.0f;
        float     pitchSin = 0.0f;
        Vec3      toCam{};
        Vec3      faceForward{};
        bool      inFrontArc = false;  // set even when Evaluate returns false (camera in 3rd-person front arc)
    };

    enum class Began
    {
        kDrawn,   // handed to PresentThunk: cropped before the next frame is shown, Finish has it a frame or two later
        kBroken   // swap chain could not be hooked, pipeline failed, or device was lost: no portraits this session
    };

    // True when the current game frame is clean to crop from (not paused, no blocking menu, world camera present).
    [[nodiscard]] bool ScreenReady();

    // Checks whether a_actor is currently visible, facing the camera, within range, unobstructed, and cleanly framed
    // inside the screen. Writes the projected framing to a_out when true, or a short reason to a_why when false.
    [[nodiscard]] bool Evaluate(RE::Actor& a_actor, Candidate& a_out, std::string* a_why = nullptr);

    // Hands a_candidate to PresentThunk to crop and resample on the next Present. Drops any unfinished capture.
    Began Begin(const Candidate& a_candidate);

    enum class Ready
    {
        kNo,      // nothing begun (or failed)
        kNotYet,  // not cropped yet, or GPU hasn't finished: call again next frame
        kDone     // a_out holds the 512x512 RGBA8 picture; nothing is begun any more
    };

    // Reads the begun picture without waiting for the GPU.
    Ready Finish(Image& a_out);

    // Forgets a begun picture (a save is loading).
    void Drop();

    // Kept for API symmetry with Portraits.cpp (no-op for camera-crop).
    void ForgetShapes();
}
