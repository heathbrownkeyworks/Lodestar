#pragma once

#include <string>
#include <string_view>

// Shared UTF-8 Win32 clipboard helpers used by Console and RaceMenu.
namespace Lodestar::Core::Clipboard
{
    [[nodiscard]] std::string ReadText();
    bool                      WriteText(std::string_view a_text);
}
