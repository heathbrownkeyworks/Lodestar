#include "surfaces/mcm/Stars.h"

#include <algorithm>
#include <cctype>

namespace Lodestar::Mcm::Stars
{
    namespace
    {
        bool SameText(std::string_view a_a, std::string_view a_b)
        {
            if (a_a.size() != a_b.size()) {
                return false;
            }
            for (std::size_t i = 0; i < a_a.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(a_a[i])) != std::tolower(static_cast<unsigned char>(a_b[i]))) {
                    return false;
                }
            }
            return true;
        }

        std::string_view Trim(std::string_view a_text)
        {
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.front()))) {
                a_text.remove_prefix(1);
            }
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.back()))) {
                a_text.remove_suffix(1);
            }
            return a_text;
        }
    }

    Tier TierFromInt(int a_value) noexcept
    {
        switch (a_value) {
        case 1:
            return Tier::kBronze;
        case 2:
            return Tier::kSilver;
        case 3:
            return Tier::kGold;
        default:
            return Tier::kNone;
        }
    }

    std::string_view TierName(Tier a_tier) noexcept
    {
        switch (a_tier) {
        case Tier::kBronze:
            return "bronze";
        case Tier::kSilver:
            return "silver";
        case Tier::kGold:
            return "gold";
        default:
            return "none";
        }
    }

    Tier TierFromName(std::string_view a_text) noexcept
    {
        const auto s = Trim(a_text);
        if (SameText(s, "gold") || s == "3") {
            return Tier::kGold;
        }
        if (SameText(s, "silver") || s == "2") {
            return Tier::kSilver;
        }
        if (SameText(s, "bronze") || s == "1") {
            return Tier::kBronze;
        }
        return Tier::kNone;
    }

    Tier Store::Of(std::string_view a_name, std::string_view a_file) const
    {
        // Prefer an exact (name, file) match, falling back to a file-less entry with the same name.
        Tier fallback = Tier::kNone;
        for (const auto& entry : _mods) {
            if (!SameText(entry.name, a_name)) {
                continue;
            }
            if (SameText(entry.file, a_file)) {
                return entry.tier;
            }
            if (entry.file.empty() && fallback == Tier::kNone) {
                fallback = entry.tier;
            }
        }
        return fallback;
    }

    bool Store::Set(std::string_view a_name, std::string_view a_file, Tier a_tier)
    {
        if (a_name.empty() && a_file.empty()) {
            return false;
        }
        auto it = std::ranges::find_if(_mods, [&](const ModStar& a_entry) {
            return SameText(a_entry.name, a_name) && SameText(a_entry.file, a_file);
        });
        // If clearing and only a file-less legacy entry matches, remove that too.
        if (it == _mods.end() && a_tier == Tier::kNone && !a_file.empty()) {
            it = std::ranges::find_if(_mods, [&](const ModStar& a_entry) {
                return SameText(a_entry.name, a_name) && a_entry.file.empty();
            });
        }
        if (a_tier == Tier::kNone) {
            if (it == _mods.end()) {
                return false;
            }
            _mods.erase(it);
            return true;
        }
        if (it != _mods.end()) {
            if (it->tier == a_tier) {
                return false;
            }
            it->tier = a_tier;
            return true;
        }
        _mods.push_back(ModStar{ std::string{ a_name }, std::string{ a_file }, a_tier });
        return true;
    }

    Json Store::ToJson() const
    {
        Json mods = Json::array();
        for (const auto& entry : _mods) {
            if (entry.tier == Tier::kNone) {
                continue;
            }
            mods.push_back(Json{
                { "name", entry.name },
                { "file", entry.file },
                { "tier", TierName(entry.tier) },
            });
        }
        return Json{
            { "version", 1 },
            { "mods", std::move(mods) },
        };
    }

    Store Store::FromJson(const Json& a_json)
    {
        Store store;
        if (!a_json.is_object() || !a_json.contains("mods") || !a_json["mods"].is_array()) {
            return store;
        }
        for (const auto& item : a_json["mods"]) {
            if (!item.is_object()) {
                continue;
            }
            const std::string name = item.contains("name") && item["name"].is_string() ? item["name"].get<std::string>() : std::string{};
            const std::string file = item.contains("file") && item["file"].is_string() ? item["file"].get<std::string>() : std::string{};
            Tier              tier = Tier::kNone;
            if (item.contains("tier")) {
                if (item["tier"].is_string()) {
                    tier = TierFromName(item["tier"].get_ref<const std::string&>());
                } else if (item["tier"].is_number_integer()) {
                    tier = TierFromInt(item["tier"].get<int>());
                }
            }
            if (tier != Tier::kNone) {
                store.Set(name, file, tier);
            }
        }
        return store;
    }
}
