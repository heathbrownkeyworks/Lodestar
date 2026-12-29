#pragma once

#include "core/Settings.h"
#include "surfaces/hud/Facts.h"

// What the crosshair is on out to twice the game's activation reach, and what the prompt's window says of it.
// The game's own pick reaches only as far as the player can activate, so the plugin casts a ray of its own
// along the camera's view, a few times a second, and reads the thing it meets. Everything here is for the
// game thread.
namespace Lodestar::HudLook
{
    // The thing the crosshair is on, and how far it is from the player.
    struct Sighting
    {
        RE::ObjectRefHandle reference;
        float               distance = 0.0f;

        friend bool operator==(const Sighting&, const Sighting&) = default;
    };

    // The game's activation reach (fActivatePickLength), read once. The window reaches twice as far.
    void ReadReach();

    // What the crosshair is on within the window's reach, from a ray cast no more often than a few times a
    // second: between two casts the last one's answer. Empty for nothing, or for something past the reach.
    [[nodiscard]] Sighting Now();

    // Forgets the last cast: the next Now() casts again.
    void Forget();

    // The thing as the window describes it. Its kind is kNone when the window has nothing to say of it.
    [[nodiscard]] HudFacts::Seen Read(RE::TESObjectREFR& a_reference);

    // The numbers the window shows for an item the game has not put a rollover on: its damage or armour
    // rating, weight and value, from the item itself, as { art, text }. Empty for anything else.
    [[nodiscard]] Core::Json Numbers(RE::TESObjectREFR& a_reference);

    // The reference whose window the page has up, so the target's bar leaves them to it. Set by the prompt.
    void Describe(RE::ObjectRefHandle a_reference);
    [[nodiscard]] RE::ObjectRefHandle Described();
}
