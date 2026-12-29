#pragma once

#include <string_view>

// The one view the HUD parts share: the page "hud", the whole screen, click-through, on the HUD layer.
// Each part (the player's bars, the crosshair, the activation prompt, the target's bar, the follower frame,
// the shout's cooldown) is a surface of its
// own with a channel of its own, and the page draws whichever of them it has a message for.
//
// The view is made when the first part comes on. It is shown while any part has something to draw and
// hidden while none has, so an idle HUD costs nothing. Everything here is for the game thread.
namespace Lodestar::HudStage
{
    enum class Part
    {
        kVitals,
        kCrosshair,
        kPrompt,
        kTarget,
        kParty,
        kShout,
        kOxygen,
        kCasting,
        kTargetLock,
        kCarryWeight,
        kTotal
    };

    // The part's surface is on. False, with the reason logged, when the host refused the view.
    bool Join(Part a_part);

    // The part's surface is off: the page is told to clear it.
    void Leave(Part a_part);

    // What the part draws now, as the page is sent it on the part's channel. Empty when it has nothing to
    // draw. The page is sent it only when it differs from what the page has; a page that is not up yet, or
    // that the host replaces, is sent every part's last message once it has mounted.
    void Set(Part a_part, std::string_view a_message);

    // The game is drawing its HUD and no menu holds the game still: the parts draw only then.
    [[nodiscard]] bool InPlay();
}
