#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/Settings.h"
#include "surfaces/map/MarkerArt.h"

// What the game tells its HUD movie about the compass, turned into what Lodestar's page is sent
// (docs/contracts/compass.md). No game or host headers here, so the unit tests build it on its own.
namespace Lodestar::Compass
{
    // The frame of the movie's marker clip that each special kind of marker is drawn with, as the movie keeps
    // them. 0: the movie did not say.
    struct Frames
    {
        int quest = 0;
        int questDoor = 0;
        int playerSet = 0;
        int enemy = 0;
        int locations = 0;  // a place the player has found is drawn with this frame plus its map marker type
        int undiscovered = 0;  // and one not found yet with this frame plus its type

        bool operator==(const Frames&) const = default;
    };

    enum class Kind
    {
        kQuest,
        kQuestDoor,  // the door on the way to a quest's target
        kPlayerSet,  // the marker the player put on the map
        kEnemy,
        kLocation,
        kUndiscovered,
        kOther  // a frame that fits none of the above
    };

    // What the page calls each kind.
    [[nodiscard]] constexpr const char* Name(Kind a_kind)
    {
        switch (a_kind) {
        case Kind::kQuest:
            return "quest";
        case Kind::kQuestDoor:
            return "door";
        case Kind::kPlayerSet:
            return "player";
        case Kind::kEnemy:
            return "foe";
        case Kind::kLocation:
            return "place";
        case Kind::kUndiscovered:
            return "undiscovered";
        default:
            return "other";
        }
    }

    struct What
    {
        Kind kind = Kind::kOther;
        int  type = 0;  // of a place: the game's map marker type (RE::MARKER_TYPE: 1 a city, 4 a cave, ...)

        bool operator==(const What&) const = default;
    };

    // What a marker drawn with a_frame is. A frame that is none of the four single ones belongs to the run
    // of places that starts nearest below it, found or not.
    // Believed, not seen: a place's frame is its run's first frame plus its map marker type.
    [[nodiscard]] constexpr What Classify(const Frames& a_frames, int a_frame)
    {
        if (a_frame <= 0) {
            return {};
        }
        if (a_frame == a_frames.quest) {
            return { Kind::kQuest };
        }
        if (a_frame == a_frames.questDoor) {
            return { Kind::kQuestDoor };
        }
        if (a_frame == a_frames.playerSet) {
            return { Kind::kPlayerSet };
        }
        if (a_frame == a_frames.enemy) {
            return { Kind::kEnemy };
        }
        const bool found = a_frames.locations > 0 && a_frame >= a_frames.locations;
        const bool unfound = a_frames.undiscovered > 0 && a_frame >= a_frames.undiscovered;
        if (unfound && (!found || a_frames.undiscovered > a_frames.locations)) {
            return { Kind::kUndiscovered, a_frame - a_frames.undiscovered };
        }
        if (found) {
            return { Kind::kLocation, a_frame - a_frames.locations };
        }
        return {};
    }

    // One marker as the game leaves it in the movie's CompassTargetDataA.
    struct Raw
    {
        double heading = 0;  // degrees, on the same scale as the player's angle
        double alpha = 0;    // 0 to 100, as the movie's _alpha
        int    frame = 0;
    };

    // What the plugin's hooks learned of one marker as the game added it (Markers.h), in the game's order.
    struct Detail
    {
        std::uint32_t id = 0;  // the target reference's form ID; for a quest, one number for each objective
        Kind          kind = Kind::kOther;  // as the hook saw it, for the log's pairing sample
        std::string   name;       // the place's, the person's or the quest target's name
        std::string   objective;  // of a quest or its door: the objective's text
        double        distance = 0;  // from the player, in game units
        double        rise = 0;      // how far above the player, in game units (below: less than 0)

        bool operator==(const Detail&) const = default;
    };

    // What the game last told its HUD movie, as it told it.
    struct Told
    {
        double              player = 0;   // SetCompassAngle's aPlayerAngle: the markers are placed about this
        double              compass = 0;  // its aCompassAngle: the strip is placed by this
        bool                show = false;  // its abShowCompass
        double              shout = 100;  // SetShoutMeterPercent's aPercent
        std::uint32_t       flashes = 0;  // how many times FlashShoutMeter was called
        Frames              frames;
        std::vector<Raw>    marks;
        std::vector<Detail> details;  // one for each of marks, or none: no hooks, or the counts differed
    };

