#pragma once

#include "core/MenuShell.h"
#include "core/Settings.h"
#include "core/Takeover.h"

// The Journal's three tabs, each in a file of its own (Quests.cpp, Stats.cpp, System.cpp), and what the frame
// (Journal.cpp) gives them. The page has a part for each tab too (web/packages/journal/src). A part sends
// "<tab>|<anything>", which comes to the tab's OnPage without the "<tab>|", and the tab answers with Tell.
namespace Lodestar::Journal
{
    // The Journal's shell and its shadow. Game thread.
    [[nodiscard]] Core::MenuShell& Shell();
    [[nodiscard]] Core::Shadow&    Menu();

    // The open Journal's movie, or null. Game thread.
    [[nodiscard]] RE::GFxMovieView* Movie();

    // Sends the page's part for a_tab ("quests", "stats", "system") a message: it gets "tab": a_tab, which is
    // how the page's frame knows whose it is. Dropped when the page is not up. Game thread.
    void Tell(std::string_view a_tab, Core::Json a_message);

    // Calls one of the game's callbacks that answers (core/MovieCalls.h, Ask) on the open Journal: a_handler
    // gets the answer before this returns. False when nothing was asked. Game thread.
    bool Ask(const char* a_callback, std::span<const RE::GFxValue> a_arguments, RE::GFxFunctionHandler& a_handler);

    namespace Quests
    {
        // The game has just built the menu, on the thread it builds menus on: forget the last one, and listen
        // to this movie if the tab needs to (core/MovieCalls.h). Atomics and a_movie only.
        void Built(RE::GFxMovieView& a_movie);

        // A message from the tab's part of the page. Game thread.
        void OnPage(std::string_view a_message);

        // The quest selected on the page, as the movie passes it to the game when the Journal closes (the
        // second and third values of CloseMenu). Left undefined when none is. Game thread.
        void Selected(RE::GFxValue& a_id, RE::GFxValue& a_instance);
    }

    namespace Stats
    {
        void Built(RE::GFxMovieView& a_movie);
        void OnPage(std::string_view a_message);
    }

    namespace System
    {
        void Built(RE::GFxMovieView& a_movie);
        void OnPage(std::string_view a_message);

        // Sends the tab's part a message for one of the tab's pages below: { "<page>": a_message }, with what
        // every message of the tab has. Dropped when the page is not up. Game thread.
        void TellPage(std::string_view a_page, Core::Json a_message);

        // The game's own Journal, on its system tab, from here on: for a page that finds it cannot do what
        // the player asked of it. Game thread.
        void ToGame(std::string_view a_why);
    }

    // The system tab's pages that are Lodestar's own, each in a file of its own (Settings.cpp, Controls.cpp,
    // Help.cpp) with a part of the page's (web/packages/journal/src). The part sends
    // "system|<page>|<anything>", which comes to the page's OnPage without the "system|<page>|", and the page
    // answers with System::TellPage.
    namespace Settings
    {
        // As the tabs': the menu thread, with the menu just built. Atomics and a_movie only.
        void Built(RE::GFxMovieView& a_movie);

        // The page can be Lodestar's with this movie and this game. While it says no, the tab's entry opens
        // the game's own Journal instead. Game thread.
        [[nodiscard]] bool Own();

        // A message from the page's part. Game thread.
        void OnPage(std::string_view a_message);
    }

    namespace Controls
    {
        void               Built(RE::GFxMovieView& a_movie);
        [[nodiscard]] bool Own();
        void               OnPage(std::string_view a_message);
    }

    namespace Help
    {
        void               Built(RE::GFxMovieView& a_movie);
        [[nodiscard]] bool Own();
        void               OnPage(std::string_view a_message);
    }

    // The Lodestar Settings page (LodestarSettings.cpp): Lodestar's own settings, which need nothing of the
    // game's movie, so the page is always Lodestar's.
    namespace LodestarSettings
    {
        // The store the page reads and changes. Before the first Journal is built.
        void Use(Core::SettingsStore& a_settings);

        // A message from the page's part. Game thread.
        void OnPage(std::string_view a_message);

        // Cancels an in-progress key read if the Journal closes or disables while listening. Game thread.
        void Cancel();
    }
}
