#pragma once

#include <array>
#include <cstdint>
#include <mutex>
#include <string_view>
#include <vector>

namespace Lodestar::Favorites
{
    // One favorite, told from every other: its form, and for an item the name of the one in the pack, so two
    // swords of one kind with different enchantments or temperings are two favorites. Spells and shouts have
    // no such name, and theirs is 0.
    struct ItemKey
    {
        std::uint32_t form{ 0 };
        std::uint32_t name{ 0 };

        friend bool operator==(const ItemKey&, const ItemKey&) = default;
    };

    // How a group is used, besides what is in it.
    struct GroupOptions
    {
        bool    unequipArmor{ false };  // what the player wears that the group has no piece for comes off
        bool    unequipHands{ false };  // both hands are emptied first
        ItemKey mainHand;               // the favorite of the group that goes to the right hand; form 0 for none
        ItemKey offHand;                // and the one for the left

        friend bool operator==(const GroupOptions&, const GroupOptions&) = default;
    };

    // The number an item's name is kept as. It goes in the save, so it never changes: 32-bit FNV-1a.
    [[nodiscard]] std::uint32_t NameHash(std::string_view a_name);

    // The player's favorite groups: eight sets of favorites, each to be used as one. A favorite can be in
    // several. They belong to the save game (the co-save record is the surface's, Favorites.h).
    //
    // Written on the game thread and read when the game saves, so it locks. No game or host headers here, so
    // the unit tests build it on its own.
    class Groups
    {
    public:
        static constexpr std::size_t kGroups = 8;
        static constexpr std::size_t kMost = 32;  // favorites in one group

        enum class Change
        {
            kNone,     // no such group
            kAdded,
            kRemoved,
            kFull,     // the group has kMost already: not added
        };

        // Puts the favorite in the group, or takes it out when it is in. One taken out is no longer the
        // group's main or off hand.
        Change Toggle(std::size_t a_group, ItemKey a_item);

        // The groups the favorite is in, lowest first.
        [[nodiscard]] std::vector<std::size_t> Of(ItemKey a_item) const;

        // A group's favorites, in the order they were added. Empty for no such group.
        [[nodiscard]] std::vector<ItemKey> Items(std::size_t a_group) const;

        // A group as a save had it. One favorite twice is kept once, and no more than kMost are kept.
        void Set(std::size_t a_group, const std::vector<ItemKey>& a_items);

        // Default options for no such group.
        [[nodiscard]] GroupOptions Options(std::size_t a_group) const;

        // A hand that names a favorite not in the group is set to none.
        void SetOptions(std::size_t a_group, GroupOptions a_options);

        // Replaces a_from with a_to across every group and its hand bindings (e.g. when tempering changes an
        // item's display name). True if at least one group was updated.
        bool Rebind(ItemKey a_from, ItemKey a_to);

        // Every group empty and its options as new.
        void Clear();

    private:
        mutable std::mutex                        _lock;
        std::array<std::vector<ItemKey>, kGroups> _groups;
        std::array<GroupOptions, kGroups>         _options;
    };

    // The groups of the game being played.
    [[nodiscard]] Groups& PlayerGroups();
}
