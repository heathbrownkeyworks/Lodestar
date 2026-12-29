#include "surfaces/map/Glow.h"

#include "surfaces/map/MarkerParts.h"

#include "surfaces/map/Places.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <mutex>
#include <numbers>
#include <string>
#include <string_view>

namespace Lodestar::Map::Glow
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        // The glow is a clip of Lodestar's in the movie's _root, just under the markers' container, holding four
        // parts: the halo, two ripples and the star (tools/icons/glow.py). Each part holds its picture centred
        // on the part's origin, so that it grows and turns about the place. It is not inside the marker: the
        // movie makes a quest target's icon clip anew as it blinks, and every marker anew as it leaves its
        // search, and either took a glow inside it away. It is put on the marker's icon every frame instead.
        constexpr const char* kClip = "lodestarFound";
        constexpr const char* kClipPath = "_root.lodestarFound";
        constexpr const char* kMarkers = "_root.MarkerClips";
        constexpr const char* kFolder = "Lodestar/map/";  // beside map.swf: Data/Interface/Lodestar/map
        constexpr double      kTexture = 256.0;           // each picture's side in pixels

        // Lodestar's icon in a marker (Map.cpp), padded by kFill round the movie's own icon. The glow is sized
        // from it.
        constexpr const char* kPainted = "lodestar";
        constexpr double      kFill = 1.12;

        struct Part
        {
            const char* name;
            const char* file;
            double      size;  // its side, as many times the icon's
        };
        constexpr Part kHalo{ "halo", "found-halo", 2.7 };
        constexpr Part kRings[] = { { "ring0", "found-ring", 0.0 }, { "ring1", "found-ring", 0.0 } };
        constexpr Part kStar{ "star", "found-star", 3.8 };
        constexpr double kRingFrom = 1.1;  // a ripple's side as it sets out, and as it fades away
        constexpr double kRingTo = 3.6;

        // How it moves, in seconds.
        constexpr double kBloom = 0.7;    // lighting up
        constexpr double kFade = 0.45;    // going
        constexpr double kBreath = 2.6;   // the halo's rise and fall
        constexpr double kRipple = 2.4;   // each ripple's journey; the second sets out halfway through the first's
        constexpr double kTurn = 9.0;     // the star's turn, degrees a second

        // When the camera is at rest, in the movie's units (the marker's _x and _y) and seconds. The camera may
        // set out a frame or two after the pick: a marker that has not moved yet waits kFirstMove before it is
        // taken to be where the camera already was.
        constexpr double kStill = 0.75;     // moving less than this in a frame is standing still
        constexpr double kSettle = 0.25;    // still this long after moving is at rest
        constexpr double kFirstMove = 0.6;
        constexpr double kGiveUp = 4.0;     // still not at rest: it lights up where it is
        constexpr double kMoved = 4.0;      // this far from where it came to rest: the map moved
        constexpr double kLateFlight = 1.5; // lit before it ever moved, and moved this soon: that was the camera

        // The movie makes all its markers anew as it goes back from its search to the world map, and again a
        // second later, a few markers a frame (seen 2026-11-29). A marker not made yet is waited for this long
        // at most, and is told by its type and name in case it has another number in the new set. A lit glow
        // stays where it was meanwhile.
        constexpr double kRemade = 6.0;
        constexpr double kLookAround = 0.25;  // how often the whole set is searched

        // Show on map (the Journal): the game opens the map on a quest's target, and the glow goes on the
        // target nearest the middle of the screen once the map's camera is at rest, if one is that near.
        constexpr int    kTargetFirst = 62;   // the quests' targets' markerType (MarkerArt.h)
        constexpr int    kTargetLast = 64;
        constexpr double kSeek = 8.0;         // how long it looks
        constexpr double kCameraStill = 1.0;  // the camera moving less than this in a frame, in world units
        constexpr double kNear = 0.3;         // as a share of the screen's height

        enum class Phase
        {
            None,
            Seeking,  // Show on map: no marker chosen yet
            Waiting,  // a marker chosen: the camera is on its way, or the marker is not made yet
            Shining,
            Leaving
        };

        std::mutex        g_lock;  // everything below
        Phase             g_phase = Phase::None;
        int               g_index = -1;  // the marker that glows
        int               g_type = 0;    // its markerType
        std::string       g_name;        // and its name, without the spaces round it
        bool              g_drop = false;  // a glow is still in the movie, to be taken out
        Clock::time_point g_wait;          // since when it has looked or waited
        Clock::time_point g_since;         // when it lit up
        Clock::time_point g_still;         // since when the marker has not moved
        Clock::time_point g_leave;         // when it began to go
        Clock::time_point g_looked;        // when the set was last searched
        Clock::time_point g_lost;          // since when a lit marker has not been found
        bool              g_missing = false;  // g_lost is set
        bool              g_moved = false;    // the marker has moved since it was chosen
        bool              g_seen = false;     // g_lastX and g_lastY are read
        double            g_lastX = 0.0;
        double            g_lastY = 0.0;
        double            g_restX = 0.0;
        double            g_restY = 0.0;
        double            g_x = 0.0;      // the icon's centre in _root, as last measured
        double            g_y = 0.0;
        double            g_frame = 0.0;  // and its side
        double            g_left = 1.0;   // how lit it was as it began to go

        // The map's camera, for Show on map.
        RE::NiPoint3      g_camera;
        bool              g_cameraSeen = false;
        bool              g_cameraMoved = false;
        Clock::time_point g_cameraStill;
        int               g_candidate = -1;  // the target nearest the middle at the last look
        double            g_candidateX = 0.0;
        double            g_candidateY = 0.0;

        std::string Path(int a_index, const char* a_member)
        {
            return std::string{ kMarkers } + ".Marker" + std::to_string(a_index) + "." + a_member;
        }

        std::string PartPath(const char* a_part)
        {
            return std::string{ kClipPath } + "." + a_part;
        }

        [[nodiscard]] double Seconds(Clock::duration a_span)
        {
            return std::chrono::duration<double>(a_span).count();
        }

        [[nodiscard]] double Number(const RE::GFxValue& a_object, const char* a_member)
        {
            RE::GFxValue value;
            return a_object.GetMember(a_member, &value) && value.IsNumber() ? value.GetNumber() : 0.0;
        }

        [[nodiscard]] double Clamp01(double a_value)
        {
            return std::clamp(a_value, 0.0, 1.0);
        }

        // The marker's markerType. False if the movie has not made it.
        bool Type(RE::GFxMovie& a_movie, int a_index, int& a_type)
        {
            RE::GFxValue type;
            if (!a_movie.GetVariable(&type, Path(a_index, "markerType").c_str()) || !type.IsNumber()) {
                return false;
            }
            a_type = static_cast<int>(type.GetNumber());
            return true;
        }

        // The marker's name in the movie, without the spaces round it. Empty if it has none.
        std::string Name(RE::GFxMovie& a_movie, int a_index)
        {
            RE::GFxValue label;
            if ((a_movie.GetVariable(&label, Path(a_index, "lodestarName").c_str()) && label.IsString()) ||
                (a_movie.GetVariable(&label, Path(a_index, "_label").c_str()) && label.IsString()) ||
                (a_movie.GetVariable(&label, Path(a_index, "label").c_str()) && label.IsString()) ||
                (a_movie.GetVariable(&label, Path(a_index, "textField.text").c_str()) && label.IsString())) {
                return Trimmed(label.GetString());
            }
            return {};
        }

        // Upper bound on marker indices in the movie (Marker<N> arrays can have gap slots before quest targets).
        int MarkerCount(RE::GFxMovie& a_movie)
        {
            RE::GFxValue markers;
            if (a_movie.GetVariable(&markers, "_root.WorldMap.Markers") && markers.IsArray()) {
                return static_cast<int>(markers.GetArraySize());
            }
            auto* ui = RE::UI::GetSingleton();
            if (const auto menu = ui ? ui->GetMenu<RE::MapMenu>() : nullptr) {
                return static_cast<int>(menu->GetRuntimeData2()->mapMarkers.size()) + 16;
            }
            return 0;
        }

        [[nodiscard]] bool Is(RE::GFxMovie& a_movie, int a_index)
        {
            int type = 0;
            return Type(a_movie, a_index, type) && type == g_type && Name(a_movie, a_index) == g_name;
        }

        // Whether the chosen place is made in the movie now, at g_index or, after a new set, at another number,
        // which g_index then takes.
        bool Found(RE::GFxMovie& a_movie, Clock::time_point a_now)
        {
            if (Is(a_movie, g_index)) {
                return true;
            }
            if (Seconds(a_now - g_looked) < kLookAround) {
                return false;  // searched for just now
            }
            g_looked = a_now;
            int       type = 0;
            const int count = MarkerCount(a_movie);
            for (int i = 0; count > 0 ? i < count : Type(a_movie, i, type); ++i) {
                if (!Type(a_movie, i, type)) {
                    continue;
                }
                if (type == g_type && i != g_index && Is(a_movie, i)) {
                    SKSE::log::debug("[map] {} is marker {} in the new set, not {}", g_name, i, g_index);
                    g_index = i;
                    return true;
                }
            }
            return false;
        }

        // The marker's place on the screen, in its container's units. False if the movie has no such marker.
        bool Where(RE::GFxMovie& a_movie, int a_index, double& a_x, double& a_y)
        {
            RE::GFxValue x;
            RE::GFxValue y;
            if (!a_movie.GetVariable(&x, Path(a_index, "_x").c_str()) || !x.IsNumber() || !a_movie.GetVariable(&y, Path(a_index, "_y").c_str()) ||
                !y.IsNumber()) {
                return false;
            }
            a_x = x.GetNumber();
            a_y = y.GetNumber();
            return true;
        }

        // The marker's icon in _root: its centre and side. Lodestar's icon if painted, else the movie's own.
        // False while the movie has it in pieces (a quest target remaking its icon as it blinks).
        bool Measure(RE::GFxMovie& a_movie, int a_index, double& a_x, double& a_y, double& a_frame)
        {
            RE::GFxValue root;
            RE::GFxValue holder;
            RE::GFxValue icon;
            if (a_index < 0 || !a_movie.GetVariable(&root, "_root") || !root.IsDisplayObject() ||
                !MarkerParts(a_movie, static_cast<std::size_t>(a_index), holder, icon)) {
                return false;
            }
            double       fill = kFill;
            RE::GFxValue painted;
            if (holder.GetMember(kPainted, &painted) && painted.IsDisplayObject()) {
                icon = painted;
                fill = 1.0;
            }
            RE::GFxValue       bounds;
            const RE::GFxValue space[] = { root };
            if (!icon.Invoke("getBounds", &bounds, space, 1) || !bounds.IsObject()) {
                return false;
            }
            const double left = Number(bounds, "xMin");
            const double top = Number(bounds, "yMin");
            const double wide = Number(bounds, "xMax") - left;
            const double tall = Number(bounds, "yMax") - top;
            const double frame = (std::max)(wide, tall) * fill;
            if (!(frame > 0.0) || frame > 10000.0) {
                return false;  // nothing drawn yet
            }
            a_x = left + wide / 2.0;
            a_y = top + tall / 2.0;
            a_frame = frame;
            return true;
        }

        void Remove(RE::GFxMovie& a_movie)
        {
            RE::GFxValue root;
            RE::GFxValue clip;
            if (!a_movie.GetVariable(&clip, kClipPath) || !clip.IsDisplayObject() || !a_movie.GetVariable(&root, "_root")) {
                return;
            }
            // Only a clip at a depth of 0 or more can be removed.
            RE::GFxValue top;
            root.Invoke("getNextHighestDepth", &top);
            const RE::GFxValue depth[] = { top };
            clip.Invoke("swapDepths", nullptr, depth, 1);
            clip.Invoke("removeMovieClip");
        }

        // The depth for the glow in _root: the first free one under the markers' container, so that every
        // marker is drawn over it. Over everything else if there is none.
        RE::GFxValue Depth(RE::GFxValue& a_root, RE::GFxMovie& a_movie)
        {
            RE::GFxValue markers;
            RE::GFxValue at;
            if (a_movie.GetVariable(&markers, kMarkers) && markers.IsDisplayObject() && markers.Invoke("getDepth", &at) && at.IsNumber()) {
                const auto under = static_cast<std::int32_t>(at.GetNumber());
                for (std::int32_t depth = under - 1; depth >= (std::max)(under - 200, -16384); --depth) {
                    RE::GFxValue       there;
                    const RE::GFxValue ask[] = { RE::GFxValue{ static_cast<double>(depth) } };
                    if (a_root.Invoke("getInstanceAtDepth", &there, ask, 1) && (there.IsUndefined() || there.IsNull())) {
                        return RE::GFxValue{ static_cast<double>(depth) };
                    }
                }
            }
            RE::GFxValue top;
            a_root.Invoke("getNextHighestDepth", &top);
            return top;
        }

        // Puts the glow, unlit, in _root. False if the movie will not have it.
        bool Make(RE::GFxMovie& a_movie)
        {
            RE::GFxValue root;
            if (!a_movie.GetVariable(&root, "_root") || !root.IsDisplayObject()) {
                return false;
            }
            const RE::GFxValue depth = Depth(root, a_movie);
            RE::GFxValue       clip;
            if (!depth.IsNumber() || !root.CreateEmptyMovieClip(&clip, kClip, static_cast<std::int32_t>(depth.GetNumber()))) {
                return false;
            }
            // Out of the mouse's reach: the markers under it keep their hover.
            clip.SetMember("hitTestDisable", RE::GFxValue{ true });
            RE::GFxValue::DisplayInfo place;
            place.SetPosition(g_x, g_y);
            clip.SetDisplayInfo(place);

            const Part*  parts[] = { &kHalo, &kRings[0], &kRings[1], &kStar };
            std::int32_t at = 1;
            for (const auto* part : parts) {
                RE::GFxValue holder;
                RE::GFxValue image;
                if (!clip.CreateEmptyMovieClip(&holder, part->name, at++) || !holder.CreateEmptyMovieClip(&image, "image", 1)) {
                    Remove(a_movie);
                    return false;
                }
                RE::GFxValue::DisplayInfo unlit;
                unlit.SetAlpha(0.0);
                holder.SetDisplayInfo(unlit);
                RE::GFxValue::DisplayInfo centred;
                centred.SetPosition(-kTexture / 2.0, -kTexture / 2.0);
                image.SetDisplayInfo(centred);
                const std::string  url = std::string{ kFolder } + part->file + ".dds";
                const RE::GFxValue load[] = { RE::GFxValue{ url.c_str() } };
                image.Invoke("loadMovie", nullptr, load, 1);
            }
            return true;
        }

        // Rises past 1 a little and settles back.
        [[nodiscard]] double Overshoot(double a_t)
        {
            constexpr double c1 = 1.70158;
            constexpr double c3 = c1 + 1.0;
            const double     u = a_t - 1.0;
            return 1.0 + c3 * u * u * u + c1 * u * u;
        }

        void Set(RE::GFxMovie& a_movie, const char* a_part, double a_size, double a_alpha, double a_turn = 0.0)
        {
            RE::GFxValue part;
            if (!a_movie.GetVariable(&part, PartPath(a_part).c_str()) || !part.IsDisplayObject()) {
                return;
            }
            const double              scale = (std::max)(0.0, g_frame * a_size / kTexture * 100.0);
            RE::GFxValue::DisplayInfo info;
            info.SetScale(scale, scale);
            info.SetAlpha(std::clamp(a_alpha, 0.0, 100.0));
            info.SetRotation(a_turn);
            part.SetDisplayInfo(info);
        }

        // Draws the glow on the icon a_t seconds after it lit up, at a_lit (1 fully lit, 0 gone).
        void Draw(RE::GFxMovie& a_movie, RE::GFxValue& a_clip, double a_t, double a_lit, double a_grow)
        {
            RE::GFxValue::DisplayInfo place;
            place.SetPosition(g_x, g_y);
            a_clip.SetDisplayInfo(place);

            const double bloom = Clamp01(a_t / kBloom);
            const double rise = Overshoot(bloom) * a_grow;
            const double lit = a_lit * bloom * bloom * (3.0 - 2.0 * bloom);
            const double breath = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * a_t / kBreath);

            Set(a_movie, kHalo.name, kHalo.size * (0.92 + 0.12 * breath) * rise, lit * (68.0 + 32.0 * breath));
            Set(a_movie, kStar.name, kStar.size * (0.95 + 0.07 * (1.0 - breath)) * rise, lit * (82.0 + 18.0 * (1.0 - breath)),
                std::fmod(kTurn * a_t, 360.0));
            for (std::size_t i = 0; i < std::size(kRings); ++i) {
                const double since = a_t - kBloom * 0.5 - static_cast<double>(i) * kRipple / 2.0;
                if (since < 0.0) {
                    Set(a_movie, kRings[i].name, kRingFrom, 0.0);
                    continue;
                }
                const double p = std::fmod(since / kRipple, 1.0);
                const double out = 1.0 - (1.0 - p) * (1.0 - p);
                Set(a_movie, kRings[i].name, (kRingFrom + (kRingTo - kRingFrom) * out) * a_grow,
                    a_lit * 80.0 * std::pow(1.0 - p, 1.5) * Clamp01(p * 8.0));
            }
        }

        void Reset()
        {
            g_phase = Phase::None;
            g_index = -1;
            g_type = 0;
            g_name.clear();
            g_missing = false;
            g_seen = false;
            g_moved = false;
            g_frame = 0.0;
            g_cameraSeen = false;
            g_cameraMoved = false;
            g_candidate = -1;
        }

        // A marker is chosen: it waits for the camera to bring it to rest.
        void Choose(int a_index, int a_type, std::string a_name, Clock::time_point a_now, bool a_moved)
        {
            g_phase = Phase::Waiting;
            g_index = a_index;
            g_type = a_type;
            g_name = std::move(a_name);
            g_wait = a_now;
            g_still = a_now;
            g_looked = {};
            g_seen = false;
            g_moved = a_moved;
        }

        // Whether the map's camera has come to rest since Show on map: still for kSettle, after moving or
        // after kFirstMove. Without a camera to read, kFirstMove after the map opened.
        bool CameraAtRest(const RE::MapMenu& a_menu, Clock::time_point a_now)
        {
            const auto*    data = a_menu.GetRuntimeData2();
            const RE::NiNode* node = data ? data->camera.cameraRoot.get() : nullptr;
            if (!node) {
                return Seconds(a_now - g_wait) >= kFirstMove;
            }
            const auto& at = node->world.translate;
            if (!g_cameraSeen || at.GetDistance(g_camera) > kCameraStill) {
                if (g_cameraSeen) {
                    g_cameraMoved = true;
                }
                g_cameraStill = a_now;
            }
            g_cameraSeen = true;
            g_camera = at;
            return Seconds(a_now - g_cameraStill) >= kSettle && (g_cameraMoved || Seconds(a_now - g_wait) >= kFirstMove);
        }

        // Show on map: looks among the quests' targets for the one nearest the middle of the screen, once the
        // camera is at rest, and chooses it once it is the same one, standing still, two looks running.
        void Seek(const RE::MapMenu& a_menu, RE::GFxMovieView& a_movie, Clock::time_point a_now)
        {
            const bool rest = CameraAtRest(a_menu, a_now);
            if (Seconds(a_now - g_wait) >= kSeek) {
                SKSE::log::debug("[map] show on map: no quest target came to rest near the middle of the map: no glow");
                Reset();
                return;
            }
            if (!rest || Seconds(a_now - g_looked) < kLookAround) {
                return;
            }
            g_looked = a_now;

            RE::GFxValue markers;
            if (!a_movie.GetVariable(&markers, kMarkers) || !markers.IsDisplayObject()) {
                return;
            }
            // The container's place and scale in _root: the markers' _x and _y are in its units.
            const double ox = Number(markers, "_x");
            const double oy = Number(markers, "_y");
            const double sx = Number(markers, "_xscale") / 100.0;
            const double sy = Number(markers, "_yscale") / 100.0;
            const auto   view = a_movie.GetVisibleFrameRect();
            const double cx = (view.left + view.right) / 2.0;
            const double cy = (view.top + view.bottom) / 2.0;
            const double reach = (view.bottom - view.top) * kNear;

            int    best = -1;
            int    bestType = 0;
            double bestX = 0.0;
            double bestY = 0.0;
            double bestDistance = (std::numeric_limits<double>::max)();
            int       type = 0;
            const int count = MarkerCount(a_movie);
            for (int i = 0; count > 0 ? i < count : Type(a_movie, i, type); ++i) {
                if (!Type(a_movie, i, type)) {
                    continue;
                }
                double x = 0.0;
                double y = 0.0;
                if (type < kTargetFirst || type > kTargetLast || !Where(a_movie, i, x, y)) {
                    continue;
                }
                const double distance = std::hypot(ox + x * sx - cx, oy + y * sy - cy);
                if (distance < bestDistance) {
                    best = i;
                    bestType = type;
                    bestX = x;
                    bestY = y;
                    bestDistance = distance;
                }
            }
            if (best < 0 || bestDistance > reach) {
                g_candidate = -1;
                return;
            }
            if (best != g_candidate || std::hypot(bestX - g_candidateX, bestY - g_candidateY) > kStill) {
                g_candidate = best;
                g_candidateX = bestX;
                g_candidateY = bestY;
                return;
            }
            auto name = Name(a_movie, best);
            SKSE::log::debug("[map] show on map: quest target {} ('{}'), {:.0f} from the middle, glows", best, name, bestDistance);
            // The camera is at rest already: the marker need only stand still kSettle.
            Choose(best, bestType, std::move(name), a_now, true);
        }
    }

    void Mark(int a_index, int a_type, std::string_view a_name)
    {
        std::scoped_lock lock{ g_lock };
        if (g_phase == Phase::Shining || g_phase == Phase::Leaving) {
            g_drop = true;  // the last glow goes at once
        }
        Reset();
        Choose(a_index, a_type, Trimmed(a_name), Clock::now(), false);
        SKSE::log::debug("[map] {} (marker {}) glows once the camera is at rest", g_name, a_index);
    }

    void MarkTarget()
    {
        std::scoped_lock lock{ g_lock };
        if (g_phase == Phase::Shining || g_phase == Phase::Leaving) {
            g_drop = true;
        }
        Reset();
        g_phase = Phase::Seeking;
        g_wait = Clock::now();
        g_looked = {};
        SKSE::log::debug("[map] show on map: the quest target nearest the middle glows once the camera is at rest");
    }

    void Advance(const RE::MapMenu& a_menu, RE::GFxMovieView& a_movie)
    {
        std::scoped_lock lock{ g_lock };
        if (g_drop) {
            Remove(a_movie);
            g_drop = false;
        }
        if (g_phase == Phase::None) {
            return;
        }
        const auto now = Clock::now();
        if (g_phase == Phase::Seeking) {
            Seek(a_menu, a_movie, now);
            if (g_phase != Phase::Waiting) {
                return;
            }
        }

        double     x = 0.0;
        double     y = 0.0;
        const bool here = Found(a_movie, now) && Where(a_movie, g_index, x, y);
        if (here) {
            Measure(a_movie, g_index, g_x, g_y, g_frame);  // as it was, while the icon is in pieces
        }

        if (g_phase == Phase::Waiting) {
            if (!here) {
                if (Seconds(now - g_wait) >= kRemade) {
                    SKSE::log::debug("[map] {} was not made in the movie: no glow", g_name);
                    Reset();
                }
                return;
            }
            const bool still = g_seen && std::hypot(x - g_lastX, y - g_lastY) <= kStill;
            if (g_seen && !still) {
                g_moved = true;
                g_still = now;
            }
            g_seen = true;
            g_lastX = x;
            g_lastY = y;
            const double waited = Seconds(now - g_wait);
            const bool   rest = Seconds(now - g_still) >= kSettle && (g_moved || waited >= kFirstMove);
            if ((!rest && waited < kGiveUp) || !(g_frame > 0.0)) {
                if (waited >= kRemade) {
                    Reset();  // never measured
                }
                return;
            }
            if (!Make(a_movie)) {
                SKSE::log::debug("[map] the movie would not take the glow: none");
                Reset();
                return;
            }
            g_phase = Phase::Shining;
            g_since = now;
            g_restX = x;
            g_restY = y;
            g_missing = false;
            SKSE::log::debug("[map] marker {} ('{}') glows", g_index, g_name);
        }

        RE::GFxValue clip;
        if (!a_movie.GetVariable(&clip, kClipPath) || !clip.IsDisplayObject()) {
            Reset();
            return;
        }
        const double t = Seconds(now - g_since);
        if (g_phase == Phase::Shining) {
            if (!here) {
                // The movie is making its markers anew: the glow stays where it was until the marker is back.
                if (!g_missing) {
                    g_missing = true;
                    g_lost = now;
                }
                if (Seconds(now - g_lost) < kRemade) {
                    Draw(a_movie, clip, t, 1.0, 1.0);
                    return;
                }
                SKSE::log::debug("[map] {} was not made again: its glow goes", g_name);
            } else {
                g_missing = false;
                if (std::hypot(x - g_restX, y - g_restY) <= kMoved) {
                    Draw(a_movie, clip, t, 1.0, 1.0);
                    return;
                }
                if (!g_moved && t < kLateFlight) {
                    // The camera set out late: the glow waits again for it to come to rest.
                    Remove(a_movie);
                    Choose(g_index, g_type, g_name, now, true);
                    SKSE::log::debug("[map] marker {} moved as it lit up: the camera was late, the glow waits for it", g_index);
                    return;
                }
                SKSE::log::debug("[map] the map moved: marker {}'s glow goes", g_index);
            }
            g_phase = Phase::Leaving;
            g_leave = now;
            const double bloom = Clamp01(t / kBloom);
            g_left = bloom * bloom * (3.0 - 2.0 * bloom);
        }
        const double gone = Clamp01(Seconds(now - g_leave) / kFade);
        if (gone >= 1.0) {
            Remove(a_movie);
            Reset();
            return;
        }
        // Brightest where it was, it fades as it grows a little, from however lit it was.
        Draw(a_movie, clip, (std::max)(t, kBloom), g_left * (1.0 - gone), 1.0 + 0.2 * gone);
    }

    void Forget()
    {
        std::scoped_lock lock{ g_lock };
        g_looked = {};  // the marker is looked for in the new set at once
    }

    void End(RE::GFxMovie* a_movie)
    {
        bool made = false;
        {
            std::scoped_lock lock{ g_lock };
            made = g_drop || g_phase == Phase::Shining || g_phase == Phase::Leaving;
            g_drop = false;
            Reset();
        }
        if (a_movie && made) {
            Remove(*a_movie);
        }
    }
}
