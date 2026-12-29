#include "core/ThemeMessage.h"

#include <cstddef>
#include <cstring>

namespace Lodestar::Core
{
    LodestarAPI::ThemeMessage MakeThemeMessage(std::string_view a_theme, double a_scale)
    {
        LodestarAPI::ThemeMessage message{};
        message.version = LodestarAPI::kThemeMessageVersion;
        message.scale = static_cast<float>(a_scale);
        const std::size_t room = sizeof message.theme - 1;
        std::memcpy(message.theme, a_theme.data(), a_theme.size() < room ? a_theme.size() : room);
        return message;
    }
}
