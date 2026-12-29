#pragma once

#include <string>

#include "core/Settings.h"

namespace Lodestar::Core
{
    // The theme every page starts in. Its tokens sit on :root in data/Magelight/Lodestar/shared/tokens.css;
    // any other theme is a block under html[data-theme="<id>"] in the same file.
    inline constexpr const char* kDefaultTheme = "skyrim";

    // Lodestar's UI scale: what is in the menus' frames (type, icons, rows) against the frames themselves,
    // which stay as large as they are. Sent to every page with the theme (--ls-scale in tokens.css, which has
    // the same default). The "core" section's "scale", set on the Journal's Lodestar Settings page: from
    // kUiScaleMin to kUiScaleMax, a kUiScaleStep at a time. The most is a step under where text first outgrows
    // its room (at 1.15, a System entry with a note beside it, and a name in the Favorites' hotkey bar).
    inline constexpr double kUiScale = 0.8;
    inline constexpr double kUiScaleMin = 0.5;
    inline constexpr double kUiScaleMax = 1.1;
    inline constexpr double kUiScaleStep = 0.05;

    // Core's own section of the settings file, "core".
    [[nodiscard]] Json CoreDefaults();

    // How the settings panel offers that section (SettingsStore::Describe).
    [[nodiscard]] Json CorePanel();

    // The theme the "core" settings ask for. A theme Lodestar does not ship gives the default one, with
    // a_known set to false.
    [[nodiscard]] std::string ThemeOf(const Json& a_core, bool& a_known);

    // A UI scale as Lodestar takes it: inside kUiScaleMin to kUiScaleMax, on a kUiScaleStep. What is not a
    // number gives the default.
    [[nodiscard]] double ScaleOf(const Json& a_scale);
}
