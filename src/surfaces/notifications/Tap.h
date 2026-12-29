#pragma once

// Where plain notifications are taken from the game: the HUD movie's own ShowMessage, the function that puts
// a line in the corner list (docs/design/00-launch.md, section 2.2). A line the page takes is not drawn by the
// game as well; anything the page cannot take stays vanilla. Every line that comes by while the tap is on is
// also kept for the history screen (History.h), whichever of the two draws it.
namespace Lodestar::Notifications::Tap
{
    // Starts taking lines. False when Core has no HUD hook to give. Game thread.
    bool Install();

    // Stops taking lines at once. The HUD movie is put back as it was at the next HUD message, since the movie
    // may only be touched where the game itself touches it, and Core's hook is released right after. Game thread.
    void Remove();

    // A save is being written (SKSE's kSaveGame): once it is, the game's own "Save successful." is shown as a
    // line, if the tap is on. On a loading screen the line waits for the screen to close. Any thread.
    void Saved();

    // A game is loading: a save's line still waiting is dropped, since it would tell of the game left behind.
    void Loading();

    // Routes a notification line from another Lodestar surface (e.g. BestiaryWidget) through the same path as
    // HUDMovieBaseInstance.ShowMessage: translated, recorded in history, and pushed to the page. False when the
    // notifications surface is off or its page cannot draw it. Any thread.
    bool Push(const char* a_text);
}
