#include "surfaces/widgets/Places.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>

namespace Lodestar::Widgets
{
    namespace
    {
        using Json = nlohmann::json;

        bool Finite(double a_value)
        {
            return std::isfinite(a_value);
        }

        bool IsCorner(std::string_view a_corner)
        {
            return a_corner == "tl" || a_corner == "tr" || a_corner == "bl" || a_corner == "br";
        }
    }

    bool NoCase::operator()(std::string_view a_left, std::string_view a_right) const
    {
        const auto lower = [](unsigned char a_char) { return static_cast<char>(std::tolower(a_char)); };
        return std::ranges::lexicographical_compare(a_left, a_right, {}, lower, lower);
    }

    bool Box::Overlaps(const Box& a_other) const
    {
        return x < a_other.Right() && a_other.x < Right() && y < a_other.Bottom() && a_other.y < Bottom();
    }

    std::vector<Zone> ZonesOf(const std::map<std::string, std::string, std::less<>>& a_layouts)
    {
        std::vector<Zone> zones;
        for (const auto& [view, text] : a_layouts) {
            const Json boxes = Json::parse(text, nullptr, false);
            if (!boxes.is_array()) {
                continue;
            }
            for (const Json& entry : boxes) {
                if (!entry.is_object()) {
                    continue;
                }
                const auto number = [&](const char* a_key) {
                    const auto found = entry.find(a_key);
                    return found != entry.end() && found->is_number() ? found->get<double>() : std::nan("");
                };
                const Box box{ number("x"), number("y"), number("w"), number("h") };
                if (!Finite(box.x) || !Finite(box.y) || !Finite(box.w) || !Finite(box.h) || box.w <= 0.0 || box.h <= 0.0) {
                    continue;
                }
                const auto name = entry.find("name");
                zones.push_back({ name != entry.end() && name->is_string() ? name->get<std::string>() : view, view, box });
            }
        }
        return zones;
    }

    Place PlaceOf(const Box& a_box, double a_width)
    {
        const bool right = a_box.x + a_box.w / 2.0 > a_width / 2.0;
        const bool bottom = a_box.y + a_box.h / 2.0 > kScreenHeight / 2.0;
        Place      place;
        place.corner = std::string{ bottom ? "b" : "t" } + (right ? "r" : "l");
        place.dx = right ? a_width - a_box.Right() : a_box.x;
        place.dy = bottom ? kScreenHeight - a_box.Bottom() : a_box.y;
        return place;
    }

    Box BoxAt(const Place& a_place, double a_w, double a_h, double a_width)
    {
        const bool right = a_place.corner.size() == 2 && a_place.corner[1] == 'r';
        const bool bottom = a_place.corner.size() == 2 && a_place.corner[0] == 'b';
        Box        box{ 0.0, 0.0, a_w, a_h };
        box.x = right ? a_width - a_place.dx - a_w : a_place.dx;
        box.y = bottom ? kScreenHeight - a_place.dy - a_h : a_place.dy;
        return OnScreen(box, a_width);
    }

    Box OnScreen(Box a_box, double a_width)
    {
        a_box.x = (std::max)(0.0, (std::min)(a_box.x, a_width - a_box.w));
        a_box.y = (std::max)(0.0, (std::min)(a_box.y, kScreenHeight - a_box.h));
        return a_box;
    }

    PlaceMap PlacesOf(const nlohmann::json& a_places)
    {
        PlaceMap places;
        if (!a_places.is_object()) {
            return places;
        }
        for (const auto& [key, entry] : a_places.items()) {
            if (!entry.is_object()) {
                continue;
            }
            const auto        cornerIt = entry.find("corner");
            const std::string corner = cornerIt != entry.end() && cornerIt->is_string() ? cornerIt->get<std::string>() : std::string{};
            const auto        dx = entry.find("dx");
            const auto        dy = entry.find("dy");
            if (key.empty() || !IsCorner(corner) || dx == entry.end() || !dx->is_number() || dy == entry.end() || !dy->is_number() ||
                !Finite(dx->get<double>()) || !Finite(dy->get<double>())) {
                continue;
            }
            places[key] = { corner, dx->get<double>(), dy->get<double>() };
        }
        return places;
    }

