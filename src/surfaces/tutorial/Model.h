#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "core/Settings.h"

namespace Lodestar::Tutorial::Model
{
    using ButtonResolver = std::function<std::string(std::string_view)>;

    // Normalizes a Scaleform button name or img:// filename ("E.png", "_RB.png", "Mouse1", "360_A") into the
    // label KeyCap.svelte expects ("E", "360_RB", "LMB", "360_A").
    [[nodiscard]] std::string CleanButtonName(std::string_view a_raw);

    // Converts a Skyrim user-event token ("Left Attack/Block", "Tween Menu") into a short display label for the
    // quick-reference controls strip.
    [[nodiscard]] std::string FriendlyAction(std::string_view a_event);

    // Parses Skyrim tutorial text into structured lines (arrays of plain strings and { "key", "action" }
    // objects). Prefers raw [Control] tokens when present and resolvable; falls back to Scaleform HTML
    // (<img src='img://...'>) if ApplyButtonArt has already run.
    [[nodiscard]] Core::Json ParseLines(std::string_view a_rawText, std::string_view a_htmlText,
        const ButtonResolver& a_resolve);

    // Builds the full state/update payload sent to web/packages/tutorial.
    [[nodiscard]] Core::Json BuildState(std::string_view a_title, std::string_view a_rawText,
        std::string_view a_htmlText, std::string_view a_button, std::uint32_t a_serial,
        const ButtonResolver& a_resolve);
}
