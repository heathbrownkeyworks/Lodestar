#include "surfaces/widgets/Ids.h"

#include <algorithm>

namespace Lodestar::Widgets
{
    std::string QuestTagOf(std::string_view a_client)
    {
        const auto open = a_client.find('<');
        if (open == std::string_view::npos) {
            return {};
        }
        const auto close = a_client.find('>', open + 1);
        if (close == std::string_view::npos || close <= open + 1) {
            return {};
        }
        std::string_view inner = a_client.substr(open + 1, close - open - 1);
        if (const auto paren = inner.rfind(" ("); paren != std::string_view::npos && inner.ends_with(')')) {
            inner = inner.substr(0, paren);
        }
        while (!inner.empty() && inner.front() == ' ') {
            inner.remove_prefix(1);
        }
        while (!inner.empty() && inner.back() == ' ') {
            inner.remove_suffix(1);
        }
        return std::string{ inner };
    }

    std::string WidgetKeyOf(std::string_view a_script, std::string_view a_source, std::string_view a_client, bool a_duplicate)
    {
        std::string key;
        key.reserve(a_script.size() + 1 + a_source.size());
        key.append(a_script);
        key.push_back('|');
        key.append(a_source);
        if (!a_duplicate) {
            return key;
        }
        const std::string tag = QuestTagOf(a_client);
        key.push_back('|');
        key.append(tag.empty() ? a_client : std::string_view{ tag });
        return key;
    }

    int Ids::Take(const std::string& a_key, int a_saved)
    {
        if (a_key.empty()) {
            return -1;
        }
        if (const auto held = std::ranges::find(_holders, a_key); held != _holders.end()) {
            return static_cast<int>(held - _holders.begin());
        }
        if (a_saved >= 0 && a_saved < kCount && _holders[a_saved].empty()) {
            _holders[a_saved] = a_key;
            return a_saved;
        }
        const auto free = std::ranges::find_if(_holders, [](const std::string& a_holder) { return a_holder.empty(); });
        if (free == _holders.end()) {
            return -1;
        }
        *free = a_key;
        return static_cast<int>(free - _holders.begin());
    }

    void Ids::Clear()
    {
        _holders.fill({});
    }

    const std::string& Ids::Holder(int a_id) const
    {
        static const std::string none;
        return a_id >= 0 && a_id < kCount ? _holders[a_id] : none;
    }
}