    struct Mark
    {
        double             bearing = 0;  // where it stands on the strip, 0 to 360
        double             alpha = 1;    // 0 to 1
        What               what;
        bool               unknown = false;  // an undiscovered place the settings draw as "?"
        std::uint32_t      id = 0;           // its detail's id: 0 without one. Not sent
        int                detail = -1;      // where its detail is in Told::details. Not sent
        std::string_view   art;              // named place override (e.g. map-high-hrothgar, map-temple), empty when default
        std::optional<int> feet;             // rounded distance shown under the marker on the strip, when enabled

        bool operator==(const Mark&) const = default;
    };

    // What the label under the strip says of the marker the player faces.
    struct Focus
    {
        std::size_t        mark = 0;  // its place in Reading::marks
        std::string        name;      // empty: none is said (an undiscovered place)
        int                feet = 0;
        std::optional<int> rise;  // feet up (down: less than 0), only when worth saying

        bool operator==(const Focus&) const = default;
    };

    // What the Split Wings header above the compass shows: real-world time, in-game time, Tamrielic date,
    // and Skyrim season (winter, spring, summer, autumn). Left out when the setting is off or the strip is hidden.
    struct ClockInfo
    {
        std::string gameTime;  // e.g. "9:42 AM"
        std::string date;      // e.g. "Morndas, 17 Evening Star, 4E 201"
        std::string season;    // "winter", "spring", "summer", "autumn"
        std::string realTime;  // e.g. "9:33 AM"
        bool        night = false;

        bool operator==(const ClockInfo&) const = default;
    };

    // ---- The settings (the "compass" section) ---------------------------------------------------------------

    enum class QuestLabel
    {
        kObjective,  // a quest marker's label is the objective's text
        kTarget      // or who or where it points to
    };

    enum class Undiscovered
    {
        kShown,    // as the game has them: faint and unlit
        kUnknown,  // as "?"
        kHidden
    };

    enum class MarkerDistances
    {
        kQuest,  // always show distance beneath quest markers on the strip
        kAll,    // show distance beneath all non-enemy markers on the strip
        kOff     // only show distance in the faced marker's label
    };

    enum class DistanceUnits
    {
        kFeet,
        kMeters
    };

    inline constexpr int         kDefaultOpacity = 100;

    // What the page draws.
    struct Reading
    {
        double                   heading = 0;  // of the strip, 0 to 360: 0 north, 90 east
        bool                     strip = false;  // the game shows its compass. Without it only the voice is drawn
        double                   shout = 1;  // how far the voice has come back, 0 to 1
        std::uint32_t            flash = 0;
        std::vector<Mark>        marks;
        bool                     still = false;  // the player stands still (core/Stillness.h): the page fades the compass
        std::optional<Focus>     focus;
        std::optional<ClockInfo> clock;
        DistanceUnits            units = DistanceUnits::kFeet;
        int                      opacity = kDefaultOpacity;

        bool operator==(const Reading&) const = default;
    };

    struct Options
    {
        bool            details = true;  // the label under the strip
        bool            height = true;   // the height in it
        QuestLabel      questLabel = QuestLabel::kObjective;
        Undiscovered    undiscovered = Undiscovered::kShown;
        bool            foes = true;
        bool            inside = true;  // a walled city's places from outside (Markers.h)
        bool            clock = true;   // the clock, date and season along the top of the compass
        MarkerDistances markerDistances = MarkerDistances::kQuest;
        DistanceUnits   units = DistanceUnits::kFeet;
        int             opacity = kDefaultOpacity;
    };

    [[nodiscard]] inline Core::Json SettingDefaults()
    {
        return { { "details", true }, { "height", true }, { "questLabel", "objective" }, { "undiscovered", "shown" },
            { "foes", true }, { "inside", true }, { "clock", true }, { "markerDistances", "quest" }, { "units", "feet" },
            { "opacity", kDefaultOpacity } };
    }

