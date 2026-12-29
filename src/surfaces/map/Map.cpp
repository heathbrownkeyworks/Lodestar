#include "surfaces/map/Map.h"

#include "core/HudView.h"
#include "core/OStim.h"
#include "core/InputMap.h"
#include "surfaces/map/CustomIcons.h"
#include "surfaces/map/Finder.h"
#include "surfaces/map/Glow.h"
#include "surfaces/map/MarkerArt.h"
#include "surfaces/map/MarkerParts.h"
#include "surfaces/map/Places.h"
#include "surfaces/map/SwfImports.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Lodestar::Map
{
    namespace
    {
        // The map is not shadowed like the other menus. Its movie holds the markers, which the game places in
        // it every frame, and the game itself takes the mouse and the keys for the map under it, so the movie
        // stays in view and keeps its input. Lodestar draws two parts of it: the bar along the bottom, with the
        // date and the key hints. That part of the movie is made unseen while a page that takes no input shows
        // the same over it. The world map's markers stay the movie's, but each is drawn with Lodestar's painted
        // icon, loaded into the movie in place of its own. The location search is Lodestar's while the movie is
        // in it, on a view of its own that takes the keys (Finder.cpp). The box that describes a marker and the
        // local map stay the game's own.
        //
        // Two movies are known, and their names differ: SkyUI's map movie and the movies made from it (as
        // Untarnished UI's and Dear Diary's), and the game's own (Interface/map.swf in Skyrim - Interface.bsa,
        // the one a game without SkyUI or a reskin of it has). A movie with the names of neither is left as it is.
        //
        // The bar is made unseen with its _alpha, not its _visible: the movie itself turns _visible off and on
        // as the Journal opens over the map and closes, which the page follows. A bar that is not seen must not
        // be clicked either: its buttons are put out of the mouse's reach. The bar itself is left as it is, so a
        // click over it still does nothing to the map under it.

        // The movie's functions after which the bar may show something else. Lodestar's stand in for them
        // and the movie's own are kept beside them on the same object.
        struct Heard
        {
            const char* on;
            const char* name;
            const char* kept;
        };

        struct Layout
        {
            const char*                  name;
            const char*                  bar;      // the bar along the bottom
            const char*                  date;     // its date and time, as the game wrote it
            std::span<const char* const> buttons;  // out of the mouse's reach while the page stands in for the bar
            // Which map is up. SkyUI's movie keeps it: 0 the world map, 1 the local map, 2 the location search.
            // The game's own keeps nothing, but hides the bar's Set destination button while the local map is up.
            const char*            state;
            const char*            localHidden;
            const char*            platform;  // 0 for keyboard and mouse, anything else a pad
            std::span<const Heard> heard;
            bool                   search;    // the movie has a location search (Finder.cpp), opened with F
            bool                   gameMovie; // its markers are the game's own movie's (MarkerParts.h)
        };

        constexpr const char* kSkyUIButtons[] = { "_root.bottomBar.buttonPanel" };
        constexpr Heard       kSkyUIHeard[] = {
            { "_root.WorldMap", "SetDateString", "LodestarSetDateString" },
            { "_root.WorldMap", "ShowJournal", "LodestarShowJournal" },
            { "_root.WorldMap", "SetPlatform", "LodestarSetPlatform" },
            { "_root.localMapFader.MapClip", "setState", "LodestarSetState" },
        };
        constexpr Layout kSkyUI{
            .name = "SkyUI's",
            .bar = "_root.bottomBar",
            .date = "_root.bottomBar.DateText.text",
            .buttons = kSkyUIButtons,
            .state = "_root.localMapFader.MapClip._state",
            .localHidden = nullptr,
            .platform = "_root.WorldMap._platform",
            .heard = kSkyUIHeard,
            .search = true,
            .gameMovie = false,
        };

        // Seen in the game's own movie (Map.MapMenu, LocalMap): the bar is _root.Bottom (MapMenu.BottomBar), its
        // five buttons beside one another, the platform MapMenu.iPlatform, and LocalMap.Show hides RightButton
        // while the local map is up.
        constexpr const char* kGameButtons[] = { "_root.Bottom.LocalMapButton", "_root.Bottom.JournalButton",
            "_root.Bottom.LeftButton", "_root.Bottom.PlayerLocButton", "_root.Bottom.RightButton" };
        constexpr Heard       kGameHeard[] = {
            { "_root.WorldMap", "SetDateString", "LodestarSetDateString" },
            { "_root.WorldMap", "ShowJournal", "LodestarShowJournal" },
            { "_root.WorldMap", "SetPlatform", "LodestarSetPlatform" },
            { "_root.LocalMapFader.MapClip", "Show", "LodestarShow" },
        };
        constexpr Layout kGame{
            .name = "the game's own",
            .bar = "_root.Bottom",
            .date = "_root.Bottom.DateText.text",
            .buttons = kGameButtons,
            .state = nullptr,
            .localHidden = "_root.Bottom.RightButton._visible",
            .platform = "_root.WorldMap.iPlatform",
            .heard = kGameHeard,
            .search = true,
            .gameMovie = true,
        };

        [[nodiscard]] std::string Member(const char* a_path, const char* a_member)
        {
            return std::string{ a_path } + "." + a_member;
        }

        // The world map's markers (docs/contracts/map.md). Believed, not seen: these names are SkyUI's
        // (src/MapMenu/Map/MapMenu.as and MapMarker.as), and the movie Lodestar was tested with has them. The
        // movie makes its marker clips a few a frame after SetNumMarkers, each with its markerType and
        // isUndiscovered, and draws each one's icon in IconClip.iconHolder.icon, scaled to the size the movie
        // gives that type. After each frame the map menu advances its movie (MapMenu::AdvanceMovie, hooked),
        // Lodestar puts its own icon in each marker the movie has set up since (its icon on the frame for its
        // type and sized), shown or not, at that size, and hides the movie's, so the movie's is never seen: the
        // marker itself, its hover, its layering and the box stay the movie's. The movie's functions are left
        // as they are: standing in for RefreshMarkers and SetNumMarkers made the movie lose its markers.
        //
        // The game's own movie makes its markers the same way, into the same container, from the same data
        // (MapMenu.CreateMarkers: MarkerData holds a name, a type and whether it is undiscovered for each, in
        // threes), numbering the types as SkyUI's does (Map.MapMarker.IconTypes). But it keeps neither the type
        // nor whether it is undiscovered on the marker, and makes a symbol of its own for each type with its
        // picture in IconClip (MarkerParts.h); an undiscovered one has UndiscoveredIcon put in IconClip. So
        // Lodestar stamps each marker of that movie with the markerType and isUndiscovered SkyUI's keeps, as it
        // is made (Stamp), and paints both movies' markers alike.
        constexpr std::size_t kAdvanceMovie = 0x5;     // IMenu vtable slot
        constexpr const char* kContainer = "_root.MarkerClips";  // made anew for each new set of markers
        constexpr const char* kSetMark = "lodestarSet";          // Lodestar's mark on it

        // The game's own movie's MarkerData, while it makes its markers (Map.MapMenu.CREATE_*).
        constexpr const char* kMarkerData = "_root.WorldMap.MarkerData";
        constexpr std::size_t kCreateStride = 3;
        constexpr std::size_t kCreateName = 0;
        constexpr std::size_t kCreateType = 1;

        constexpr const char* kPainted = "lodestar";       // Lodestar's clip in a marker's holder (MarkerParts.h)
        constexpr const char* kMarkerFolder = "Lodestar/markers/";  // beside map.swf: Data/Interface/Lodestar/markers
        constexpr const char* kGlowFolder = "Lodestar/map/";        // beside map.swf: Data/Interface/Lodestar/map
        constexpr const char* kExtension = ".dds";         // DXT5 with every mip level (tools/icons/dds.py)
        constexpr double      kSide = 128.0;               // each icon file's side in pixels
        constexpr double      kGlowTexture = 256.0;        // found-halo / found-ring texture side in pixels
        constexpr double      kFill = 1.12;                // the files are padded by this much round the picture
        constexpr double      kUnfoundAlpha = 68.0;        // a place not found yet is dimmed while staying readable
        constexpr std::int32_t kDepth = 100;               // over the movie's icon, which is hidden anyway

        constexpr int kDefaultMarkerScale = 100;
        std::atomic_int  g_markerScale{ kDefaultMarkerScale };  // 80..150%
        std::atomic_bool g_questGlow{ true };                   // permanent golden halo + ring behind quest targets

        std::string MarkerPath(std::size_t a_index, const char* a_member)
        {
            return "_root.MarkerClips.Marker" + std::to_string(a_index) + "." + a_member;
        }

        // The whole screen, so the page can put the bar where it likes. Shown only over an open map.
        Core::HudView g_view{ "map", { .fullscreen = true, .clickThrough = true }, 30'000 };

        // Game thread (g_on and g_takenAtom are also read on the movie/input threads).
        std::atomic_bool g_on{ false };        // the surface is on
        std::atomic_bool g_takenAtom{ false }; // mirrors g_taken for lock-free checks
        const Layout*    g_layout = nullptr;   // the open map's movie, once Take has known it
        bool             g_taken = false;      // the open map's bar is unseen and the page stands in for it
        double           g_alpha = 100.0;      // what the bar's _alpha was
        std::string      g_sent;               // what the page shows now. Empty while it is down

        // Hover tooltip and local map frame state synced from AdvanceMovie to g_view.
        std::mutex  g_overlayLock;
        std::string g_sentTip;
        std::string g_sentLocal;

        // The movie was told something and the page has yet to hear of it.
        std::atomic_bool g_told{ false };

        // The markers, read and changed from inside the movie as the game calls it, on the thread that drives
        // the map; GiveBack forgets them on the game thread. Everything from g_painted to g_setLogged is under
        // g_paintLock. The game thread never touches the movie while it holds the lock.
        std::atomic_bool         g_marking{ false };  // the open map's markers are Lodestar's to paint
        std::mutex               g_paintLock;
        std::size_t              g_painted = 0;       // how many markers, from the first, are dealt with
        std::size_t              g_paintedOk = 0;     // how many of this set were dressed with Lodestar icons
        std::vector<std::size_t>   g_waiting;           // of those, the ones not painted yet: not set up yet
        std::vector<std::size_t>   g_blinking;          // the painted ones whose clip the movie may make anew
        std::optional<std::size_t> g_playerMarker;      // index of YouAreHereMarker (type 66) for heading sync
        bool                       g_setLogged = false;  // completion summary logged for this marker set

        std::mutex          g_extendLock;
        const RE::GFxMovie* g_extendedMovie = nullptr;
        std::size_t         g_extendedMarkerCount = 0;

        void Tell();

        RE::GPtr<RE::GFxMovieView> Movie()
        {
            auto* ui = RE::UI::GetSingleton();
            return ui ? ui->GetMovieView(RE::MapMenu::MENU_NAME) : nullptr;
        }

        // Stands in for one of the movie's functions. The movie's own runs first.
        class Handler : public RE::GFxFunctionHandler
        {
        public:
            explicit Handler(const char* a_kept) :
                _kept(a_kept)
            {}

            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(_kept, a_params.retVal, a_params.args, a_params.argCount);
                }
                // One word to the page for all the movie is told in a frame.
                if (!g_told.exchange(true)) {
                    SKSE::GetTaskInterface()->AddTask([] {
                        g_told = false;
                        Tell();
                    });
                }
            }

        private:
            const char* _kept;
        };

        [[nodiscard]] bool Truthy(const RE::GFxValue& a_value)
        {
            return a_value.IsBool() ? a_value.GetBool() : a_value.IsNumber() && a_value.GetNumber() != 0.0;
        }

        [[nodiscard]] double Number(const RE::GFxValue& a_object, const char* a_member)
        {
            RE::GFxValue value;
            return a_object.GetMember(a_member, &value) && value.IsNumber() ? value.GetNumber() : 0.0;
        }

        // Puts a_art in a_holder over the movie's icon, centred on it, and hides the movie's. On vanilla map.swf
        // (g_gameMovie) uses MarkerBaseSize(a_type, a_customIcon) so markers match Lodestar's compact hierarchy
        // instead of vanilla's oversized 21-50 stage-unit symbols. False if the movie's icon has no size yet.
        bool Dress(RE::GFxValue& a_holder, RE::GFxValue& a_icon, int a_type, std::string_view a_art, std::string_view a_customIcon, bool a_unfound)
        {
            RE::GFxValue bounds;
            RE::GFxValue space[] = { a_holder };
            if (!a_icon.Invoke("getBounds", &bounds, space, 1) || !bounds.IsObject()) {
                return false;
            }
            const double left = Number(bounds, "xMin");
            const double top = Number(bounds, "yMin");
            const double wide = Number(bounds, "xMax") - left;
            const double tall = Number(bounds, "yMax") - top;
            const double measured = (std::max)(wide, tall);
            if (!(measured > 0.0) || measured > 10000.0) {
                return false;  // nothing drawn yet
            }
            const double scaleFactor = static_cast<double>(g_markerScale.load()) / 100.0;
            const double base = (g_gameMovie ? MarkerBaseSize(a_type, a_customIcon) : measured) * kFill * scaleFactor;
            const double side = base * MarkerScale(a_art);

            RE::GFxValue frame;
            RE::GFxValue image;
            if (a_holder.GetMember(kPainted, &frame) && frame.IsDisplayObject()) {
                if (SyncsMarkerRotation(a_type, g_gameMovie)) {
                    frame.SetMember("_rotation", RE::GFxValue{ Number(a_icon, "_rotation") });
                }
                a_icon.SetMember("_visible", RE::GFxValue{ false });
                return true;  // painted already: putting it in again would load it again, unseen till it has
            }
            if (!a_holder.CreateEmptyMovieClip(&frame, kPainted, kDepth)) {
                return false;
            }
            if (IsQuestTarget(a_type) && g_questGlow.load()) {
                auto addGlow = [&](const char* a_clip, std::int32_t a_depth, const char* a_file, double a_mult, double a_alpha) {
                    RE::GFxValue glow;
                    if (!frame.CreateEmptyMovieClip(&glow, a_clip, a_depth)) {
                        return;
                    }
                    const double localSide = kSide * a_mult;
                    const double pct = localSide / kGlowTexture * 100.0;
                    const double origin = -localSide / 2.0;
                    RE::GFxValue::DisplayInfo ginfo;
                    ginfo.SetPosition(origin, origin);
                    ginfo.SetScale(pct, pct);
                    ginfo.SetAlpha(a_alpha);
                    glow.SetDisplayInfo(ginfo);
                    const std::string  gurl = std::string{ kGlowFolder } + a_file + kExtension;
                    const RE::GFxValue gload[] = { RE::GFxValue{ gurl.c_str() } };
                    glow.Invoke("loadMovie", nullptr, gload, 1);
                };
                addGlow("halo", 1, "found-halo", 1.85, 85.0);
                addGlow("ring", 2, "found-ring", 1.35, 78.0);
            }
            if (!frame.CreateEmptyMovieClip(&image, "image", 3)) {
                return false;
            }
            RE::GFxValue::DisplayInfo imgInfo;
            imgInfo.SetPosition(-kSide / 2.0, -kSide / 2.0);
            image.SetDisplayInfo(imgInfo);
            frame.SetMember("hitTestDisable", RE::GFxValue{ true });
            RE::GFxValue::DisplayInfo info;
            if (SyncsMarkerRotation(a_type, g_gameMovie)) {
                info.SetPosition(Number(a_icon, "_x"), Number(a_icon, "_y"));
                info.SetRotation(Number(a_icon, "_rotation"));
            } else {
                info.SetPosition(left + wide / 2.0, top + tall / 2.0);
            }
            info.SetScale(side / kSide * 100.0, side / kSide * 100.0);
            if (a_unfound) {
                info.SetAlpha(kUnfoundAlpha);
            }
            frame.SetDisplayInfo(info);
            const std::string  url = kMarkerFolder + std::string{ a_art } + kExtension;
            const RE::GFxValue load[] = { RE::GFxValue{ url.c_str() } };
            image.Invoke("loadMovie", nullptr, load, 1);
            a_icon.SetMember("_visible", RE::GFxValue{ false });
            return true;
        }

        // What there is to paint of marker a_index: its type, its holder and the movie's icon in it. Empty
        // while the movie has not made the marker yet; the type alone if there is nothing to paint.
        struct Marker
        {
            int          type = 0;
            std::string  name;
            std::string  customIcon;
            RE::GFxValue holder;
            RE::GFxValue icon;
            bool         unfound = false;
            bool         fromSkyrimEsm = true;
        };

        bool IsFromSkyrimEsm(RE::RefHandle a_ref)
        {
            if (a_ref == 0) {
                return true;
            }
            const auto  ref = RE::TESObjectREFR::LookupByHandle(a_ref);
            const auto* file = ref ? ref->GetFile(0) : nullptr;
            const char* name = file ? file->fileName : nullptr;
            return !name || !*name || _stricmp(name, "Skyrim.esm") == 0;
        }

        std::string NameOf(const RE::MapMenuMarker& a_entry)
        {
            if (a_entry.fullName) {
                if (const char* text = a_entry.fullName->GetFullName(); text && text[0] != '\0') {
                    return text;
                }
            }
            if (a_entry.customMarker && a_entry.customMarker[0] != '\0') {
                return a_entry.customMarker;
            }
            return {};
        }

        const RE::MapMenuMarker* FindMapMenuMarker(const RE::MapMenu& a_menu, std::size_t a_index)
        {
            const auto* data = a_menu.GetRuntimeData2();
            if (!data) {
                return nullptr;
            }
            const auto& markers = data->mapMarkers;
            const auto  at = static_cast<std::uint32_t>(a_index);
            return at < markers.size() ? &markers[at] : nullptr;
        }

        // Reads the marker's place name from the engine's live MapMenu::mapMarkers array (available before the
        // movie finishes populating CLIK labels), falling back to the movie clip's own label properties.
        std::string MarkerName(const RE::MapMenu& a_menu, RE::GFxMovie& a_movie, std::size_t a_index)
        {
            RE::GFxValue label;
            if ((a_movie.GetVariable(&label, MarkerPath(a_index, "lodestarName").c_str()) && label.IsString()) ||
                (a_movie.GetVariable(&label, MarkerPath(a_index, "_label").c_str()) && label.IsString()) ||
                (a_movie.GetVariable(&label, MarkerPath(a_index, "label").c_str()) && label.IsString()) ||
                (a_movie.GetVariable(&label, MarkerPath(a_index, "textField.text").c_str()) && label.IsString())) {
                if (const char* text = label.GetString(); text && text[0] != '\0') {
                    return text;
                }
            }
            if (const auto* entry = FindMapMenuMarker(a_menu, a_index)) {
                if (auto name = NameOf(*entry); !name.empty()) {
                    return name;
                }
            }
            return {};
        }

        std::optional<Marker> Find(const RE::MapMenu& a_menu, RE::GFxMovie& a_movie, std::size_t a_index)
        {
            RE::GFxValue type;
            if (!a_movie.GetVariable(&type, MarkerPath(a_index, "markerType").c_str()) || !type.IsNumber()) {
                return std::nullopt;
            }
            Marker marker;
            marker.type = static_cast<int>(type.GetNumber());
            marker.name = MarkerName(a_menu, a_movie, a_index);
            if (const auto* entry = FindMapMenuMarker(a_menu, a_index)) {
                if (marker.type > 66) {
                    marker.customIcon = std::string{ CustomIcons::IconNameFor(entry->ref) };
                }
                if (IsHoldCastleType(marker.type)) {
                    marker.fromSkyrimEsm = IsFromSkyrimEsm(entry->ref);
                }
            }
            if (!MarkerParts(a_movie, a_index, marker.holder, marker.icon)) {
                marker.type = 0;  // a marker of another shape: the movie's own stays
            }
            RE::GFxValue unfound;
            a_movie.GetVariable(&unfound, MarkerPath(a_index, "isUndiscovered").c_str());
            marker.unfound = Truthy(unfound);
            return marker;
        }

        // Paints marker a_index once the movie has set it up: configUI puts its icon on the frame for its type
        // (iconFrame) and sizes it. Whether it is shown does not matter, so that the movie's icon is never seen.
        // False if not yet.
        bool Paint(RE::GFxMovie& a_movie, std::size_t a_index, Marker& a_marker)
        {
            const auto art = ResolvedMarkerArt(a_marker.type, a_marker.name, a_marker.customIcon, a_marker.fromSkyrimEsm);
            if (art.empty()) {
                return true;
            }
            RE::GFxValue frame;
            if (a_movie.GetVariable(&frame, MarkerPath(a_index, "iconFrame").c_str()) && frame.IsNumber() &&
                Number(a_marker.icon, "_currentframe") != frame.GetNumber()) {
                return false;  // not set up yet
            }
            if (!Dress(a_marker.holder, a_marker.icon, a_marker.type, art, a_marker.customIcon, a_marker.unfound)) {
                return false;
            }
            ++g_paintedOk;
            if (art != MarkerArt(a_marker.type)) {
                SKSE::log::debug("[map] custom/named marker icon: '{}' (type {}, custom '{}') -> {}", a_marker.name, a_marker.type,
                    a_marker.customIcon, art);
            }
            if (a_marker.type == kPlayerMarkerType) {
                g_playerMarker = a_index;
            }
            if (Blinks(a_marker.type)) {
                g_blinking.push_back(a_index);
            }
            return true;
        }

        bool Paint(const RE::MapMenu& a_menu, RE::GFxMovie& a_movie, std::size_t a_index)
        {
            auto marker = Find(a_menu, a_movie, a_index);
            return marker && Paint(a_movie, a_index, *marker);
        }

        // A blinking marker whose clip the movie made anew is painted again, and one whose icon the movie put
        // back into view is hidden again.
        void Repaint(const RE::MapMenu& a_menu, RE::GFxMovie& a_movie)
        {
            RE::GFxValue holder;
            RE::GFxValue icon;
            RE::GFxValue painted;
            for (const auto index : g_blinking) {
                if (!MarkerParts(a_movie, index, holder, icon) || !holder.GetMember(kPainted, &painted) || !painted.IsDisplayObject()) {
                    std::erase(g_blinking, index);
                    if (!Paint(a_menu, a_movie, index)) {
                        g_waiting.push_back(index);
                    }
                    return;  // the list has changed: the rest at the next refresh
                }
                RE::GFxValue shown;
                if (icon.GetMember("_visible", &shown) && Truthy(shown)) {
                    icon.SetMember("_visible", RE::GFxValue{ false });
                }
                if (g_playerMarker && index == *g_playerMarker && SyncsMarkerRotation(kPlayerMarkerType, g_gameMovie)) {
                    painted.SetMember("_rotation", RE::GFxValue{ Number(icon, "_rotation") });
                }
            }
        }

        // Vanilla Interface/map.swf only defines Map.MapMarker.IconTypes[0..66]. When a load order includes
        // custom-type markers (e.g. CoMAP >= 67) without SkyUI's map.swf, vanilla CreateMarkers calls
        // attachMovie(undefined, ...) and drops those clips entirely. Filling undefined slots >= 67 with
        // "LandmarkMarker" lets vanilla CreateMarkers build real clickable clips that Lodestar then dresses
        // with its own painted icons (including named overrides like High Hrothgar and temples).
        void ExtendGameIconTypes(const RE::MapMenu& a_menu, RE::GFxMovie& a_movie)
        {
            const auto*       data = a_menu.GetRuntimeData2();
            const std::size_t markerCount = data ? data->mapMarkers.size() : 0;
            {
                std::scoped_lock lock{ g_extendLock };
                if (g_extendedMovie == &a_movie && g_extendedMarkerCount == markerCount) {
                    return;
                }
            }
            RE::GFxValue iconTypes;
            if (!(a_movie.GetVariable(&iconTypes, "_global.Map.MapMarker.IconTypes") && iconTypes.IsArray()) &&
                !(a_movie.GetVariable(&iconTypes, "Map.MapMarker.IconTypes") && iconTypes.IsArray())) {
                return;  // SkyUI's map.swf uses ICON_MAP, not IconTypes
            }
            RE::GFxValue        already;
            const std::uint32_t extendedTo =
                (iconTypes.GetMember("lodestarExtended", &already) && already.IsNumber() && already.GetNumber() > 0.0) ?
                    static_cast<std::uint32_t>(already.GetNumber()) :
                    0u;
            if (extendedTo >= 1024 || (extendedTo >= 256 && markerCount == 0)) {
                std::scoped_lock lock{ g_extendLock };
                g_extendedMovie = &a_movie;
                g_extendedMarkerCount = markerCount;
                return;
            }
            std::uint32_t need = 256;
            if (data) {
                for (const auto& entry : data->mapMarkers) {
                    if (entry.type >= need && entry.type < 1024) {
                        need = entry.type + 1;
                    }
                }
            }
            if (extendedTo >= need) {
                std::scoped_lock lock{ g_extendLock };
                g_extendedMovie = &a_movie;
                g_extendedMarkerCount = markerCount;
                return;
            }
            if (iconTypes.GetArraySize() < need) {
                iconTypes.SetArraySize(need);
            }
            std::uint32_t filled = 0;
            for (std::uint32_t i = 67; i < need; ++i) {
                RE::GFxValue elem;
                if (!iconTypes.GetElement(i, &elem) || elem.IsUndefined() || elem.IsNull() ||
                    (elem.IsString() && elem.GetString()[0] == '\0')) {
                    iconTypes.SetElement(i, RE::GFxValue{ "LandmarkMarker" });
                    ++filled;
                }
            }
            iconTypes.SetMember("lodestarExtended", RE::GFxValue{ static_cast<double>(need) });
            {
                std::scoped_lock lock{ g_extendLock };
                g_extendedMovie = &a_movie;
                g_extendedMarkerCount = markerCount;
            }
            if (filled > 0) {
                SKSE::log::debug("[map] extended vanilla Map.MapMarker.IconTypes[67..{}] ({} fallback slots)", need - 1, filled);
            }
        }

        // If vanilla CreateMarkers already skipped a custom-type marker (>= 67) before ExtendGameIconTypes ran,
        // synthesize its LandmarkMarker clip into MarkerClips and WorldMap.Markers so RefreshMarkers positions it
        // and Lodestar paints it.
        bool RepairMissingGameMarker(const RE::MapMenu& a_menu, RE::GFxMovie& a_movie, std::size_t a_index, RE::GFxValue& a_outMarker)
        {
            const auto* entry = FindMapMenuMarker(a_menu, a_index);
            if (!entry || entry->type < 67) {
                return false;
            }
            RE::GFxValue container;
            RE::GFxValue markersArr;
            if (!a_movie.GetVariable(&container, kContainer) || !container.IsDisplayObject() ||
                !a_movie.GetVariable(&markersArr, "_root.WorldMap.Markers") || !markersArr.IsArray()) {
                return false;
            }
            const std::string  clipName = "Marker" + std::to_string(a_index);
            const RE::GFxValue args[] = { RE::GFxValue{ "LandmarkMarker" }, RE::GFxValue{ clipName.c_str() },
                RE::GFxValue{ static_cast<double>(a_index) } };
            if (!container.Invoke("attachMovie", &a_outMarker, args, 3) || !a_outMarker.IsDisplayObject()) {
                return false;
            }
            markersArr.SetElement(static_cast<std::uint32_t>(a_index), a_outMarker);
            a_outMarker.SetMember("Index", RE::GFxValue{ static_cast<double>(a_index) });
            const auto name = NameOf(*entry);
            a_outMarker.SetMember("label", RE::GFxValue{ name.c_str() });
            RE::GFxValue textField;
            if (a_outMarker.GetMember("textField", &textField) && textField.IsDisplayObject()) {
                textField.SetMember("_visible", RE::GFxValue{ false });
            }
            a_outMarker.SetMember("visible", RE::GFxValue{ false });
            return true;
        }

        bool IsMarkerUndiscovered(const RE::MapMenuMarker* a_entry, RE::GFxValue& a_marker, int a_type)
        {
            RE::GFxValue clip;
            RE::GFxValue undiscovered;
            if (a_marker.GetMember("IconClip", &clip) && clip.IsDisplayObject() &&
                clip.GetMember("UndiscoveredIcon", &undiscovered) && undiscovered.IsDisplayObject()) {
                return true;
            }
            if (a_entry && a_entry->ref != 0 && ((a_type >= 1 && a_type <= 59) || a_type > 66)) {
                if (const auto ref = RE::TESObjectREFR::LookupByHandle(a_entry->ref)) {
                    if (const auto* extra = ref->extraList.GetByType<RE::ExtraMapMarker>(); extra && extra->mapData) {
                        return !extra->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo);
                    }
                }
            }
            return false;
        }

        // How many markers CreateMarkers has processed so far (0..ready-1). Returns nullopt if the movie does not
        // expose WorldMap.Markers (fallback to probing Marker<N> sequentially).
        std::optional<std::size_t> ReadyMarkerCount(RE::GFxMovie& a_movie)
        {
            RE::GFxValue markersArr;
            if (!a_movie.GetVariable(&markersArr, "_root.WorldMap.Markers") || !markersArr.IsArray()) {
                return std::nullopt;
            }
            const std::size_t total = markersArr.GetArraySize();
            RE::GFxValue      nextCreate;
            if (a_movie.GetVariable(&nextCreate, "_root.WorldMap.NextCreateIndex") && nextCreate.IsNumber()) {
                const auto next = static_cast<std::int64_t>(nextCreate.GetNumber());
                if (next >= 0) {
                    return (std::min)(static_cast<std::size_t>(next), total);
                }
            }
            return total;
        }

        // Stamps the game's own movie's markers in [a_from, a_limit) with markerType and isUndiscovered (matching
        // what SkyUI's map.swf stores directly on each clip). Uses WorldMap.MarkerData while it still holds
        // CreateMarkers' [name, type, undiscovered] triples, and falls back to Skyrim's live MapMenu::mapMarkers
        // C++ array (which RefreshMarkers never overwrites) and YouAreHereMarker's Icon clip.
        void Stamp(const RE::MapMenu& a_menu, RE::GFxMovie& a_movie, std::size_t a_from, std::size_t a_limit)
        {
            RE::GFxValue data;
            const bool   hasData = a_movie.GetVariable(&data, kMarkerData) && data.IsArray();
            RE::GFxValue marker;
            RE::GFxValue existing;
            for (std::size_t index = a_from; index < a_limit; ++index) {
                const bool exists = a_movie.GetVariable(&marker, MarkerClip(index).c_str()) && marker.IsDisplayObject();
                if (!exists && !RepairMissingGameMarker(a_menu, a_movie, index, marker)) {
                    continue;  // empty/gap slot (e.g. type 0 or 60)
                }
                if (marker.GetMember("markerType", &existing) && existing.IsNumber()) {
                    continue;  // stamped already
                }

                int         resolvedType = 0;
                std::string resolvedName;
                if (hasData) {
                    RE::GFxValue name;
                    RE::GFxValue type;
                    if (data.GetElement(static_cast<std::uint32_t>(index * kCreateStride + kCreateName), &name) &&
                        data.GetElement(static_cast<std::uint32_t>(index * kCreateStride + kCreateType), &type) &&
                        name.IsString() && type.IsNumber()) {
                        resolvedName = name.GetString();
                        resolvedType = static_cast<int>(type.GetNumber());
                    }
                }
                const auto* entry = FindMapMenuMarker(a_menu, index);
                if (resolvedType <= 0 && entry) {
                    if (entry->ref != 0) {
                        if (const auto ref = RE::TESObjectREFR::LookupByHandle(entry->ref)) {
                            if (const auto* extra = ref->extraList.GetByType<RE::ExtraMapMarker>(); extra && extra->mapData) {
                                resolvedType = static_cast<int>(extra->mapData->type.underlying());
                            }
                        }
                    }
                    if (resolvedType <= 0 && entry->type > 0) {
                        resolvedType = static_cast<int>(entry->type);
                    }
                }
                if (resolvedType <= 0) {
                    RE::GFxValue icon;
                    if (marker.GetMember("Icon", &icon) && icon.IsDisplayObject()) {
                        resolvedType = 66;  // YouAreHereMarker
                    }
                }
                if (resolvedType <= 0) {
                    continue;
                }
                const bool unfound = IsMarkerUndiscovered(entry, marker, resolvedType);
                marker.SetMember("markerType", RE::GFxValue{ static_cast<double>(resolvedType) });
                marker.SetMember("isUndiscovered", RE::GFxValue{ unfound });
                if (!resolvedName.empty()) {
                    marker.SetMember("lodestarName", RE::GFxValue{ resolvedName.c_str() });
                }
            }
        }

        // Paints the markers the movie has set up and Lodestar has not painted yet. Inside the map menu's AdvanceMovie, on
        // the thread that runs the movie.
        void PaintMarkers(const RE::MapMenu& a_menu, RE::GFxMovie& a_movie)
        {
            std::scoped_lock lock{ g_paintLock };
            if (!g_marking) {
                return;  // given back while this call waited for the lock
            }
            // A new set of markers (SetNumMarkers makes the container anew): none of it is painted.
            RE::GFxValue container;
            if (!a_movie.GetVariable(&container, kContainer) || !container.IsDisplayObject()) {
                return;  // no container yet
            }
            RE::GFxValue set;
            if (!container.GetMember(kSetMark, &set) || !Truthy(set)) {
                container.SetMember(kSetMark, RE::GFxValue{ true });
                SKSE::log::debug("[map] a new set of markers; the last had {} dealt with ({} painted)", g_painted, g_paintedOk);
                g_painted = 0;
                g_paintedOk = 0;
                g_waiting.clear();
                g_blinking.clear();
                g_playerMarker.reset();
                g_setLogged = false;
                Glow::Forget();
            }

            const auto readyOpt = ReadyMarkerCount(a_movie);
            if (g_gameMovie) {
                std::size_t stampLimit = readyOpt.value_or(0);
                if (!readyOpt) {
                    if (const auto* data = a_menu.GetRuntimeData2()) {
                        stampLimit = data->mapMarkers.size();
                    }
                }
                if (stampLimit > g_painted) {
                    Stamp(a_menu, a_movie, g_painted, stampLimit);
                }
            }
            std::erase_if(g_waiting, [&](std::size_t a_index) { return Paint(a_menu, a_movie, a_index); });

            if (readyOpt) {
                const std::size_t ready = *readyOpt;
                while (g_painted < ready) {
                    RE::GFxValue clip;
                    if (!a_movie.GetVariable(&clip, MarkerClip(g_painted).c_str()) || !clip.IsDisplayObject()) {
                        ++g_painted;  // gap slot (type 0/60): never stall the rest of the markers
                        continue;
                    }
                    auto made = Find(a_menu, a_movie, g_painted);
                    if (!made) {
                        if (!g_gameMovie) {
                            break;  // SkyUI clip not initialized yet: retry next frame
                        }
                        ++g_painted;  // unstamped empty marker on vanilla movie
                        continue;
                    }
                    if (!Paint(a_movie, g_painted, *made)) {
                        g_waiting.push_back(g_painted);
                    }
                    ++g_painted;
                }
                if (!g_setLogged && ready > 0 && g_painted >= ready && g_waiting.empty()) {
                    RE::GFxValue nextCreate;
                    const bool   done = !a_movie.GetVariable(&nextCreate, "_root.WorldMap.NextCreateIndex") ||
                                      !nextCreate.IsNumber() || nextCreate.GetNumber() < 0.0;
                    if (done) {
                        g_setLogged = true;
                        SKSE::log::info("[map] painted {} of {} markers ({})", g_paintedOk, ready,
                            g_gameMovie ? "the game's own movie" : "SkyUI movie");
                    }
                }
            } else {
                for (std::optional<Marker> made; (made = Find(a_menu, a_movie, g_painted)); ++g_painted) {
                    if (!Paint(a_movie, g_painted, *made)) {
                        g_waiting.push_back(g_painted);
                    }
                }
            }
            Repaint(a_menu, a_movie);
        }

        [[nodiscard]] double Round3(double a_v)
        {
            return std::round(a_v * 1000.0) / 1000.0;
        }

        [[nodiscard]] std::string TextOf(const RE::GFxValue& a_obj, const char* a_member)
        {
            RE::GFxValue field;
            RE::GFxValue text;
            if (a_obj.IsObject() && a_obj.GetMember(a_member, &field) && field.IsObject() &&
                field.GetMember("text", &text) && text.IsString()) {
                return Trimmed(text.GetString());
            }
            return {};
        }

        void SetClipAlpha(RE::GFxMovie& a_movie, const char* a_path, double a_alpha)
        {
            RE::GFxValue clip;
            if (a_movie.GetVariable(&clip, a_path) && clip.IsDisplayObject()) {
                clip.SetMember("_alpha", RE::GFxValue{ a_alpha });
            }
        }

        void SetLocalChromeAlpha(RE::GFxMovie& a_movie, bool a_gameMovie, double a_alpha)
        {
            const char* localPath = a_gameMovie ? "_root.LocalMapFader.MapClip" : "_root.localMapFader.MapClip";
            RE::GFxValue local;
            if (!a_movie.GetVariable(&local, localPath) || !local.IsDisplayObject()) {
                return;
            }
            RE::GFxValue child;
            if (local.GetMember("LocationTextClip", &child) && child.IsDisplayObject()) {
                child.SetMember("_alpha", RE::GFxValue{ a_alpha });
            }
            if (local.GetMember("ClearedText", &child) && child.IsDisplayObject()) {
                child.SetMember("_alpha", RE::GFxValue{ a_alpha });
            }
            if (a_gameMovie) {
                // Depth 3 in vanilla LocalMap (AS2 depth -16381) is the grey frame border around LocalMapHolder_mc.
                const RE::GFxValue depth[] = { RE::GFxValue{ -16381.0 } };
                if (local.Invoke("getInstanceAtDepth", &child, depth, 1) && child.IsDisplayObject()) {
                    child.SetMember("_alpha", RE::GFxValue{ a_alpha });
                }
            }
        }

        void RestoreOverlay(RE::GFxMovie& a_movie, bool a_gameMovie)
        {
            SetClipAlpha(a_movie, a_gameMovie ? "_root.MarkerDescriptionHolder" : "_root.markerDescriptionHolder", 100.0);
            SetClipAlpha(a_movie,
                a_gameMovie ? "_root.LocalMapFader.MapClip.MarkerDescriptionHolder" : "_root.localMapFader.MapClip.markerDescriptionHolder",
                100.0);
            SetLocalChromeAlpha(a_movie, a_gameMovie, 100.0);
        }

        // Syncs hovered map marker tooltip ('markerTip') and themed Local Map frame/header ('localFrame')
        // from map.swf to Lodestar's map overlay view while Lodestar owns the map bar.
        void SyncOverlay(const RE::MapMenu& a_menu, RE::GFxMovieView& a_movie)
        {
            if (!g_takenAtom.load(std::memory_order_relaxed)) {
                return;
            }
            const bool gameMovie = g_gameMovie.load(std::memory_order_relaxed);
            const auto view = a_movie.GetVisibleFrameRect();
            const double viewW = view.right - view.left;
            const double viewH = view.bottom - view.top;
            if (!(viewW > 0.0) || !(viewH > 0.0)) {
                return;
            }
            RE::GFxValue root;
            if (!a_movie.GetVariable(&root, "_root") || !root.IsDisplayObject()) {
                return;
            }

            // Always keep the movie's own hover box invisible while Lodestar draws the themed tooltip.
            SetClipAlpha(a_movie, gameMovie ? "_root.MarkerDescriptionHolder" : "_root.markerDescriptionHolder", 0.0);
            SetClipAlpha(a_movie,
                gameMovie ? "_root.LocalMapFader.MapClip.MarkerDescriptionHolder" : "_root.localMapFader.MapClip.markerDescriptionHolder",
                0.0);

            int state = 0;
            {
                RE::GFxValue val;
                if (gameMovie) {
                    state = a_movie.GetVariable(&val, "_root.Bottom.RightButton._visible") && val.IsBool() ? (val.GetBool() ? 0 : 1) : 0;
                } else {
                    state = a_movie.GetVariable(&val, "_root.localMapFader.MapClip._state") && val.IsNumber() ? static_cast<int>(val.GetNumber()) : 0;
                }
            }

            // ---- Local Map themed frame & header ----
            std::string localPayload;
            if (state == 1) {
                SetLocalChromeAlpha(a_movie, gameMovie, 0.0);
                const char* localPath = gameMovie ? "_root.LocalMapFader.MapClip" : "_root.localMapFader.MapClip";
                RE::GFxValue local;
                RE::GFxValue holder;
                RE::GFxValue bounds;
                const RE::GFxValue space[] = { root };
                if (a_movie.GetVariable(&local, localPath) && local.IsDisplayObject() &&
                    local.GetMember("LocalMapHolder_mc", &holder) && holder.IsDisplayObject() &&
                    holder.Invoke("getBounds", &bounds, space, 1) && bounds.IsObject()) {
                    const double xMin = Number(bounds, "xMin");
                    const double yMin = Number(bounds, "yMin");
                    const double xMax = Number(bounds, "xMax");
                    const double yMax = Number(bounds, "yMax");
                    const double bw = xMax - xMin;
                    const double bh = yMax - yMin;
                    if (bw > 10.0 && bh > 10.0) {
                        std::string title;
                        RE::GFxValue textClip;
                        if (local.GetMember("LocationTextClip", &textClip) && textClip.IsObject()) {
                            title = TextOf(textClip, "LocationText");
                        }
                        std::string cleared = TextOf(local, "ClearedText");
                        if (cleared.size() >= 2 && cleared.front() == '(' && cleared.back() == ')') {
                            cleared = Trimmed(std::string_view{ cleared }.substr(1, cleared.size() - 2));
                        }
                        const Core::Json msg{
                            { "title", std::move(title) },
                            { "cleared", std::move(cleared) },
                            { "left", Round3((xMin - view.left) / viewW) },
                            { "top", Round3((yMin - view.top) / viewH) },
                            { "width", Round3(bw / viewW) },
                            { "height", Round3(bh / viewH) },
                        };
                        localPayload = msg.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
                    }
                }
            }

            // ---- Hovered marker tooltip (World Map & Local Map) ----
            std::string tipPayload;
            const char* mapObjPath = (state == 1)
                ? (gameMovie ? "_root.LocalMapFader.MapClip.IconDisplay" : "_root.localMapFader.MapClip.IconDisplay")
                : "_root.WorldMap";
            RE::GFxValue mapObj;
            RE::GFxValue selected;
            if (a_movie.GetVariable(&mapObj, mapObjPath) && mapObj.IsObject() &&
                ((mapObj.GetMember("SelectedMarker", &selected) && selected.IsDisplayObject()) ||
                 (mapObj.GetMember("_selectedMarker", &selected) && selected.IsDisplayObject()))) {
                RE::GFxValue descObj;
                if (mapObj.GetMember("MarkerDescriptionObj", &descObj) && descObj.IsObject()) {
                    std::string title = TextOf(descObj, "Title");
                    Core::Json  lines = Core::Json::array();
                    RE::GFxValue list;
                    if (descObj.GetMember("DescriptionList", &list) && list.IsArray()) {
                        const auto count = list.GetArraySize();
                        for (std::uint32_t i = 0; i < count; ++i) {
                            RE::GFxValue row;
                            RE::GFxValue vis;
                            if (!list.GetElement(i, &row) || !row.IsDisplayObject() ||
                                !row.GetMember("_visible", &vis) || !Truthy(vis)) {
                                continue;
                            }
                            std::string item = TextOf(row, "Item");
                            if (item.ends_with(':')) {
                                item.pop_back();
                                item = Trimmed(item);
                            }
                            std::string val = TextOf(row, "Value");
                            if (!item.empty() || !val.empty()) {
                                lines.push_back({ { "item", std::move(item) }, { "value", std::move(val) } });
                            }
                        }
                    }

                    int         type = 0;
                    bool        unfound = false;
                    bool        fromSkyrimEsm = true;
                    std::string customIcon;
                    RE::GFxValue mv;
                    if (selected.GetMember("markerType", &mv) && mv.IsNumber()) {
                        type = static_cast<int>(mv.GetNumber());
                    }
                    if (selected.GetMember("isUndiscovered", &mv)) {
                        unfound = Truthy(mv);
                    }
                    if ((type == 0 || type > 66 || IsHoldCastleType(type)) && state == 0) {
                        RE::GFxValue idxVal;
                        if ((selected.GetMember("Index", &idxVal) && idxVal.IsNumber()) ||
                            (selected.GetMember("index", &idxVal) && idxVal.IsNumber())) {
                            const auto idx = static_cast<std::int64_t>(idxVal.GetNumber());
                            if (idx >= 0) {
                                if (const auto* entry = FindMapMenuMarker(a_menu, static_cast<std::size_t>(idx))) {
                                    if (type == 0) {
                                        type = static_cast<int>(entry->type);
                                    }
                                    if (type > 66) {
                                        customIcon = std::string{ CustomIcons::IconNameFor(entry->ref) };
                                    }
                                    if (IsHoldCastleType(type)) {
                                        fromSkyrimEsm = IsFromSkyrimEsm(entry->ref);
                                    }
                                }
                            }
                        }
                    }
                    if (title.empty()) {
                        RE::GFxValue lbl;
                        if ((selected.GetMember("_label", &lbl) && lbl.IsString()) ||
                            (selected.GetMember("label", &lbl) && lbl.IsString())) {
                            title = Trimmed(lbl.GetString());
                        }
                    }

                    RE::GFxValue bounds;
                    const RE::GFxValue space[] = { root };
                    if (!title.empty() && selected.Invoke("getBounds", &bounds, space, 1) && bounds.IsObject()) {
                        const double cx = (Number(bounds, "xMin") + Number(bounds, "xMax")) / 2.0;
                        const double cy = (Number(bounds, "yMin") + Number(bounds, "yMax")) / 2.0;
                        const bool   borrowedCastle = IsBorrowedCastleMarker(type, title, fromSkyrimEsm);
                        const auto   art = ResolvedMarkerArt(type, title, customIcon, fromSkyrimEsm);
                        Core::Json   tip{
                            { "title", std::move(title) },
                            { "lines", std::move(lines) },
                            { "type", type },
                            { "unfound", unfound },
                            { "x", Round3((cx - view.left) / viewW) },
                            { "y", Round3((cy - view.top) / viewH) },
                        };
                        if (!art.empty()) {
                            tip["art"] = std::string{ art };
                        }
                        if (borrowedCastle) {
                            tip["kind"] = std::string{ BorrowedCastleKind(tip["title"].get_ref<const std::string&>()) };
                        }
                        tipPayload = tip.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
                    }
                }
            }

            std::scoped_lock lock{ g_overlayLock };
            if (localPayload != g_sentLocal) {
                if (g_view.Send("localFrame", localPayload.c_str()) || localPayload.empty()) {
                    g_sentLocal = std::move(localPayload);
                }
            }
            if (tipPayload != g_sentTip) {
                if (g_view.Send("markerTip", tipPayload.c_str()) || tipPayload.empty()) {
                    g_sentTip = std::move(tipPayload);
                }
            }
        }

        // The map menu's AdvanceMovie: extend vanilla IconTypes before CreateMarkers runs, let the movie run its
        // frame, then paint the markers and sync the themed tooltip / local map frame.
        void AdvanceThunk(RE::MapMenu* a_this, float a_interval, std::uint32_t a_currentTime);
        REL::Relocation<decltype(&AdvanceThunk)> g_advance;
        bool                                     g_hooked = false;

        void AdvanceThunk(RE::MapMenu* a_this, float a_interval, std::uint32_t a_currentTime)
        {
            if (g_on.load(std::memory_order_relaxed) && a_this && a_this->uiMovie &&
                (!g_takenAtom.load(std::memory_order_relaxed) || g_gameMovie.load(std::memory_order_relaxed))) {
                ExtendGameIconTypes(*a_this, *a_this->uiMovie);
            }
            g_advance(a_this, a_interval, a_currentTime);
            if (a_this && a_this->uiMovie) {
                if (g_marking) {
                    PaintMarkers(*a_this, *a_this->uiMovie);
                    Glow::Advance(*a_this, *a_this->uiMovie);
                }
                if (g_takenAtom.load(std::memory_order_relaxed)) {
                    SyncOverlay(*a_this, *a_this->uiMovie);
                }
            }
        }

        // Once, at the first Enable; it passes everything through while the surface is off. VR's map menu is laid
        // out differently and is not covered.
        void Hook()
        {
            if (g_hooked || REL::Module::IsVR()) {
                return;
            }
            REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_MapMenu[0] };
            g_advance = vtable.write_vfunc(kAdvanceMovie, AdvanceThunk);
            g_hooked = true;
            SKSE::log::info("[map] AdvanceMovie hook installed");
        }

        // Made at the first open, one set for each movie.
        std::array<RE::GPtr<RE::GFxFunctionHandler>, std::size(kSkyUIHeard)> g_skyUIHandlers;
        std::array<RE::GPtr<RE::GFxFunctionHandler>, std::size(kGameHeard)>  g_gameHandlers;

        std::span<RE::GPtr<RE::GFxFunctionHandler>> Handlers(const Layout& a_layout)
        {
            return a_layout.gameMovie ? std::span{ g_gameHandlers } : std::span{ g_skyUIHandlers };
        }

        // Which map is up: 0 the world map, 1 the local map, 2 the location search. -1 if the movie does not say.
        int State(RE::GFxMovie& a_movie, const Layout& a_layout)
        {
            RE::GFxValue value;
            if (a_layout.state) {
                return a_movie.GetVariable(&value, a_layout.state) && value.IsNumber() ? static_cast<int>(value.GetNumber()) : -1;
            }
            return a_movie.GetVariable(&value, a_layout.localHidden) && value.IsBool() ? (value.GetBool() ? 0 : 1) : -1;
        }

        // What a_movie lacks of a_layout, or null if it has all of it.
        const char* Lacks(RE::GFxMovie& a_movie, const Layout& a_layout)
        {
            RE::GFxValue value;
            if (!a_movie.GetVariable(&value, a_layout.bar) || !value.IsDisplayObject()) {
                return a_layout.bar;
            }
            for (const char* button : a_layout.buttons) {
                if (!a_movie.GetVariable(&value, button) || !value.IsDisplayObject()) {
                    return button;
                }
            }
            if (!a_movie.GetVariable(&value, Member(a_layout.bar, "_visible").c_str()) || !value.IsBool() ||
                !a_movie.GetVariable(&value, Member(a_layout.bar, "_alpha").c_str()) || !value.IsNumber()) {
                return a_layout.bar;
            }
            if (!a_movie.GetVariable(&value, a_layout.date) || !value.IsString()) {
                return a_layout.date;
            }
            if (State(a_movie, a_layout) < 0) {
                return a_layout.state ? a_layout.state : a_layout.localHidden;
            }
            return nullptr;
        }

        // The bar's buttons in or out of the mouse's reach.
        void Reach(RE::GFxMovie& a_movie, const Layout& a_layout, bool a_out)
        {
            for (const char* button : a_layout.buttons) {
                a_movie.SetVariable(Member(button, "hitTestDisable").c_str(), RE::GFxValue{ a_out }, RE::GFxMovie::SetVarType::kNormal);
            }
        }

        // Puts Lodestar's functions where the movie's are, all of them or none. Returns what the movie lacks,
        // or null.
        const char* Listen(RE::GFxMovieView& a_movie, std::span<const Heard> a_heard, std::span<RE::GPtr<RE::GFxFunctionHandler>> a_handlers)
        {
            RE::GFxValue on;
            RE::GFxValue own;
            for (const auto& heard : a_heard) {
                if (!a_movie.GetVariable(&on, heard.on) || !on.IsObject() || !on.GetMember(heard.name, &own) || own.IsUndefined()) {
                    return heard.name;
                }
            }
            for (std::size_t i = 0; i < a_heard.size(); ++i) {
                const auto&  heard = a_heard[i];
                RE::GFxValue kept;
                RE::GFxValue standIn;
                a_movie.GetVariable(&on, heard.on);
                if (on.GetMember(heard.kept, &kept) && !kept.IsUndefined()) {
                    continue;  // listened to already
                }
                if (!a_handlers[i]) {
                    a_handlers[i] = RE::make_gptr<Handler>(heard.kept);
                }
                a_movie.CreateFunction(&standIn, a_handlers[i].get());
                if (!on.GetMember(heard.name, &own) || !on.SetMember(heard.kept, own) || !on.SetMember(heard.name, standIn)) {
                    return heard.name;
                }
            }
            return nullptr;
        }

        // The game's bar (when a_bar) and its own marker icons come back into view, if the map is still open.
        // a_painted: how many markers, from the first, may hold Lodestar's icon.
        void Restore(std::size_t a_painted, bool a_bar)
        {
            if (const auto movie = Movie()) {
                if (a_bar && g_layout) {
                    movie->SetVariable(Member(g_layout->bar, "_alpha").c_str(), RE::GFxValue{ g_alpha }, RE::GFxMovie::SetVarType::kNormal);
                    Reach(*movie, *g_layout, false);
                    RestoreOverlay(*movie, g_layout->gameMovie);
                }
                Glow::End(movie.get());
                // The movie's own icons come back.
                RE::GFxValue holder;
                RE::GFxValue icon;
                RE::GFxValue painted;
                for (std::size_t i = 0; i < a_painted; ++i) {
                    if (MarkerParts(*movie, i, holder, icon) && holder.GetMember(kPainted, &painted) && painted.IsDisplayObject()) {
                        painted.Invoke("removeMovieClip");
                        icon.SetMember("_visible", RE::GFxValue{ true });
                    }
                }
            }
        }

        // The open map is the game's own again, bar and all.
        void GiveBack()
        {
            Finder::End();
            // No refresh paints once g_marking is false and the lock is taken: what was painted is then known.
            g_marking = false;
            std::size_t painted = 0;
            {
                std::scoped_lock lock{ g_paintLock };
                painted = g_painted;
                g_painted = 0;
                g_paintedOk = 0;
                g_waiting.clear();
                g_blinking.clear();
                g_playerMarker.reset();
                g_setLogged = false;
            }
            {
                std::scoped_lock lock{ g_extendLock };
                g_extendedMovie = nullptr;
                g_extendedMarkerCount = 0;
            }
            const bool hadBar = g_taken;
            g_taken = false;
            g_takenAtom = false;
            {
                std::scoped_lock lock{ g_overlayLock };
                g_sentTip.clear();
                g_sentLocal.clear();
            }
            if (hadBar || painted > 0) {
                Restore(painted, hadBar);
            }
            Glow::End(nullptr);  // the map closed: its movie went with the glow in it
            g_sent.clear();
            g_view.Hide();
        }

        // Makes the open map's bar unseen, and paints the world map's markers regardless of whether the bar's
        // page has finished loading yet. False when the bar itself was not taken (page still loading or unknown
        // movie); markers still paint whenever the map's movie is open and AdvanceMovie is hooked.
        bool Take()
        {
            const auto movie = Movie();
            if (!movie) {
                SKSE::log::debug("[map] the map closed before Lodestar got to it");
                return false;
            }

            const char* skyUILacks = Lacks(*movie, kSkyUI);
            const char* gameLacks = skyUILacks ? Lacks(*movie, kGame) : nullptr;
            if (skyUILacks && gameLacks) {
                SKSE::log::warn("[map] the map's movie is neither SkyUI's (it has no {}) nor the game's own (it has no {}): it stays as it is",
                    skyUILacks, gameLacks);
                return false;
            }
            const Layout& layout = skyUILacks ? kGame : kSkyUI;
            if (g_layout != &layout) {
                SKSE::log::info("[map] the map's movie is {}", layout.name);
            }
            g_layout = &layout;
            g_gameMovie = layout.gameMovie;

            RE::GFxValue value;
            movie->GetVariable(&value, Member(layout.bar, "_alpha").c_str());
            const double alpha = value.GetNumber();  // a number: Lacks has looked

            // Painting the world map's markers inside map.swf does not need the bar's web view: turn it on once
            // the movie is verified as one Lodestar knows, so opening the map right after a load still paints markers.
            g_marking = g_hooked;

            if (!g_view.Ready()) {
                SKSE::log::debug("[map] the bar page is not ready yet: waking it while map markers paint");
                g_view.Wake();
                return false;
            }

            if (const char* lacks = Listen(*movie, layout.heard, Handlers(layout))) {
                SKSE::log::warn("[map] the map's movie has no {} to listen to: the game's own bar stays", lacks);
                return false;
            }

            g_alpha = alpha;
            g_taken = true;
            g_takenAtom = true;
            if (!movie->SetVariable(Member(layout.bar, "_alpha").c_str(), RE::GFxValue{ 0.0 }, RE::GFxMovie::SetVarType::kNormal)) {
                SKSE::log::warn("[map] the movie's bar could not be made unseen: the game's own bar stays");
                GiveBack();
                return false;
            }
            Reach(*movie, layout, true);
            SKSE::log::debug("[map] open: {} unseen (its _alpha was {}), its buttons out of the mouse's reach", layout.bar, alpha);
            return true;
        }

        // The bar's page finished mounting (often right after Wake() while the map is already open): take the
        // bar over now if the map is still open, or hide the woken view if the map has closed.
        void OnBarReady()
        {
            if (g_on && !g_taken && Movie()) {
                if (Take()) {
                    Tell();
                } else {
                    g_view.Hide();
                }
            } else if (!g_taken) {
                g_view.Hide();
            }
        }

        // Game thread. Shows the page what the game's bar would show now, or takes the page down while the
        // movie has its bar hidden.
        void Tell()
        {
            if (!g_taken) {
                return;
            }
            const auto movie = Movie();
            if (!movie) {
                return;  // closing: the close event takes the page down
            }
            const Layout& layout = *g_layout;  // known while the bar is taken
            RE::GFxValue  shown;
            RE::GFxValue  date;
            RE::GFxValue  platform;
            const int     state = State(*movie, layout);
            if (!movie->GetVariable(&shown, Member(layout.bar, "_visible").c_str()) || !shown.IsBool() ||
                !movie->GetVariable(&date, layout.date) || !date.IsString() || state < 0) {
                SKSE::log::warn("[map] the movie no longer has what the page shows: the game's own bar is back");
                GiveBack();
                return;
            }
            auto*      ui = RE::UI::GetSingleton();
            const bool consoleOpen = ui && ui->IsMenuOpen(RE::Console::MENU_NAME);
            if (consoleOpen) {
                if (layout.search && Finder::Up()) {
                    Finder::End();
                }
                if (!g_sent.empty()) {
                    SKSE::log::debug("[map] Console is open over the map: hiding map bar");
                    g_sent.clear();
                    {
                        std::scoped_lock lock{ g_overlayLock };
                        g_sentTip.clear();
                        g_sentLocal.clear();
                    }
                    g_view.Hide();
                }
                return;
            }
            // Lodestar's location search comes up or goes with the movie's (or closes if local map opened).
            if (layout.search) {
                Finder::Follow(*movie, state);
            }
            if (!shown.GetBool()) {
                if (!g_sent.empty()) {
                    SKSE::log::debug("[map] the movie hid its bar (the Journal is over the map): the page is down");
                    g_sent.clear();
                    {
                        std::scoped_lock lock{ g_overlayLock };
                        g_sentTip.clear();
                        g_sentLocal.clear();
                    }
                    g_view.Hide();
                }
                return;
            }

            const bool  pad = movie->GetVariable(&platform, layout.platform) && platform.IsNumber() && platform.GetNumber() != 0.0;
            const auto* events = RE::UserEvents::GetSingleton();
            Core::Json  keys = Core::Json::object();
            Core::Json  padKeys = Core::Json::object();
            if (events) {
                using Context = RE::UserEvents::INPUT_CONTEXT_ID;
                keys = { { "localMap", Core::InputMap::Keys(Context::kMap, events->localMap) },
                    { "playerPosition", Core::InputMap::Keys(Context::kMap, events->playerPosition) },
                    { "journal", Core::InputMap::Keys(Context::kGameplay, events->journal) } };
                padKeys = { { "localMap", Core::InputMap::GamepadKeys(Context::kMap, events->localMap) },
                    { "playerPosition", Core::InputMap::GamepadKeys(Context::kMap, events->playerPosition) },
                    { "journal", Core::InputMap::GamepadKeys(Context::kGameplay, events->journal) },
                    { "zoomOut", Core::InputMap::GamepadKeys(Context::kMap, events->zoomOut) },
                    { "zoomIn", Core::InputMap::GamepadKeys(Context::kMap, events->zoomIn) } };
            }
            const int        shownMode = Finder::Standalone() ? 2 : state;
            const bool       canFind = layout.search && (!layout.gameMovie || state == 0);
            const Core::Json bar{ { "date", date.GetString() },
                { "mode", shownMode },
                { "pad", pad },
                { "search", Finder::Up() },
                { "find", canFind },
                { "keys", std::move(keys) },
                { "padKeys", std::move(padKeys) } };
            std::string message = bar.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
            if (message == g_sent) {
                return;
            }
            if (!g_view.Show("map", message)) {
                SKSE::log::warn("[map] the page cannot draw the bar: the game's own bar is back");
                GiveBack();
                return;
            }
            SKSE::log::debug("[map] the page shows {}", message);
            g_sent = std::move(message);
        }

        // Hears the map (and Console above it) open and close, on the thread the engine sends menu events on:
        // the work is done on the game thread.
        class Ear final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->menuName == RE::MapMenu::MENU_NAME) {
                    if (a_event->opening) {
                        if (Core::OStim::IsSceneRunning()) {
                            return RE::BSEventNotifyControl::kContinue;
                        }
                        SKSE::GetTaskInterface()->AddTask([] {
                            if (g_on && !g_taken && !Core::OStim::IsSceneRunning() && Take()) {
                                Tell();
                            }
                        });
                    } else {
                        SKSE::GetTaskInterface()->AddTask([] {
                            SKSE::log::debug("[map] closed");
                            GiveBack();
                        });
                    }
                } else if (a_event->menuName == RE::Console::MENU_NAME) {
                    // Console always opens over the map: hide Lodestar's map bottom bar (and search overlay)
                    // while Console is open so it never overlays either vanilla or Lodestar's console command line,
                    // then restore the map bar as soon as Console closes.
                    SKSE::GetTaskInterface()->AddTask([] {
                        if (g_on && g_taken) {
                            Tell();
                        }
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        Ear g_ear;

        // Opens Lodestar's standalone Location Search when F (DIK_F = 0x21) is pressed over vanilla map.swf.
        class FindKeySink final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_events || !g_takenAtom.load(std::memory_order_relaxed) || !g_gameMovie.load(std::memory_order_relaxed)) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                constexpr std::uint32_t kKeyF = 0x21;  // DIK_F
                for (auto* ev = *a_events; ev; ev = ev->next) {
                    const auto* btn = ev->AsButtonEvent();
                    if (!btn || btn->GetDevice() != RE::INPUT_DEVICE::kKeyboard || btn->GetIDCode() != kKeyF || !btn->IsDown()) {
                        continue;
                    }
                    if ((::GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0 || (::GetAsyncKeyState(VK_MENU) & 0x8000) != 0) {
                        continue;
                    }
                    SKSE::GetTaskInterface()->AddTask([] {
                        if (!g_on || !g_taken || !g_gameMovie || Finder::Up() || !g_layout || g_sent.empty()) {
                            return;
                        }
                        auto* ui = RE::UI::GetSingleton();
                        if (!ui || ui->IsMenuOpen(RE::Console::MENU_NAME) || ui->IsMenuOpen(RE::JournalMenu::MENU_NAME)) {
                            return;
                        }
                        const auto menu = ui->GetMenu<RE::MapMenu>();
                        if (!menu || !menu->uiMovie || State(*menu->uiMovie, *g_layout) != 0) {
                            return;
                        }
                        RE::GFxValue barVisible;
                        if (!menu->uiMovie->GetVariable(&barVisible, Member(g_layout->bar, "_visible").c_str()) || !barVisible.IsBool() || !barVisible.GetBool()) {
                            return;
                        }
                        Finder::OpenStandalone(*menu, *menu->uiMovie);
                    });
                    break;
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        FindKeySink g_findKey;

        // Checks Interface/map.swf once on startup for missing ImportAssets/ImportAssets2 targets (e.g. a leftover
        // SkyUI-derived map.swf importing skyui/buttonart.swf or skyui/mapmarkerart.swf after SkyUI was disabled).
        // When an import is missing, Skyrim's own MapMenu constructor crashes on a null uiMovie before Lodestar runs.
        void PreflightMapSwf()
        {
            static std::once_flag once;
            std::call_once(once, [] {
                constexpr std::uint32_t      kLargest = 8u << 20;
                RE::BSResourceNiBinaryStream stream{ "Interface\\map.swf" };
                if (!stream.good() || !stream.stream || !stream.stream->totalSize || stream.stream->totalSize > kLargest) {
                    return;
                }
                std::vector<std::uint8_t> bytes(stream.stream->totalSize);
                if (!stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::uint32_t>(bytes.size()))) {
                    return;
                }
                const auto missing = MissingSwfImports(bytes, [](const std::string& a_path) {
                    return RE::BSScaleformManager::FileExists(a_path.c_str());
                });
                if (missing.empty()) {
                    return;
                }
                std::string joined;
                for (std::size_t i = 0; i < missing.size(); ++i) {
                    if (i > 0) {
                        joined += ", ";
                    }
                    joined += missing[i];
                }
                SKSE::log::error(
                    "[map] Interface/map.swf imports missing file(s): {} — opening the Map will CTD inside MapMenu::MapMenu! "
                    "Disable or hide the leftover SkyUI-derived Interface/map.swf in your mod manager so Skyrim falls back to the vanilla map.swf.",
                    joined);
            });
        }

        void ApplyMapSettings(const Core::Json& a_settings)
        {
            int  scale = kDefaultMarkerScale;
            bool glow = true;
            if (a_settings.is_object()) {
                if (const auto it = a_settings.find("markerScale"); it != a_settings.end() && it->is_number()) {
                    scale = std::clamp(static_cast<int>(std::lround(it->get<double>())), 80, 150);
                }
                if (const auto it = a_settings.find("questGlow"); it != a_settings.end() && it->is_boolean()) {
                    glow = it->get<bool>();
                }
            }
            g_markerScale.store(scale);
            g_questGlow.store(glow);
        }

        class MapSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "map"; }
            Core::Json       Defaults() const override
            {
                return { { "markerScale", kDefaultMarkerScale }, { "questGlow", true } };
            }
            Core::Json       Panel() const override
            {
                using Core::Json;
                const Json scale{ { "key", "markerScale" }, { "label", "Marker size" }, { "min", 80 }, { "max", 150 }, { "step", 10 },
                    { "unit", "%" } };
                const Json glow{ { "key", "questGlow" }, { "label", "Highlight quest markers" } };
                return { { "title", "Map" }, { "fields", Json::array({ scale, glow }) } };
            }

            // A map that is open already stays the game's own: the bar is taken as the map next opens.
            bool Enable(const Core::Json& a_settings) override
            {
                ApplyMapSettings(a_settings);
                PreflightMapSwf();
                auto* ui = RE::UI::GetSingleton();
                g_view.OnReadyDo(OnBarReady);
                if (!ui || !g_view.Create()) {
                    return false;
                }
                Hook();
                if (!Finder::Start([] { Tell(); })) {
                    SKSE::log::warn("[map] the location search's view was refused: the movie's own search stays");
                }
                g_on = true;
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_ear);
                if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
                    input->AddEventSink(&g_findKey);
                }
                return true;
            }

            // Switched off with the map open: the page goes and the game's own bar comes back into view.
            void Disable() override
            {
                if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
                    input->RemoveEventSink(&g_findKey);
                }
                RE::UI::GetSingleton()->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_ear);
                g_on = false;
                GiveBack();
            }

            void Configure(const Core::Json& a_settings) override { ApplyMapSettings(a_settings); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<MapSurface>();
    }
}
