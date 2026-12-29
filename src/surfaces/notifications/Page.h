#pragma once

#include "core/Settings.h"

// The notifications' view: one click-through HUD view over the whole screen that is shown while it has lines
// and hidden, at the page's word, once the last one has left. The page draws the lines in the upper left.
namespace Lodestar::Notifications::Page
{
    // Creates the view, hidden, the first time it is called. False when the host refused it. Game thread.
    bool Create();

    // The settings the page draws with (see PageSettings). Sent now if the page is up, and again each time
    // it mounts. Game thread.
    void Configure(const Core::Json& a_pageSettings);

    // Shows the view if it is hidden and sends it one line: "<number>|<kind>|<text>". a_kind is what the
    // line is about (Kinds.h), which the page picks its icon by, or empty. When the view exists but its page
    // has not mounted yet, buffers the line (bounded FIFO) and returns true so vanilla Flash does not draw it;
    // returns false only when no view exists. Any thread.
    bool Push(std::string_view a_kind, const char* a_text);

    // Hides the view whatever it is showing. Game thread.
    void Hide();
}
