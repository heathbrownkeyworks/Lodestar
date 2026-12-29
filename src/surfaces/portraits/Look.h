#pragma once

#include <string>

#include "surfaces/portraits/Fingerprint.h"

// What the portrait service reads from a character:
// whether they are a follower, what they look like, whether they are calm enough to be photographed, and their face.
// Read in SKSE tasks only.
namespace Lodestar::Portraits::Look
{
    // The loading screen's rule (surfaces/loading/Loading.cpp, Followers): the player's teammate, not the player, not
    // summoned or raised, not a horse, not dead.
    [[nodiscard]] bool JoinsParty(RE::Actor& a_actor);

    // Everything that shows in their portrait, as text: race, sex, weight, worn armour, head parts, face sliders,
    // the player's tint layers, and each visible shape's textures and tint.
    [[nodiscard]] LookParts Read(RE::Actor& a_actor);

    // 3D loaded, not in combat, weapon sheathed, not sitting, sneaking, riding or speaking in dialogue. The player's
    // weapon may be out: followers sheathe on their own, the player often never does.
    [[nodiscard]] bool Calm(RE::Actor& a_actor);

    struct Face
    {
        bool  calm = true;
        float blink = 0.0f;
        float speech = 0.0f;
    };

    // Eyes open and not speaking: the face's final blink values (modifier3, 0 and 1) and speech values (phoneme3) all
    // at 0.05 or below. Creatures without a face animation are always calm.
    [[nodiscard]] Face ReadFace(RE::Actor& a_actor);

    // Each of the face's keyframe arrays, its count and largest value, for the log: which one moves with speech is
    // still to be found in game.
    [[nodiscard]] std::string FaceValues(RE::Actor& a_actor);
}
