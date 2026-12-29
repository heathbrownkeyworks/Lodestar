#pragma once

#include <utility>
#include <vector>

#include "surfaces/quickloot/Model.h"

// What quick loot reads of the game: what the crosshair is on, what it holds, and what the player carries.
// Game thread.
namespace Lodestar::QuickLoot
{
    // What can be looted through a_picked: itself, for an ash pile the body it was, or for a Dismembering
    // Framework severed limb the body it belonged to. Null for anything else.
    [[nodiscard]] RE::NiPointer<RE::TESObjectREFR> Lootable(RE::TESObjectREFR& a_picked);

    // The target and the player, as Shows reads them: all but "empty".
    [[nodiscard]] Facts FactsOf(RE::TESObjectREFR& a_target);

    // Taking from it is stealing: it is not a body and has an owner who is not the player.
    [[nodiscard]] bool Stealing(RE::TESObjectREFR& a_container);

    // Its items as the page lists them, numbered by a_indexes (already begun for the target's id).
    [[nodiscard]] std::vector<Item> Read(RE::TESObjectREFR& a_container, Indexes& a_indexes, bool a_steal);

    // The player takes every one of a_object a_container holds, as the container menu would: the pick-up
    // sound, the item marked stolen and a crime a witness sees when a_steal, the arrows an actor wore cleared.
    void TakeObject(RE::TESObjectREFR& a_container, RE::TESBoundObject& a_object, bool a_steal);

    // The player picks up a dropped reference listed in a_container's ExtraDroppedItemList (such as a dead
    // skeleton's weapon or shield lying beside the bones).
    void TakeDropped(RE::TESObjectREFR& a_container, std::uint32_t a_dropHandle);

    // Takes every listed item from a_container: one inventory walk for container items plus each dropped ref.
    void TakeAllObjects(RE::TESObjectREFR& a_container, const std::vector<Item>& a_items, bool a_steal);

    // What the player carries and can carry.
    [[nodiscard]] std::pair<double, double> Carry();
}
