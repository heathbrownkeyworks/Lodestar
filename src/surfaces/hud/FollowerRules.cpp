#include "surfaces/hud/FollowerRules.h"

#include <algorithm>
#include <cmath>

#include <nlohmann/json.hpp>

#include "surfaces/hud/Rules.h"

namespace Lodestar::FollowerRules
{
    double Share(float a_value, float a_max)
    {
        if (!std::isfinite(a_value) || !std::isfinite(a_max) || a_max <= 0.0f) {
            return 0.0;
        }
        const double fraction = std::clamp(static_cast<double>(a_value) / static_cast<double>(a_max), 0.0, 1.0);
        const double rounded = std::round(fraction * 100.0) / 100.0;
        return (fraction > 0.0 && rounded == 0.0) ? 0.01 : rounded;
    }

    std::string Style(std::string_view a_style)
    {
        return a_style == "chalkline" ? "chalkline" : "frost";
    }

    std::string EffectiveStyle(std::string_view a_style, std::size_t a_count)
    {
        return (Style(a_style) == "chalkline" || a_count > kFrostMost) ? "chalkline" : "frost";
    }

    std::string Message(std::span<const Member> a_party, bool a_still, std::string_view a_style)
    {
        auto members = nlohmann::json::array();
        for (const auto& member : a_party) {
            if (member.form == kPlayer) {
                continue;
            }
            if (members.size() == kMost) {
                break;
            }
            nlohmann::json entry = {
                { "id", member.form },
                { "name", member.name },
                { "file", member.file },
                { "near", member.nearby },
                { "beast", member.beast },
                { "raceId", member.raceId },
            };
            if (member.talking) {
                entry["talking"] = true;
            }
            if (member.nearby) {
                entry["hp"] = Share(member.health, member.healthMax);
                entry["mp"] = Share(member.magicka, member.magickaMax);
            }
            members.push_back(std::move(entry));
        }
        if (members.empty()) {
            return {};
        }

        const std::size_t count = members.size();
        nlohmann::json    message = { { "members", std::move(members) },
               { "style", EffectiveStyle(a_style, count) } };
        if (a_still) {
            message["still"] = true;
        }
        return message.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    }

    bool Shown(std::string_view a_mode)
    {
        return HudRules::Shows(HudRules::Piece::kHealth, a_mode) || a_mode == "DialogueMode";
    }
}
