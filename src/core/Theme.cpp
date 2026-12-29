#include "core/Theme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace Lodestar::Core
{
    namespace
    {
        struct Theme
        {
            std::string_view id;
            std::string_view label;  // its name in the settings panel
        };

        // The default theme (shared/tokens.css) and one entry per theme file in shared/themes/.
        constexpr std::array<Theme, 5> kThemes{
            { { kDefaultTheme, "Lodestar" }, { "regal", "Regal" }, { "obsidian", "Obsidian" }, { "frost", "Frost" }, { "ostim", "OStim" } }
        };
    }

    Json CoreDefaults()
    {
        return { { "theme", kDefaultTheme }, { "scale", kUiScale }, { "cheats", true } };
    }

    Json CorePanel()
    {
        Json choices = Json::array();
        for (const Theme& theme : kThemes) {
            choices.push_back(Json{ { "value", std::string{ theme.id } }, { "label", std::string{ theme.label } } });
        }
        Json fields = Json::array();
        fields.push_back(Json{ { "key", "theme" }, { "label", "Theme" }, { "choices", std::move(choices) } });
        fields.push_back(Json{ { "key", "cheats" }, { "label", "Enable Cheats" } });
        return { { "title", "Lodestar" }, { "fields", std::move(fields) } };
    }

    std::string ThemeOf(const Json& a_core, bool& a_known)
    {
        std::string theme = a_core.value("theme", std::string{ kDefaultTheme });
        a_known = std::ranges::find(kThemes, theme, &Theme::id) != kThemes.end();
        return a_known ? theme : std::string{ kDefaultTheme };
    }

    double ScaleOf(const Json& a_scale)
    {
        if (!a_scale.is_number()) {
            return kUiScale;
        }
        const double steps = std::round(std::clamp(a_scale.get<double>(), kUiScaleMin, kUiScaleMax) / kUiScaleStep);
        return std::round(steps * kUiScaleStep * 100.0) / 100.0;
    }
}
