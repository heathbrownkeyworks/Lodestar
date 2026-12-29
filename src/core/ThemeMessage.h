#pragma once

#include <string_view>

#include "LodestarAPI.h"

namespace Lodestar::Core
{
    // The message Lodestar sends other plugins (api/LodestarAPI.h). An id longer than the message has room for
    // is cut to 31 characters, so the id there always ends in a null.
    [[nodiscard]] LodestarAPI::ThemeMessage MakeThemeMessage(std::string_view a_theme, double a_scale);
}
