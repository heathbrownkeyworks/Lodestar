#include "surfaces/notifications/NotificationSettings.h"

#include <algorithm>
#include <cmath>

namespace Lodestar::Notifications
{
    namespace
    {
        struct Setting
        {
            const char* name;
            int         standard;
            int         least;
            int         most;
            // For the settings panel: its name there, how far one press moves it, and what it counts.
            const char* label;
            int         step;
            const char* unit;
        };

        constexpr Setting kSettings[] = {
            { "holdMs", 5000, 500, 60000, "A line stays", 250, "ms" },
            { "openMs", 620, 0, 3000, "The first lines coming in", 20, "ms" },
            { "closeMs", 560, 0, 3000, "The last lines leaving", 20, "ms" },
            { "rowInMs", 240, 0, 2000, "A line arriving", 20, "ms" },
            { "rowOutMs", 200, 0, 2000, "A line leaving", 20, "ms" },
            { "moveMs", 240, 0, 2000, "Lines closing up", 20, "ms" },
            { "maxRows", 3, 1, 3, "Most lines at once", 1, "" },
        };
    }

    Core::Json Defaults()
    {
        Core::Json defaults = Core::Json::object();
        for (const Setting& setting : kSettings) {
            defaults[setting.name] = setting.standard;
        }
        return defaults;
    }

    Core::Json Panel()
    {
        Core::Json fields = Core::Json::array();
        for (const Setting& setting : kSettings) {
            fields.push_back(Core::Json{ { "key", setting.name }, { "label", setting.label }, { "min", setting.least },
                { "max", setting.most }, { "step", setting.step }, { "unit", setting.unit } });
        }
        return { { "title", "Notifications" }, { "fields", std::move(fields) } };
    }

    Core::Json PageSettings(const Core::Json& a_settings)
    {
        Core::Json page = Core::Json::object();
        for (const Setting& setting : kSettings) {
            const double value = a_settings.value(setting.name, static_cast<double>(setting.standard));
            page[setting.name] = static_cast<int>(std::clamp(std::round(value), static_cast<double>(setting.least),
                static_cast<double>(setting.most)));
        }
        return page;
    }
}
