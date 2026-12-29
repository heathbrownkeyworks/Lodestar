#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// Pure SkyMessage (Papyrus MessageBox) state store (no game or SKSE headers, unit tested in
// tests/SkyMessageTests.cpp).
namespace Lodestar::Message::SkyMessageRules
{
    [[nodiscard]] inline std::vector<std::string> FilterButtons(std::vector<std::string> a_buttons)
    {
        std::erase_if(a_buttons, [](const std::string& a_text) { return a_text.empty(); });
        return a_buttons;
    }

    class Store
    {
    public:
        struct Entry
        {
            std::vector<std::string>     buttons;
            std::optional<std::uint32_t> result;
        };

        // Allocates the next positive int32 ID (starting at 1, wrapping INT32_MAX -> 1 and
        // skipping any ID still tracked), records the pending entry, and returns the ID.
        [[nodiscard]] std::int32_t Begin(std::vector<std::string> a_buttons)
        {
            std::int32_t id = AllocateId();
            entries_.emplace(id, Entry{ std::move(a_buttons), std::nullopt });
            return id;
        }

        // Records the player's button choice for an active entry. Returns false if the ID is
        // non-positive or no longer tracked (e.g. deleted or cleared across a load).
        bool Complete(std::int32_t a_id, std::uint32_t a_buttonIndex)
        {
            if (a_id <= 0) {
                return false;
            }
            const auto it = entries_.find(a_id);
            if (it == entries_.end()) {
                return false;
            }
            it->second.result = a_buttonIndex;
            return true;
        }

        [[nodiscard]] bool IsAvailable(std::int32_t a_id) const
        {
            if (a_id <= 0) {
                return false;
            }
            const auto it = entries_.find(a_id);
            return it != entries_.end() && it->second.result.has_value();
        }

        [[nodiscard]] std::string TakeResultText(std::int32_t a_id, bool a_deleteOnAccess = true)
        {
            if (a_id <= 0) {
                return {};
            }
            const auto it = entries_.find(a_id);
            if (it == entries_.end() || !it->second.result.has_value()) {
                return {};
            }
            const std::uint32_t index = *it->second.result;
            std::string         text;
            if (index < it->second.buttons.size()) {
                text = it->second.buttons[index];
            }
            if (a_deleteOnAccess) {
                entries_.erase(it);
            }
            return text;
        }

        [[nodiscard]] std::int32_t TakeResultIndex(std::int32_t a_id, bool a_deleteOnAccess = true)
        {
            if (a_id <= 0) {
                return -1;
            }
            const auto it = entries_.find(a_id);
            if (it == entries_.end() || !it->second.result.has_value()) {
                return -1;
            }
            const auto index = static_cast<std::int32_t>(*it->second.result);
            if (a_deleteOnAccess) {
                entries_.erase(it);
            }
            return index;
        }

        void Delete(std::int32_t a_id)
        {
            if (a_id <= 0) {
                return;
            }
            entries_.erase(a_id);
        }

        // Drops pending entries on load/new game while keeping nextId_ monotonic so stale
        // pre-load IDs cannot collide with newly created boxes.
        void ClearSession()
        {
            entries_.clear();
        }

        [[nodiscard]] std::size_t PendingCount() const noexcept
        {
            return entries_.size();
        }

    private:
        [[nodiscard]] std::int32_t AllocateId()
        {
            constexpr std::int32_t kMaxId = (std::numeric_limits<std::int32_t>::max)();
            while (true) {
                const std::int32_t candidate = nextId_;
                nextId_ = (nextId_ >= kMaxId) ? 1 : (nextId_ + 1);
                if (candidate > 0 && !entries_.contains(candidate)) {
                    return candidate;
                }
            }
        }

        std::int32_t                          nextId_ = 1;
        std::unordered_map<std::int32_t, Entry> entries_;
    };
}
