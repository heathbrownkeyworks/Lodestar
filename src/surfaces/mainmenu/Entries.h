#pragma once

#include <string>
#include <string_view>

// What the main menu's surface makes of the game's movie that needs no game (MainMenu.cpp has the rest), so that
// the unit tests can build it.
namespace Lodestar::MainMenu
{
    // The id the page knows an entry by, from the entry's text in the movie's list, which is a key of the
    // game's translations: "$CONTINUE" is "continue", "$MOD MANAGER" is "mod-manager". Letters and digits in
    // lower case, anything else between them a dash. Empty for a text with neither.
    [[nodiscard]] inline std::string IdOf(std::string_view a_text)
    {
        std::string id;
        for (const char letter : a_text) {
            if ((letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9')) {
                id.push_back(letter);
            } else if (letter >= 'A' && letter <= 'Z') {
                id.push_back(static_cast<char>(letter - 'A' + 'a'));
            } else if (!id.empty() && id.back() != '-') {
                id.push_back('-');
            }
        }
        if (!id.empty() && id.back() == '-') {
            id.pop_back();
        }
        return id;
    }

    // The entries the page does itself when the plugin can: the movie's "$CONTINUE", "$NEW", "$LOAD" and
    // "$QUIT". Every other entry is a menu or a panel of the game's own.
    [[nodiscard]] constexpr bool Own(std::string_view a_id)
    {
        return a_id == "continue" || a_id == "new" || a_id == "load" || a_id == "quit";
    }

    // The game's entries that open a menu which pauses the game (the Credits Menu, the Tutorial Menu for Help,
    // by their flags in the CommonLib headers): the page steps aside for it and comes back when it closes.
    // For any other entry of the game's the main menu is the game's own until it is built again.
    [[nodiscard]] constexpr bool StepsAside(std::string_view a_id)
    {
        return a_id == "credits" || a_id == "help";
    }

    // Whether the game's movie is at its entries, by the state it keeps (StartMenu.strCurrentState): "Main",
    // or "MainStartAnim" while they come in. No state at all is a movie the game has yet to set up, which is
    // at its entries once it has. In any other state the player is in a part of the game's own menu (its
    // list of saves, a question), which the page must not take from under them.
    [[nodiscard]] constexpr bool AtEntries(std::string_view a_state)
    {
        return a_state.empty() || a_state == "Main" || a_state == "MainStartAnim";
    }
}