    // The fields of the settings panel (SettingsStore::Describe), in the order shown.
    [[nodiscard]] inline Core::Json SettingFields()
    {
        using Core::Json;
        return Json::array({ Json{ { "key", "details" }, { "label", "Show what you face" } },
            Json{ { "key", "height" }, { "label", "Height arrow" } },
            Json{ { "key", "questLabel" }, { "label", "Quest marker shows" },
                { "choices", Json::array({ Json{ { "value", "objective" }, { "label", "The objective" } },
                                 Json{ { "value", "target" }, { "label", "Who or where" } } }) } },
            Json{ { "key", "undiscovered" }, { "label", "Undiscovered places" },
                { "choices", Json::array({ Json{ { "value", "shown" }, { "label", "Shown" } },
                                 Json{ { "value", "unknown" }, { "label", "As \"?\"" } },
                                 Json{ { "value", "hidden" }, { "label", "Hidden" } } }) } },
            Json{ { "key", "foes" }, { "label", "Enemy markers" } },
            Json{ { "key", "inside" }, { "label", "City places from outside" } },
            Json{ { "key", "clock" }, { "label", "Clock and date" } },
            Json{ { "key", "markerDistances" }, { "label", "Marker distances" },
                { "choices", Json::array({ Json{ { "value", "quest" }, { "label", "Quest markers" } },
                                 Json{ { "value", "all" }, { "label", "All markers" } },
                                 Json{ { "value", "off" }, { "label", "Only when facing" } } }) } },
            Json{ { "key", "units" }, { "label", "Distance units" },
                { "choices", Json::array({ Json{ { "value", "feet" }, { "label", "Feet" } },
                                 Json{ { "value", "meters" }, { "label", "Meters" } } }) } },
            Json{ { "key", "opacity" }, { "label", "Opacity" }, { "min", 0 }, { "max", 100 }, { "step", 5 }, { "unit", "%" } } });
    }

    // The settings as the file has them. A value missing or of the wrong kind is the default.
    [[nodiscard]] inline Options OptionsFrom(const Core::Json& a_settings)
    {
        Options    options;
        const auto flag = [&](const char* a_key, bool& a_value) {
            if (a_settings.is_object() && a_settings.contains(a_key) && a_settings[a_key].is_boolean()) {
                a_value = a_settings[a_key].get<bool>();
            }
        };
        const auto word = [&](const char* a_key) {
            return a_settings.is_object() && a_settings.contains(a_key) && a_settings[a_key].is_string() ?
                       a_settings[a_key].get<std::string>() :
                       std::string{};
        };
        flag("details", options.details);
        flag("height", options.height);
        flag("foes", options.foes);
        flag("inside", options.inside);
        flag("clock", options.clock);
        if (word("questLabel") == "target") {
            options.questLabel = QuestLabel::kTarget;
        }
        if (const std::string undiscovered = word("undiscovered"); undiscovered == "unknown") {
            options.undiscovered = Undiscovered::kUnknown;
        } else if (undiscovered == "hidden") {
            options.undiscovered = Undiscovered::kHidden;
        }
        if (const std::string md = word("markerDistances"); md == "all") {
            options.markerDistances = MarkerDistances::kAll;
        } else if (md == "off") {
            options.markerDistances = MarkerDistances::kOff;
        }
        if (word("units") == "meters") {
            options.units = DistanceUnits::kMeters;
        }
        if (a_settings.is_object()) {
            if (const auto it = a_settings.find("opacity"); it != a_settings.end() && it->is_number()) {
                options.opacity = std::clamp(static_cast<int>(std::lround(it->get<double>())), 0, 100);
            }
        }
        return options;
    }

    // ---- Clock, date and season -------------------------------------------------------------------------------

    // Standard Tamrielic month (0 = Morning Star .. 11 = Evening Star) to Skyrim season.
    [[nodiscard]] inline std::string_view SeasonForMonth(int a_month)
    {
        switch (((a_month % 12) + 12) % 12) {
        case 2:
        case 3:
        case 4:
            return "spring";
        case 5:
        case 6:
        case 7:
            return "summer";
        case 8:
        case 9:
        case 10:
            return "autumn";
        default:
            return "winter";
        }
    }

    [[nodiscard]] inline std::string_view DayName(int a_dayOfWeek)
    {
        static constexpr std::string_view kDays[] = { "Sundas", "Morndas", "Tirdas", "Middas", "Turdas", "Fredas", "Loredas" };
        return kDays[((a_dayOfWeek % 7) + 7) % 7];
    }