    nlohmann::json ToJson(const PlaceMap& a_places)
    {
        Json json = Json::object();
        for (const auto& [key, place] : a_places) {
            json[key] = { { "corner", place.corner }, { "dx", place.dx }, { "dy", place.dy } };
        }
        return json;
    }

    std::optional<Placed> ParsePlaced(std::string_view a_text)
    {
        const auto yBar = a_text.rfind('|');
        if (yBar == std::string_view::npos || yBar == 0) {
            return std::nullopt;
        }
        const auto xBar = a_text.rfind('|', yBar - 1);
        if (xBar == std::string_view::npos || xBar == 0) {
            return std::nullopt;
        }
        const auto number = [](std::string_view a_number) -> std::optional<double> {
            double     value = 0.0;
            const auto [end, error] = std::from_chars(a_number.data(), a_number.data() + a_number.size(), value);
            if (error != std::errc{} || end != a_number.data() + a_number.size() || !Finite(value)) {
                return std::nullopt;
            }
            return value;
        };
        const auto x = number(a_text.substr(xBar + 1, yBar - xBar - 1));
        const auto y = number(a_text.substr(yBar + 1));
        if (!x || !y) {
            return std::nullopt;
        }
        return Placed{ std::string{ a_text.substr(0, xBar) }, *x, *y };
    }

    std::vector<Box> Column(const std::optional<Box>& a_above, std::optional<double> a_left, const std::vector<Size>& a_sizes,
        const std::vector<Box>& a_obstacles, double a_width, double a_gap, double a_margin)
    {
        std::vector<Box> column;
        const double     left = a_left ? *a_left : a_above ? a_above->x : a_margin;
        double           bottom = a_above ? a_above->y - a_gap : kScreenHeight - a_margin;
        for (const Size& size : a_sizes) {
            Box box{ left, bottom - size.h, size.w, size.h };
            // Up past whatever is in the way, as often as it takes: one move can land on another obstacle. A box
            // pushed off the top stops there.
            for (bool moved = true; moved && box.y > 0.0;) {
                moved = false;
                for (const Box& obstacle : a_obstacles) {
                    if (box.Overlaps(obstacle)) {
                        box.y = obstacle.y - a_gap - box.h;
                        moved = true;
                    }
                }
            }
            box = OnScreen(box, a_width);
            column.push_back(box);
            bottom = box.y - a_gap;
        }
        return column;
    }

    std::vector<Zone> ZonesShown(const std::vector<Zone>& a_zones, bool a_frameOn)
    {
        std::vector<Zone> shown;
        for (const Zone& zone : a_zones) {
            if (a_frameOn || zone.view != "hud" || zone.name != "Follower frame") {
                shown.push_back(zone);
            }
        }
        return shown;
    }

    bool Movable(const Zone& a_zone)
    {
        return !(a_zone.view == "hud" && (a_zone.name == "Crosshair" || a_zone.name == "Prompt"));
    }

    std::vector<Zone> Moved(std::vector<Zone> a_zones, const PlaceMap& a_places, double a_width)
    {
        for (Zone& zone : a_zones) {
            const auto place = a_places.find(zone.name);
            if (place != a_places.end() && Movable(zone)) {
                zone.box = BoxAt(place->second, zone.box.w, zone.box.h, a_width);
                zone.placed = true;
            }
        }
        return a_zones;
    }

    std::map<std::string, Shift, std::less<>> ShiftsOf(const std::vector<Zone>& a_home, const std::vector<Zone>& a_moved)
    {
        std::map<std::string, Shift, std::less<>> shifts;
        for (std::size_t i = 0; i < a_home.size() && i < a_moved.size(); ++i) {
            if (a_moved[i].placed) {
                shifts[a_moved[i].name] = { a_moved[i].box.x - a_home[i].box.x, a_moved[i].box.y - a_home[i].box.y };
            }
        }
        return shifts;
    }

    Surroundings ColumnSurroundings(const std::vector<Zone>& a_zones, bool a_frameOn)
    {
        Surroundings result;
        for (const Zone& zone : ZonesShown(a_zones, a_frameOn)) {
            result.obstacles.push_back(zone.box);
            if (zone.view == "hud" && zone.name == "Vitals") {
                result.vitals = zone.box;
            } else if (zone.view == "hud" && zone.name == "Follower frame") {
                // Move the column right, 16 units past the frame's room.
                result.left = zone.box.x + zone.box.w + 16.0;
            }
        }
        return result;
    }
}
