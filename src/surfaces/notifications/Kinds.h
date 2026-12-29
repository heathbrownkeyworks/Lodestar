#pragma once

#include <string>
#include <string_view>

namespace Lodestar::Notifications
{
    // The game's own words for what became of an item, in the game's language: it ends an item's line with
    // one of them ("Iron Sword Added", "Torch (2) Removed"). Read from the game's settings when the tap goes
    // in (Tap.cpp); a word the game does not have stays empty.
    struct Words
    {
        std::string added;
        std::string removed;
    };

    // What a line is about, as the word the page picks its icon by: "added", "removed", or nothing for every
    // other line. The game hands a line over as text alone, so this is all that can be told of it without
    // reading its language.
    // No game or host headers here, so the unit tests build it on its own.
    [[nodiscard]] inline std::string_view KindOf(std::string_view a_line, const Words& a_words)
    {
        const auto ends = [&](const std::string& a_word) {
            return !a_word.empty() && a_line.size() > a_word.size() && a_line.ends_with(a_word);
        };
        if (ends(a_words.added)) {
            return "added";
        }
        if (ends(a_words.removed)) {
            return "removed";
        }
        return {};
    }
}