    [[nodiscard]] inline std::string_view MonthName(int a_month)
    {
        static constexpr std::string_view kMonths[] = { "Morning Star", "Sun's Dawn", "First Seed", "Rain's Hand",
            "Second Seed", "Midyear", "Sun's Height", "Last Seed", "Hearthfire", "Frostfall", "Sun's Dusk",
            "Evening Star" };
        return kMonths[((a_month % 12) + 12) % 12];
    }

    [[nodiscard]] inline std::string FormatClock12(int a_hour24, int a_minute)
    {
        const int   hour = ((a_hour24 % 24) + 24) % 24;
        const int   minute = std::clamp(a_minute, 0, 59);
        const int   hour12 = hour % 12 == 0 ? 12 : hour % 12;
        const char* suffix = hour >= 12 ? "PM" : "AM";
        return std::format("{}:{:02d} {}", hour12, minute, suffix);
    }

    // Formats Skyrim's calendar and the local wall clock for the Split Wings header above the compass.
    // a_dayName / a_monthName override the default English Tamrielic names when supplied (e.g. game GMSTs).
    [[nodiscard]] inline ClockInfo BuildClock(double a_gameHour, int a_dayOfWeek, int a_dayOfMonth, int a_month,
        int a_year, int a_realHour, int a_realMinute, std::string_view a_dayName = {},
        std::string_view a_monthName = {})
    {
        double clampedHour = std::isfinite(a_gameHour) ? std::fmod(a_gameHour, 24.0) : 0.0;
        if (clampedHour < 0.0) {
            clampedHour += 24.0;
        }
        int totalMinutes = static_cast<int>(std::floor(clampedHour * 60.0 + 1e-6));
        totalMinutes = ((totalMinutes % 1440) + 1440) % 1440;
        const int gameHour = totalMinutes / 60;
        const int gameMinute = totalMinutes % 60;

        const int              month = ((a_month % 12) + 12) % 12;
        const int              dayOfWeek = ((a_dayOfWeek % 7) + 7) % 7;
        const int              dayOfMonth = (std::max)(1, a_dayOfMonth);
        const int              year = (std::max)(0, a_year);
        const std::string_view dayText = !a_dayName.empty() ? a_dayName : DayName(dayOfWeek);
        const std::string_view monthText = !a_monthName.empty() ? a_monthName : MonthName(month);

        ClockInfo info;
        info.gameTime = FormatClock12(gameHour, gameMinute);
        info.date = std::format("{}, {} {}, 4E {}", dayText, dayOfMonth, monthText, year);
        info.season = std::string{ SeasonForMonth(month) };
        info.realTime = FormatClock12(a_realHour, a_realMinute);
        info.night = gameHour < 6 || gameHour >= 20;
        return info;
    }

    // ---- Distances --------------------------------------------------------------------------------------------

    inline constexpr double kFeetPerUnit = 0.046875;  // 128 units are 6 ft
    inline constexpr double kRiseFrom = 30.0;          // feet either way before the height is said

    // A distance in game units as feet: to 5 under a thousand, and to 10 from a thousand, so a player walking
    // does not change it every frame.
    [[nodiscard]] inline int Feet(double a_units)
    {
        const double feet = (std::max)(a_units * kFeetPerUnit, 0.0);
        return feet < 1000.0 ? static_cast<int>(std::round(feet / 5.0) * 5.0) : static_cast<int>(std::round(feet / 10.0) * 10.0);
    }

    // A height in game units as feet to 5, or nothing while it is under 30 ft either way.
    [[nodiscard]] inline std::optional<int> Rise(double a_units)
    {
        const double feet = a_units * kFeetPerUnit;
        if (!(std::abs(feet) >= kRiseFrom)) {
            return std::nullopt;
        }
        return static_cast<int>(std::round(feet / 5.0) * 5.0);
    }

    // Markers sent at most, the first the game lists.
    inline constexpr std::size_t kMost = 64;

