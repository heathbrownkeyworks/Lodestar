#pragma once

#include "surfaces/racemenu/Film.h"

// Presets (docs/contracts/racemenu.md, "menu: presets"): RaceMenu's .jslot files in
// Data\SKSE\Plugins\CharGen\Presets, listed, read, loaded and saved as the film's preset editor does. Every
// function here runs on the UI thread (Film::OnUI).
namespace Lodestar::RaceMenu::Presets
{
    // What the core gives presets to work with.
    struct Hooks
    {
        Send                                       send;           // an update for the page
        std::function<void()>                      beforeLoad;     // releases sculpt and marks the model pending
        std::function<void(std::function<void()>)> afterSettle;    // runs a task once the film's lists have settled
        std::function<bool(RE::BGSHeadPart*)>      applyFacePart;  // enforces matching face headpart (e.g. HPH) before/after load
        std::function<void(double)>                applyWeight;    // enforces exact integer weight [0, 100] after load
    };

    // A page message that is presets' (presets, preset, load, save): handled, and true. False for any other.
    bool OnPage(const std::vector<std::string_view>& a_parts, const Hooks& a_hooks);

    // Is a load or a save under way? Finish is refused meanwhile.
    [[nodiscard]] bool Busy();

    // Clears any in-flight load/save state (e.g. menu closed or surface disabled) and invalidates pending loads.
    void Reset();
}
