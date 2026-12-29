#include "surfaces/notifications/History.h"

namespace Lodestar::Notifications
{
    void History::Add(std::string a_text, std::string a_when)
    {
        if (a_text.empty()) {
            return;
        }
        const std::scoped_lock lock{ _lock };
        if (_lines.size() >= _most) {
            _lines.pop_front();
        }
        _lines.push_back({ std::move(a_text), std::move(a_when) });
    }

    Core::Json History::List() const
    {
        const std::scoped_lock lock{ _lock };
        Core::Json             list = Core::Json::array();
        for (auto line = _lines.rbegin(); line != _lines.rend(); ++line) {
            list.push_back(Core::Json{ { "text", line->text }, { "when", line->when } });
        }
        return list;
    }

    History& Lines()
    {
        static History lines{ 200 };
        return lines;
    }
}
