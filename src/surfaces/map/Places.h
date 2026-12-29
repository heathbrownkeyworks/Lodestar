#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

// What Lodestar's location search lists of the map's markers, read from the map movie's own search
// (docs/contracts/map.md). No game headers here, so the unit tests build it on their own.
namespace Lodestar::Map
{
    // One of the movie's markers, as its search holds it.
    struct Place
    {
        int         index = -1;  // the marker's number in the movie (_root.MarkerClips.Marker<index>)
        std::string name;        // its _label
        int         type = 0;    // its markerType
        bool        found = true;  // false: seen, not yet discovered (isUndiscovered)
        std::string art;         // optional pre-resolved Lodestar icon name (e.g. for custom/CoMAP types > 66)
    };

    // The marker types the search lists: vanilla places 1 to 59, plus mod-added custom place types (> 66, e.g. CoMAP).
    // Excludes 0 (empty), 60 (unused), 61 (door), 62..64 (quest targets), 65 (custom destination), 66 (player).
    [[nodiscard]] constexpr bool Listed(int a_type)
    {
        return (a_type > 0 && a_type < 60) || a_type > 66;
    }

    // a_text without the spaces, tabs and line breaks round it.
    [[nodiscard]] inline std::string Trimmed(std::string_view a_text)
    {
        constexpr std::string_view kSpace = " \t\r\n";
        const auto first = a_text.find_first_not_of(kSpace);
        if (first == std::string_view::npos) {
            return {};
        }
        const auto last = a_text.find_last_not_of(kSpace);
        return std::string{ a_text.substr(first, last - first + 1) };
    }

    // The places the search shows, in its order: the listed types with a name, the name without the spaces
    // round it, by name whatever the case of its letters (as the movie's own list, which sorts its _label
    // with Array.CASEINSENSITIVE), and two of one name by their marker's number. Only A to Z have a case
    // here: other letters sort by their bytes.
    [[nodiscard]] inline std::vector<Place> ListedPlaces(std::vector<Place> a_markers)
    {
        std::vector<Place> places;
        places.reserve(a_markers.size());
        for (auto& marker : a_markers) {
            marker.name = Trimmed(marker.name);
            if (Listed(marker.type) && !marker.name.empty()) {
                places.push_back(std::move(marker));
            }
        }
        const auto lower = [](char a_letter) {
            return a_letter >= 'A' && a_letter <= 'Z' ? static_cast<char>(a_letter - 'A' + 'a') : a_letter;
        };
        std::ranges::sort(places, [&](const Place& a_one, const Place& a_other) {
            const auto& one = a_one.name;
            const auto& other = a_other.name;
            const auto  shorter = (std::min)(one.size(), other.size());
            for (std::size_t i = 0; i < shorter; ++i) {
                const auto x = static_cast<unsigned char>(lower(one[i]));
                const auto y = static_cast<unsigned char>(lower(other[i]));
                if (x != y) {
                    return x < y;
                }
            }
            if (one.size() != other.size()) {
                return one.size() < other.size();
            }
            return a_one.index < a_other.index;
        });
        return places;
    }

    // The message on 'find': { places: [{ index, name, type, found }], loading }.
    [[nodiscard]] inline nlohmann::json PlacesMessage(const std::vector<Place>& a_places, bool a_loading)
    {
        auto list = nlohmann::json::array();
        for (const auto& place : a_places) {
            nlohmann::json row{ { "index", place.index }, { "name", place.name }, { "type", place.type }, { "found", place.found } };
            if (!place.art.empty()) {
                row["art"] = place.art;
            }
            list.push_back(std::move(row));
        }
        return { { "places", std::move(list) }, { "loading", a_loading } };
    }

    // The marker's number in what the page sent on 'finder': "pick|<index>". -1 for anything else.
    [[nodiscard]] inline int PickedIndex(std::string_view a_message)
    {
        constexpr std::string_view kPick = "pick|";
        if (!a_message.starts_with(kPick) || a_message.size() == kPick.size() || a_message.size() > kPick.size() + 9) {
            return -1;
        }
        int index = 0;
        for (const char digit : a_message.substr(kPick.size())) {
            if (digit < '0' || digit > '9') {
                return -1;
            }
            index = index * 10 + (digit - '0');
        }
        return index;
    }
}
