#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace Lodestar::Mcm
{
    // A picture a mod shows in place of options (LoadCustomContent), as the page can draw it.
    struct Logo
    {
        std::string url;  // a PNG as a data URL
        int         width = 0;
        int         height = 0;
    };

    // The mod's .dds under Interface\, read through the game's files (loose or in an archive), as a PNG. Nullopt
    // for a .swf, which no page can draw, and for a file that is missing or will not decode: the page then shows
    // its stand-in. Read once and kept for the rest of the session. Game thread.
    [[nodiscard]] std::optional<Logo> LogoOf(std::string_view a_source);
}
