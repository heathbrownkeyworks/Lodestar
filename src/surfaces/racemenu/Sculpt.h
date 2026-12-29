#pragma once

#include "surfaces/racemenu/Film.h"

// Sculpt (docs/contracts/racemenu.md, "menu: sculpt"): skee's head editor driven from the page. skee draws the
// head into a picture of its own (img://headMesh), which only the film's wireframeDisplay clip shows: while the
// editor is made, the film's _root is visible again with everything in it hidden but that clip, moved to the
// rect the page leaves for it. Every function here runs on the UI thread (Film::OnUI).
namespace Lodestar::RaceMenu::Sculpt
{
    // A page message that is sculpt's (sculpt, view, sculptVisible, hover, paint, orbit, pan, distance, brush,
    // brushData, mesh, history, undo, redo, clear, export, importFiles, import, importMatch, importCancel): handled,
    // and true. False for any other. a_parts is the message split on '|' (Film::Split); a_send answers the page.
    bool OnPage(const std::vector<std::string_view>& a_parts, const Send& a_send);

    // Is the editor made?
    [[nodiscard]] bool Made();

    // Releases the editor if it is made, as the film does before a race, sex or preset change and when the menu
    // ends: the film is hidden again, and the page is told {"sculpt": {"on": false}} through a_send when given.
    void Release(const Send& a_send = {});
}
