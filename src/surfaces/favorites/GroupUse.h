#pragma once

#include "surfaces/favorites/Groups.h"

namespace Lodestar::Favorites
{
    // What a group knows a favorite by: its form, and for an item the name the game shows for that very one,
    // tempering and the player's own enchantment names included. a_instance is the item's own data in the
    // pack, or null. Spells and shouts are known by their form alone.
    [[nodiscard]] ItemKey KeyOf(RE::TESForm& a_form, RE::ExtraDataList* a_instance);

    // What the player holds in a hand now, as a group would know it. Form 0 for an empty hand. Game thread.
    [[nodiscard]] ItemKey HeldKey(bool a_left);

    // Uses a group (0 to 7): the player equips, casts ready or takes every favorite in it, as far as hands,
    // voice and body have room. The group's off hand comes first and takes the left hand, then its main hand,
    // then the rest in the order they were put in:
    //   a one-handed weapon, a staff, a scroll or a spell for either hand goes to the right hand, the next one
    //   to the left; a two-handed weapon or spell needs both; a shield or a torch takes the left
    //   armor goes on unless a piece of the group already took one of its places
    //   a power or a shout takes the voice, the first one only
    //   potions, food and ingredients are taken, poisons last so they go on the weapon the group drew
    // With the group's options, both hands are emptied first, and what the player wears that the group has no
    // piece for comes off afterwards (shields and what the player cannot wear by choice are left).
    // A favorite that is no longer one (unfavorited, sold, forgotten) is taken out of the group, and a group
    // with nothing left to use changes nothing.
    // Game thread.
    void UseGroup(std::size_t a_group);
}
