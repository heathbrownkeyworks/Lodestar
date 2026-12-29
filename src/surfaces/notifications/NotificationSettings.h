#pragma once

#include "core/Settings.h"

namespace Lodestar::Notifications
{
    // The notification window's settings and their defaults (times in milliseconds):
    //   holdMs    how long a line stays
    //   openMs    the opening: the first lines come in together from the screen's edge
    //   closeMs   the closing: the last lines go back to it together
    //   rowInMs   a line arriving while others are up
    //   rowOutMs  a line leaving while others stay
    //   moveMs    lines closing up
    //   maxRows   the most lines shown at once
    [[nodiscard]] Core::Json Defaults();

    // How the settings panel offers them (Core::SettingsStore::Describe).
    [[nodiscard]] Core::Json Panel();

    // What the page is sent: those settings as whole numbers, each held inside the range the page can draw.
    [[nodiscard]] Core::Json PageSettings(const Core::Json& a_settings);
}