    // An angle to a tenth of a degree, within 0 to 360: fine enough for a pixel of the strip, and coarse
    // enough that an angle that only trembles is not sent again.
    [[nodiscard]] inline double Tenths(double a_degrees)
    {
        if (!std::isfinite(a_degrees)) {
            return 0.0;
        }
        double tenths = std::fmod(std::round(a_degrees * 10.0), 3600.0);
        if (tenths < 0.0) {
            tenths += 3600.0;
        }
        return tenths / 10.0 + 0.0;  // never -0
    }

    // The movie puts a marker as far from the strip's middle as its heading is from the player's angle, and
    // moves the strip by the compass's angle. The page has one angle, the strip's, so a marker is sent as the
    // bearing that stands in the same place on that strip. The same number while the two angles agree.
    [[nodiscard]] inline double OnStrip(double a_heading, double a_player, double a_compass)
    {
        return Tenths(a_heading - a_player + a_compass);
    }

    // The game's 0 to 100 as a part of one, in steps of a_step hundredths.
    [[nodiscard]] inline double Part(double a_percent, int a_step)
    {
        if (!std::isfinite(a_percent)) {
            return 0.0;
        }
        return std::round(std::clamp(a_percent, 0.0, 100.0) / a_step) * a_step / 100.0;
    }

    // Each marker takes its detail from the same place in the game's list, when the hooks saw as many markers
    // as the movie was given; otherwise none does, for a guess would name the wrong place. The settings then
    // hide foes and undiscovered places, which needs no details: it works without the hooks.
    [[nodiscard]] inline Reading Read(const Told& a_told, const Options& a_options = {})
    {
        Reading reading;
        reading.heading = Tenths(a_told.compass);
        reading.strip = a_told.show;
        reading.shout = Part(a_told.shout, 1);
        reading.flash = a_told.flashes;
        reading.units = a_options.units;
        reading.opacity = a_options.opacity;
        if (!a_told.show) {
            return reading;
        }
        const bool paired = a_told.details.size() == a_told.marks.size();
        for (std::size_t at = 0; at < a_told.marks.size(); ++at) {
            if (reading.marks.size() == kMost) {
                break;
            }
            const Raw& raw = a_told.marks[at];
            // A marker the game has faded right out is not drawn.
            const double alpha = Part(raw.alpha, 5);
            if (!(alpha > 0.0)) {
                continue;
            }
            Mark mark{ OnStrip(raw.heading, a_told.player, a_told.compass), alpha, Classify(a_told.frames, raw.frame) };
            if (mark.what.kind == Kind::kEnemy && !a_options.foes) {
                continue;
            }
            if (mark.what.kind == Kind::kUndiscovered) {
                if (a_options.undiscovered == Undiscovered::kHidden) {
                    continue;
                }
                mark.unknown = a_options.undiscovered == Undiscovered::kUnknown;
            }
            if (paired && a_told.details[at].id != 0) {
                mark.id = a_told.details[at].id;
                mark.detail = static_cast<int>(at);
            }
            if (paired && std::isfinite(a_told.details[at].distance)) {
                const bool isQuest = mark.what.kind == Kind::kQuest || mark.what.kind == Kind::kQuestDoor;
                const bool wantsDist = (a_options.markerDistances == MarkerDistances::kQuest && isQuest) ||
                                       (a_options.markerDistances == MarkerDistances::kAll && mark.what.kind != Kind::kEnemy);
                if (wantsDist) {
                    mark.feet = Feet(a_told.details[at].distance);
                }
            }
            if (paired && (mark.what.kind == Kind::kLocation || mark.what.kind == Kind::kUndiscovered)) {
                mark.art = Map::CompassPlaceOverride(mark.what.type, a_told.details[at].name);
            }
            reading.marks.push_back(std::move(mark));
        }
        return reading;
    }

    // ---- The marker faced -------------------------------------------------------------------------------------

    inline constexpr double kFaceStart = 10.0;  // degrees from the middle a marker may be to become faced
    inline constexpr double kFaceKeep = 35.0;   // and to stay faced
    inline constexpr double kFaceDelay = 0.07;  // seconds a marker must be the nearest before it is faced
    inline constexpr double kTakeOver = 1.0;    // degrees nearer another must be to take the label

    // How far a bearing is from the strip's middle, the short way round.
    [[nodiscard]] inline double OffMiddle(double a_bearing, double a_heading)
    {
        return std::abs(std::fmod(std::fmod(a_bearing - a_heading, 360.0) + 540.0, 360.0) - 180.0);
    }

