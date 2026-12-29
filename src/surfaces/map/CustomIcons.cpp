#include "surfaces/map/CustomIcons.h"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

namespace Lodestar::Map::CustomIcons
{
    namespace
    {
        std::once_flag                              g_loaded;
        std::unordered_map<RE::FormID, std::string> g_icons;

        RE::FormID ParseRefId(RE::TESDataHandler& a_data, std::string_view a_spec)
        {
            const auto bar = a_spec.find('|');
            if (bar == std::string_view::npos || bar == 0 || bar + 1 >= a_spec.size()) {
                return 0;
            }
            const auto mod = a_spec.substr(0, bar);
            auto       hex = a_spec.substr(bar + 1);
            if (hex.starts_with("0x") || hex.starts_with("0X")) {
                hex.remove_prefix(2);
            }
            RE::FormID local = 0;
            const auto [ptr, ec] = std::from_chars(hex.data(), hex.data() + hex.size(), local, 16);
            if (ec != std::errc{} || ptr != hex.data() + hex.size()) {
                return 0;
            }
            return a_data.LookupFormID(local, mod);
        }

        void LoadOnce()
        {
            auto* data = RE::TESDataHandler::GetSingleton();
            if (!data) {
                return;
            }
            std::error_code            ec;
            const std::filesystem::path dir{ "Data\\MapMarkers" };
            if (!std::filesystem::is_directory(dir, ec)) {
                return;
            }
            std::size_t files = 0;
            for (std::filesystem::directory_iterator dirIt{ dir, ec }, end; !ec && dirIt != end; dirIt.increment(ec)) {
                std::error_code fileEc;
                if (!dirIt->is_regular_file(fileEc) || fileEc || dirIt->path().extension() != ".json") {
                    continue;
                }
                std::ifstream in{ dirIt->path(), std::ios::binary };
                if (!in.good()) {
                    continue;
                }
                const auto parsed = nlohmann::json::parse(in, nullptr, false, /*ignore_comments=*/true);
                if (!parsed.is_object()) {
                    continue;
                }
                ++files;
                const auto it = parsed.find("mapMarkers");
                if (it == parsed.end() || !it->is_array()) {
                    continue;
                }
                for (const auto& row : *it) {
                    if (!row.is_object()) {
                        continue;
                    }
                    const auto refIt = row.find("refID");
                    const auto nameIt = row.find("iconName");
                    if (refIt == row.end() || !refIt->is_string() || nameIt == row.end() || !nameIt->is_string()) {
                        continue;
                    }
                    const auto icon = nameIt->get<std::string>();
                    if (icon.empty()) {
                        continue;
                    }
                    if (const RE::FormID id = ParseRefId(*data, refIt->get<std::string>()); id != 0) {
                        g_icons[id] = icon;
                    }
                }
            }
            if (!g_icons.empty()) {
                SKSE::log::info("[map] loaded {} custom marker icon mappings from {} Data/MapMarkers JSON file(s)", g_icons.size(), files);
            }
        }
    }

    std::string_view IconNameFor(RE::RefHandle a_ref)
    {
        if (a_ref == 0) {
            return {};
        }
        std::call_once(g_loaded, LoadOnce);
        if (g_icons.empty()) {
            return {};
        }
        const auto ref = RE::TESObjectREFR::LookupByHandle(a_ref);
        if (!ref) {
            return {};
        }
        const auto it = g_icons.find(ref->GetFormID());
        return it != g_icons.end() ? std::string_view{ it->second } : std::string_view{};
    }
}
