#include "surfaces/favorites/Groups.h"

#include <algorithm>

namespace Lodestar::Favorites
{
    std::uint32_t NameHash(std::string_view a_name)
    {
        std::uint32_t hash = 2166136261u;
        for (const char letter : a_name) {
            hash ^= static_cast<unsigned char>(letter);
            hash *= 16777619u;
        }
        return hash;
    }

    Groups::Change Groups::Toggle(std::size_t a_group, ItemKey a_item)
    {
        if (a_group >= kGroups) {
            return Change::kNone;
        }
        const std::scoped_lock lock{ _lock };
        auto&                  group = _groups[a_group];
        if (const auto found = std::ranges::find(group, a_item); found != group.end()) {
            group.erase(found);
            auto& options = _options[a_group];
            options.mainHand = options.mainHand == a_item ? ItemKey{} : options.mainHand;
            options.offHand = options.offHand == a_item ? ItemKey{} : options.offHand;
            return Change::kRemoved;
        }
        if (group.size() >= kMost) {
            return Change::kFull;
        }
        group.push_back(a_item);
        return Change::kAdded;
    }

    std::vector<std::size_t> Groups::Of(ItemKey a_item) const
    {
        const std::scoped_lock   lock{ _lock };
        std::vector<std::size_t> groups;
        for (std::size_t i = 0; i < kGroups; ++i) {
            if (std::ranges::find(_groups[i], a_item) != _groups[i].end()) {
                groups.push_back(i);
            }
        }
        return groups;
    }

    std::vector<ItemKey> Groups::Items(std::size_t a_group) const
    {
        if (a_group >= kGroups) {
            return {};
        }
        const std::scoped_lock lock{ _lock };
        return _groups[a_group];
    }

    void Groups::Set(std::size_t a_group, const std::vector<ItemKey>& a_items)
    {
        if (a_group >= kGroups) {
            return;
        }
        const std::scoped_lock lock{ _lock };
        auto&                  group = _groups[a_group];
        group.clear();
        for (const ItemKey& item : a_items) {
            if (group.size() < kMost && std::ranges::find(group, item) == group.end()) {
                group.push_back(item);
            }
        }
    }

    GroupOptions Groups::Options(std::size_t a_group) const
    {
        if (a_group >= kGroups) {
            return {};
        }
        const std::scoped_lock lock{ _lock };
        return _options[a_group];
    }

    void Groups::SetOptions(std::size_t a_group, GroupOptions a_options)
    {
        if (a_group >= kGroups) {
            return;
        }
        const std::scoped_lock lock{ _lock };
        const auto&            group = _groups[a_group];
        for (ItemKey* hand : { &a_options.mainHand, &a_options.offHand }) {
            if (std::ranges::find(group, *hand) == group.end()) {
                *hand = {};
            }
        }
        _options[a_group] = a_options;
    }

    bool Groups::Rebind(ItemKey a_from, ItemKey a_to)
    {
        if (a_from == a_to || a_to.form == 0) {
            return false;
        }
        const std::scoped_lock lock{ _lock };
        bool                   changed = false;
        for (std::size_t i = 0; i < kGroups; ++i) {
            auto&      group = _groups[i];
            const auto it = std::ranges::find(group, a_from);
            if (it == group.end()) {
                continue;
            }
            if (std::ranges::find(group, a_to) != group.end()) {
                group.erase(it);
            } else {
                *it = a_to;
            }
            auto& options = _options[i];
            if (options.mainHand == a_from) {
                options.mainHand = a_to;
            }
            if (options.offHand == a_from) {
                options.offHand = a_to;
            }
            changed = true;
        }
        return changed;
    }

    void Groups::Clear()
    {
        const std::scoped_lock lock{ _lock };
        for (auto& group : _groups) {
            group.clear();
        }
        _options = {};
    }

    Groups& PlayerGroups()
    {
        static Groups groups;
        return groups;
    }
}