    // Which marker the player faces, kept from frame to frame by its id so it does not flicker: the nearest
    // the middle within kFaceStart, once it has been the nearest for kFaceDelay, kept until it is kFaceKeep
    // away or goes, unless another is nearer by more than kTakeOver for kFaceDelay. Game thread.
    class Facing
    {
    public:
        // The place in a_reading.marks of the marker faced, or nothing. a_seconds: since the last call.
        [[nodiscard]] std::optional<std::size_t> Update(const Reading& a_reading, double a_seconds)
        {
            // Of the marks with an id, the faced one and the waiting one (the nearer the middle of any that share
            // an id), and the nearest.
            std::optional<std::size_t> faced;
            std::optional<std::size_t> waiting;
            std::optional<std::size_t> nearest;
            const auto nearer = [&](std::optional<std::size_t>& a_best, std::size_t a_at) {
                if (!a_best || Off(a_reading, a_at) < Off(a_reading, *a_best)) {
                    a_best = a_at;
                }
            };
            for (std::size_t at = 0; at < a_reading.marks.size(); ++at) {
                const std::uint32_t id = a_reading.marks[at].id;
                if (id == 0) {
                    continue;
                }
                if (id == _faced) {
                    nearer(faced, at);
                }
                if (id == _pending) {
                    nearer(waiting, at);
                }
                nearer(nearest, at);
            }
            // Marks the hooks could not pair this frame: nothing is said, and what was faced is kept for the next.
            if (!nearest && !a_reading.marks.empty()) {
                return std::nullopt;
            }
            if (faced && Off(a_reading, *faced) > kFaceKeep) {
                faced.reset();
            }
            if (!faced) {
                _faced = 0;
            }
            // The one waiting its moment keeps waiting while it is within kTakeOver of the nearest, so two that
            // trade places every frame do not each start the wait again.
            const auto candidate =
                waiting && nearest && Off(a_reading, *waiting) <= Off(a_reading, *nearest) + kTakeOver ? waiting : nearest;
            const bool takes = candidate && Off(a_reading, *candidate) <= kFaceStart && a_reading.marks[*candidate].id != _faced &&
                               (!faced || Off(a_reading, *candidate) < Off(a_reading, *faced) - kTakeOver);
            if (!takes) {
                _pending = 0;
                return faced;
            }
            const std::uint32_t id = a_reading.marks[*candidate].id;
            _since = _pending == id ? _since + a_seconds : a_seconds;
            _pending = id;
            if (_since >= kFaceDelay - 1e-9) {
                _faced = id;
                _pending = 0;
                return candidate;
            }
            return faced;
        }

        void Reset()
        {
            _faced = 0;
            _pending = 0;
            _since = 0.0;
        }

    private:
        static double Off(const Reading& a_reading, std::size_t a_at)
        {
            return OffMiddle(a_reading.marks[a_at].bearing, a_reading.heading);
        }

        std::uint32_t _faced = 0;    // the id faced, or 0
        std::uint32_t _pending = 0;  // the id that is the nearest and waits its moment, or 0
        double        _since = 0.0;  // how long it has waited
    };

    // What the label says of the marker at a_mark: nothing when the details are off or its numbers make no
    // sense. A quest and its door say the objective or the target, by the setting, and the other when that one
    // is empty; an undiscovered place says no name.
    [[nodiscard]] inline std::optional<Focus> Describe(const Reading& a_reading, std::size_t a_mark, const Told& a_told,
        const Options& a_options)
    {
        if (!a_options.details || a_mark >= a_reading.marks.size()) {
            return std::nullopt;
        }
        const Mark& mark = a_reading.marks[a_mark];
        if (mark.detail < 0 || static_cast<std::size_t>(mark.detail) >= a_told.details.size()) {
            return std::nullopt;
        }
        const Detail& detail = a_told.details[static_cast<std::size_t>(mark.detail)];
        if (!std::isfinite(detail.distance) || !std::isfinite(detail.rise)) {
            return std::nullopt;
        }
        Focus focus{ a_mark };
        switch (mark.what.kind) {
        case Kind::kQuest:
        case Kind::kQuestDoor:
            {
                const bool target = a_options.questLabel == QuestLabel::kTarget;
                const auto& first = target ? detail.name : detail.objective;
                focus.name = !first.empty() ? first : (target ? detail.objective : detail.name);
                break;
            }
        case Kind::kUndiscovered:
            break;
        default:
            // The hook's word counts too: a movie whose frames could not be read makes every marker "other".
            if (detail.kind != Kind::kUndiscovered) {
                focus.name = detail.name;
            }
            break;
        }
        focus.feet = Feet(detail.distance);
        if (a_options.height) {
            focus.rise = Rise(detail.rise);
        }
        return focus;
    }

