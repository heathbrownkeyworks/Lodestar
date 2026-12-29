#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

// Where widgets stand on the screen (docs/contracts/widgets.md): the widget column, the places the player gives
// them, and Lodestar's own parts they keep out of. Everything is in full units of a 1080-line screen: the screen
// is 1080 units high and 1080 x width / height wide, and a box's x and y are its top left.
// No game headers here, so the unit tests build it on its own.
namespace Lodestar::Widgets
{
    inline constexpr double kScreenHeight = 1080.0;

    struct Box
    {
        double x = 0.0;
        double y = 0.0;
        double w = 0.0;
        double h = 0.0;

        [[nodiscard]] double Right() const { return x + w; }
        [[nodiscard]] double Bottom() const { return y + h; }
        [[nodiscard]] bool   Overlaps(const Box& a_other) const;

        bool operator==(const Box&) const = default;
    };

    // One of Lodestar's parts, as a page's layout message names it.
    struct Zone
    {
        std::string name;
        std::string view;  // the view that sent it
        Box         box;
        bool        placed = false;  // box is at a place the player gave it (Moved), not where its page has it
    };

    // Every page's last layout message (a JSON array of { name, x, y, w, h }), by view, read into zones. Boxes
    // with no room (no width or no height) and entries that are not boxes are left out.
    [[nodiscard]] std::vector<Zone> ZonesOf(const std::map<std::string, std::string, std::less<>>& a_layouts);

    // A place the player gave a widget, kept relative to the screen corner nearest the widget so it survives
    // other resolutions, aspect ratios and UI scales: the distance from that corner of the screen to the same
    // corner of the widget's box.
    struct Place
    {
        std::string corner;  // "tl", "tr", "bl" or "br"
        double      dx = 0.0;
        double      dy = 0.0;

        bool operator==(const Place&) const = default;
    };

    // Keys compared without regard to case: a widget's key starts with its script's name, which Papyrus may hand
    // over in another casing from one game to the next (a shipped default place must still find it).
    struct NoCase
    {
        using is_transparent = void;
        [[nodiscard]] bool operator()(std::string_view a_left, std::string_view a_right) const;
    };

    // Places by widget key or part name.
    using PlaceMap = std::map<std::string, Place, NoCase>;

    // The place for a box on a screen a_width units wide.
    [[nodiscard]] Place PlaceOf(const Box& a_box, double a_width);

    // The top left of a box of a_w by a_h at a_place, on a screen a_width units wide, kept on the screen.
    [[nodiscard]] Box BoxAt(const Place& a_place, double a_w, double a_h, double a_width);

    // A box moved as little as it takes to be wholly on a screen a_width units wide (or to its top left, when
    // it is larger than the screen).
    [[nodiscard]] Box OnScreen(Box a_box, double a_width);

    // Lodestar.json's widgets.places: an object from widget key to { corner, dx, dy }. Entries that do not read
    // as a place are left out.
    [[nodiscard]] PlaceMap PlacesOf(const nlohmann::json& a_places);
    [[nodiscard]] nlohmann::json                            ToJson(const PlaceMap& a_places);

    // The arrange view's "place|<key>|<x>|<y>" without its "place|": the key (which has a bar of its own, between
    // the script and the movie) and the place. Nullopt when it does not read so.
    struct Placed
    {
        std::string key;
        double      x = 0.0;
        double      y = 0.0;
    };
    [[nodiscard]] std::optional<Placed> ParsePlaced(std::string_view a_text);

    // The widget column: above a_above (the vitals' room; nullopt when the HUD page has sent
    // none), its left edge on a_above's left edge, widgets of a_sizes stacked upward in order a_gap apart. A
    // widget that would overlap one of a_obstacles goes up past it. Without a_above the column starts a_margin
    // from the screen's bottom left corner. A widget that runs off the top stays at the top. a_left, when given, is
    // the column's left edge in place of a_above's (beside the follower frame).
    struct Size
    {
        double w = 0.0;
        double h = 0.0;
    };
    [[nodiscard]] std::vector<Box> Column(const std::optional<Box>& a_above, std::optional<double> a_left, const std::vector<Size>& a_sizes,
        const std::vector<Box>& a_obstacles, double a_width, double a_gap = 8.0, double a_margin = 56.0);

    // The zones that count: the HUD page always sends its "Follower frame" room (it cannot tell the frame off
    // from no followers), so with a_frameOn false that one is left out, as an obstacle and in the arrange view.
    [[nodiscard]] std::vector<Zone> ZonesShown(const std::vector<Zone>& a_zones, bool a_frameOn);

    // What the column reads from the zones: the vitals' room, the left edge beside the follower frame (only while
    // a_frameOn; 16 units past its room), and every room the column keeps out of.
    struct Surroundings
    {
        std::optional<Box>    vitals;
        std::optional<double> left;
        std::vector<Box>      obstacles;
    };
    [[nodiscard]] Surroundings ColumnSurroundings(const std::vector<Zone>& a_zones, bool a_frameOn);

    // ---- Lodestar's own parts, moved by the player (docs/contracts/widgets.md, "Parts") ------------------------

    // A part the player may move: every one but the crosshair (it stays where the game aims).
    [[nodiscard]] bool Movable(const Zone& a_zone);

    // a_zones with every movable one that has a place in a_places (by its name) at that place, on a screen
    // a_width units wide, and marked placed. Its size is its page's.
    [[nodiscard]] std::vector<Zone> Moved(std::vector<Zone> a_zones, const PlaceMap& a_places, double a_width);

    // How far each placed part of a_zones (as Moved gives them) stands from where its page has it, by name: what
    // the pages are told to move their parts by. a_home is the same zones before Moved.
    struct Shift
    {
        double dx = 0.0;
        double dy = 0.0;

        bool operator==(const Shift&) const = default;
    };
    [[nodiscard]] std::map<std::string, Shift, std::less<>> ShiftsOf(const std::vector<Zone>& a_home, const std::vector<Zone>& a_moved);
}
