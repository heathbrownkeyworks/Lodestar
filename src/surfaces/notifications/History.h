#pragma once

#include <deque>
#include <mutex>
#include <string>

#include "core/Settings.h"

namespace Lodestar::Notifications
{
    // The notifications of this session, for the history screen: the newest lines, each with the game's own
    // date and time when it came. Kept in memory only, so it starts empty each time the game does, and loading
    // a save does not change it.
    //
    // Lines come in on whichever thread the game shows them and are read on the game thread, so it locks.
    // No game or host headers here, so the unit tests build it on its own.
    class History
    {
    public:
        // a_most: how many lines are kept. The oldest goes when one more comes.
        explicit History(std::size_t a_most) :
            _most(a_most)
        {}

        // A line without text is not kept.
        void Add(std::string a_text, std::string a_when);

        // The newest first: [ { "text": ..., "when": ... } ]
        [[nodiscard]] Core::Json List() const;

    private:
        struct Line
        {
            std::string text;
            std::string when;
        };

        const std::size_t  _most;
        mutable std::mutex _lock;
        std::deque<Line>   _lines;
    };

    // The one the tap writes and the history screen reads.
    [[nodiscard]] History& Lines();
}