    // The shout's cooldown gauge is on (Shout::On): it shows the voice coming back, so the compass is told the
    // voice is back and draws no line, and no blink, of its own.
    inline void LeaveVoice(Reading& a_reading)
    {
        a_reading.shout = 1.0;
        a_reading.flash = 0;
    }

    // Whether the page has anything to draw: the strip, or a voice that is still coming back.
    [[nodiscard]] inline bool Draws(const Reading& a_reading)
    {
        return a_reading.strip || a_reading.shout < 1.0;
    }

    // The message for the page. When a_includeMarks is false, "marks" is omitted so the page keeps its last
    // marker array on heading-only ticks.
    [[nodiscard]] inline std::string Text(const Reading& a_reading, bool a_includeMarks = true)
    {
        Core::Json message{ { "heading", a_reading.heading },
            { "strip", a_reading.strip },
            { "shout", a_reading.shout },
            { "flash", a_reading.flash } };
        if (a_includeMarks) {
            Core::Json marks = Core::Json::array();
            for (const Mark& mark : a_reading.marks) {
                Core::Json one{ { "bearing", mark.bearing }, { "alpha", mark.alpha }, { "kind", Name(mark.what.kind) } };
                if (mark.what.kind == Kind::kLocation || mark.what.kind == Kind::kUndiscovered) {
                    one["type"] = mark.what.type;
                    if (!mark.art.empty()) {
                        one["art"] = mark.art;
                    }
                }
                if (mark.unknown) {
                    one["unknown"] = true;
                }
                if (mark.id != 0) {
                    one["id"] = mark.id;
                }
                if (mark.feet) {
                    one["feet"] = *mark.feet;
                }
                marks.push_back(std::move(one));
            }
            message["marks"] = std::move(marks);
        }
        // Sent only while it holds, so the message is as it was while the player moves.
        if (a_reading.still) {
            message["still"] = true;
        }
        if (a_reading.units == DistanceUnits::kMeters) {
            message["units"] = "meters";
        }
        if (a_reading.opacity != kDefaultOpacity) {
            message["opacity"] = a_reading.opacity;
        }
        if (const auto& focus = a_reading.focus) {
            Core::Json said{ { "mark", focus->mark }, { "feet", focus->feet } };
            if (!focus->name.empty()) {
                said["name"] = focus->name;
            }
            if (focus->rise) {
                said["rise"] = *focus->rise;
            }
            message["focus"] = std::move(said);
        }
        if (const auto& clock = a_reading.clock) {
            message["clock"] = Core::Json{ { "gameTime", clock->gameTime }, { "date", clock->date },
                { "season", clock->season }, { "realTime", clock->realTime }, { "night", clock->night } };
        }
        return message.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
    }

    // Whether a 5-byte 0xE8 call target at an AddMarker call site is safe to hook and chain:
    // either the game's own AddMarker, or an external trampoline/hook outside SkyrimSE.exe's
    // image (e.g. ScrabsPapyrusExtender's write_call<5> hook on UpdateQuests). A non-call (0)
    // or a call to a different address inside SkyrimSE.exe is refused.
    [[nodiscard]] constexpr bool IsChainableCallTarget(
        std::uintptr_t a_target,
        std::uintptr_t a_expected,
        std::uintptr_t a_imageBase,
        std::uintptr_t a_imageEnd)
    {
        if (a_target == 0) {
            return false;
        }
        if (a_target == a_expected) {
            return true;
        }
        return a_imageEnd > a_imageBase && (a_target < a_imageBase || a_target >= a_imageEnd);
    }
}
