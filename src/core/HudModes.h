#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace Lodestar::Core
{
    // The game's HUD modes ("All", "DialogueMode", "TweenMode", ...). The game enters a mode with one message
    // and leaves it with another, and the mode entered last is the one in force. It also sends leaves for modes
    // it never entered ("MovementDisabled" after almost every change), which mean nothing.
    // Read from one play session's log, not from the game's code.
    class HudModes
    {
    public:
        // One mode message: a_show true enters the mode, false leaves it.
        void Note(std::string_view a_mode, bool a_show)
        {
            // A mode entered again moves to the top instead of being held twice.
            std::erase(_entered, a_mode);
            if (a_show) {
                _entered.emplace_back(a_mode);
            }
        }

        // The mode in force. Empty when none has been entered.
        [[nodiscard]] std::string Current() const { return _entered.empty() ? std::string{} : _entered.back(); }

        void Clear() { _entered.clear(); }

    private:
        std::vector<std::string> _entered;
    };
}
