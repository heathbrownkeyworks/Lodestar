#include "surfaces/map/Finder.h"

#include "core/OStim.h"

#include "core/Frame.h"
#include "core/Host.h"
#include "surfaces/map/CustomIcons.h"
#include "surfaces/map/Glow.h"
#include "surfaces/map/MarkerArt.h"
#include "surfaces/map/MarkerParts.h"
#include "surfaces/map/Places.h"

#include <atomic>
#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace Lodestar::Map::Finder
{
    namespace
    {
        // The movie's location search, by SkyUI's names (src/MapMenu/Map/MapMenu.as, LocalMap.as and
        // LocationFinder.as), which the movie Lodestar knows has. Believed, not seen. The game opens it as it opens
        // the local map, in a mode of its own (the local map's _state 2), with the local map unseen: the world map
        // stays in view behind it. Its list's entries are the world map's marker clips themselves, those of type 1
        // to 59, each with its _label, markerType, index and isUndiscovered. A click on a row calls the search's
        // onLocationListPress, which marks the marker and has SKSE show it on the map (skse.ShowOnMap(index)); the
        // game then goes back to the world map, and the movie hides its search as it does. Its World Map button
        // (the world map's OnLocalButtonClick, ToggleMapCallback) goes back without one.
        //
        // Lodestar's search stands in for it while the movie is in that mode: the movie's is made unseen, a
        // second view of the map's page shows the places and takes the keys and the mouse, and what the player
        // does there is done through the movie's own functions, so the game does what its own search would.
        constexpr const char* kFader = "_root.locationFinderFader";
        constexpr const char* kSearch = "_root.locationFinderFader.locationFinder";
        constexpr const char* kEntries = "_root.locationFinderFader.locationFinder.list.entryList";
        constexpr const char* kLoading = "_root.locationFinderFader.locationFinder.loadIcon._visible";
        constexpr const char* kWorldMap = "_root.WorldMap";

        // How often the places are read again while the movie is still making its markers.
        constexpr auto kLookAgain = std::chrono::milliseconds{ 250 };

        // The channel the page hears the places on. The host calls window[channel](text) when the page's window
        // has a function by that name, and hands the text to the page's listeners only when it has none, so no
        // channel bears the name of one of the browser's own window functions: on "find" WebKit's window.find
        // ran instead, and the search never came up.
        constexpr const char* kPlaces = "places";

        MAGELIGHT_API::ViewId g_view = 0;  // written once, in Start
        std::atomic_bool      g_ready{ false };  // the page has mounted
        void (*g_tell)() = nullptr;

        // Game thread, all of these.
        bool               g_up = false;         // Lodestar's search is up in place of the movie's, with the keys
        bool               g_standalone = false; // opened directly over vanilla map.swf (no SkyUI locationFinderFader)
        bool               g_holdsKeys = false;  // RequestUIMode succeeded and has not yet been released
        bool               g_given = false;      // the movie's own search is up, and stays so until the movie leaves it
        std::vector<Place> g_places;         // what the page was sent
        std::string        g_message;        // and as text, for a page the host replaces
        std::uint32_t      g_looks = 0;      // which search a look again is for

        RE::GPtr<RE::GFxMovieView> Movie()
        {
            auto* ui = RE::UI::GetSingleton();
            return ui ? ui->GetMovieView(RE::MapMenu::MENU_NAME) : nullptr;
        }

        RE::GPtr<RE::MapMenu> MapMenuPtr()
        {
            auto* ui = RE::UI::GetSingleton();
            return ui ? ui->GetMenu<RE::MapMenu>() : nullptr;
        }

        [[nodiscard]] bool Truthy(const RE::GFxValue& a_value)
        {
            return a_value.IsBool() ? a_value.GetBool() : a_value.IsNumber() && a_value.GetNumber() != 0.0;
        }

        // The marker clips in the movie's search, as they are now. False if the movie has no search as Lodestar
        // knows it.
        bool Entries(RE::GFxMovieView& a_movie, RE::GFxValue& a_entries)
        {
            return a_movie.GetVariable(&a_entries, kEntries) && a_entries.IsArray();
        }

        // What one of the search's entries is.
        Place Read(const RE::GFxValue& a_entry)
        {
            Place        place;
            RE::GFxValue value;
            // The marker is a CLIK button: its label is held in _label, which its label getter returns.
            if ((a_entry.GetMember("_label", &value) && value.IsString()) || (a_entry.GetMember("label", &value) && value.IsString())) {
                place.name = value.GetString();
            }
            if (a_entry.GetMember("markerType", &value) && value.IsNumber()) {
                place.type = static_cast<int>(value.GetNumber());
            }
            if (a_entry.GetMember("index", &value) && value.IsNumber()) {
                place.index = static_cast<int>(value.GetNumber());
            }
            place.found = !(a_entry.GetMember("isUndiscovered", &value) && Truthy(value));
            return place;
        }

        // The places the movie's search lists now, and whether it is still making markers.
        std::vector<Place> Places(RE::GFxMovieView& a_movie, bool& a_loading)
        {
            std::vector<Place> markers;
            RE::GFxValue       entries;
            if (Entries(a_movie, entries)) {
                const auto   count = entries.GetArraySize();
                RE::GFxValue entry;
                markers.reserve(count);
                for (std::uint32_t i = 0; i < count; ++i) {
                    if (entries.GetElement(i, &entry) && entry.IsObject()) {
                        markers.push_back(Read(entry));
                    }
                }
            }
            RE::GFxValue loading;
            a_loading = a_movie.GetVariable(&loading, kLoading) && Truthy(loading);
            return ListedPlaces(std::move(markers));
        }

        std::string EntryName(const RE::MapMenuMarker& a_entry)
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

        std::string ClipLabel(const RE::GFxValue& a_clip)
        {
            RE::GFxValue value;
            if ((a_clip.GetMember("lodestarName", &value) && value.IsString()) ||
                (a_clip.GetMember("_label", &value) && value.IsString()) ||
                (a_clip.GetMember("label", &value) && value.IsString())) {
                if (const char* text = value.GetString(); text && text[0] != '\0') {
                    return text;
                }
            }
            if (a_clip.GetMember("textField", &value) && value.IsObject()) {
                RE::GFxValue text;
                if (value.GetMember("text", &text) && text.IsString() && text.GetString()[0] != '\0') {
                    return text.GetString();
                }
            }
            return {};
        }

        // Reads searchable places directly from the map movie's stamped marker clips and Skyrim's live
        // MapMenu::mapMarkers array (standalone mode, zero dependency on SkyUI's locationFinderFader).
        std::vector<Place> PlacesFromMenu(const RE::MapMenu& a_menu, RE::GFxMovieView& a_movie, bool& a_loading)
        {
            const auto*       data = a_menu.GetRuntimeData2();
            RE::GFxValue      markersArr;
            const bool        hasArr = a_movie.GetVariable(&markersArr, "_root.WorldMap.Markers") && markersArr.IsArray();
            const std::size_t arrCount = hasArr ? static_cast<std::size_t>(markersArr.GetArraySize()) : 0;
            const std::size_t menuCount = data ? static_cast<std::size_t>(data->mapMarkers.size()) : 0;
            const std::size_t count = (std::max)(arrCount, menuCount);

            std::vector<Place> markers;
            markers.reserve(count);

            for (std::size_t i = 0; i < count; ++i) {
                RE::GFxValue clip;
                bool         hasClip = a_movie.GetVariable(&clip, MarkerClip(i).c_str()) && clip.IsDisplayObject();
                if (!hasClip && hasArr && i < arrCount) {
                    hasClip = markersArr.GetElement(static_cast<std::uint32_t>(i), &clip) && clip.IsDisplayObject();
                }

                const RE::MapMenuMarker*  entry = (data && i < menuCount) ? &data->mapMarkers[static_cast<std::uint32_t>(i)] : nullptr;
                RE::TESObjectREFRPtr      ref;
                const RE::ExtraMapMarker* extra = nullptr;
                if (entry && entry->ref != 0) {
                    ref = RE::TESObjectREFR::LookupByHandle(entry->ref);
                    if (ref) {
                        extra = ref->extraList.GetByType<RE::ExtraMapMarker>();
                    }
                }
                if (!hasClip && extra && extra->mapData && !extra->mapData->flags.any(RE::MapMarkerData::Flag::kVisible)) {
                    continue;
                }

                // Resolve marker icon type: prefer the clip's stamped markerType (from WorldMap.MarkerData, which
                // includes CoMAP custom types > 66), then ExtraMapMarker::mapData->type, then MapMenuMarker::type.
                int          type = 0;
                RE::GFxValue val;
                if (hasClip && clip.GetMember("markerType", &val) && val.IsNumber()) {
                    type = static_cast<int>(val.GetNumber());
                } else if (extra && extra->mapData) {
                    type = static_cast<int>(extra->mapData->type.underlying());
                } else if (entry) {
                    type = static_cast<int>(entry->type);
                }
                if (!Listed(type)) {
                    continue;
                }

                std::string name;
                if (hasClip) {
                    name = ClipLabel(clip);
                }
                if (name.empty() && entry) {
                    name = EntryName(*entry);
                }
                if (name.empty() && extra && extra->mapData) {
                    if (const char* text = extra->mapData->locationName.GetFullName(); text && text[0] != '\0') {
                        name = text;
                    }
                }
                if (name.empty()) {
                    continue;
                }

                bool found = true;
                if (hasClip && clip.GetMember("isUndiscovered", &val) && (val.IsBool() || val.IsNumber())) {
                    found = !Truthy(val);
                } else if (hasClip) {
                    RE::GFxValue iconClip;
                    RE::GFxValue undiscovered;
                    if (clip.GetMember("IconClip", &iconClip) && iconClip.IsDisplayObject() &&
                        iconClip.GetMember("UndiscoveredIcon", &undiscovered) && undiscovered.IsDisplayObject()) {
                        found = false;
                    }
                } else if (extra && extra->mapData) {
                    found = extra->mapData->flags.any(RE::MapMarkerData::Flag::kCanTravelTo);
                }

                Place place;
                place.index = static_cast<int>(i);
                place.name = std::move(name);
                place.type = type;
                place.found = found;

                const auto  customIcon = (type > 66 && entry) ? CustomIcons::IconNameFor(entry->ref) : std::string_view{};
                const auto* file = ref ? ref->GetFile(0) : nullptr;
                const char* modName = file ? file->fileName : nullptr;
                const bool  fromSkyrimEsm = !modName || !*modName || _stricmp(modName, "Skyrim.esm") == 0;
                const auto  art = ResolvedMarkerArt(type, place.name, customIcon, fromSkyrimEsm);
                if (!art.empty() && (type > 66 || art != MarkerArt(type))) {
                    place.art = std::string{ art };
                }

                markers.push_back(std::move(place));
            }
            RE::GFxValue nextCreate;
            a_loading = a_movie.GetVariable(&nextCreate, "_root.WorldMap.NextCreateIndex") && nextCreate.IsNumber() &&
                        nextCreate.GetNumber() >= 0.0;
            return ListedPlaces(std::move(markers));
        }

        // Sends the page the places. Game text can hold bytes that are not UTF-8, which dump() would otherwise
        // throw on.
        void Send(std::vector<Place> a_places, bool a_loading)
        {
            g_places = std::move(a_places);
            g_message = PlacesMessage(g_places, a_loading).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
            Core::Host::Api()->InteropCall(g_view, kPlaces, g_message.c_str());
            SKSE::log::debug("[map] the search shows {} places{}", g_places.size(), a_loading ? ", more to come" : "");
        }

        void LookAgain();

        // The movie is still making markers: the places are read again until it has made them all.
        void Look(void* a_search)
        {
            if (!g_up || static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(a_search)) != g_looks) {
                return;
            }
            const auto movie = Movie();
            if (!movie) {
                return;
            }
            bool               loading = false;
            std::vector<Place> places;
            if (g_standalone) {
                const auto menu = MapMenuPtr();
                if (!menu) {
                    return;
                }
                places = PlacesFromMenu(*menu, *movie, loading);
            } else {
                places = Places(*movie, loading);
            }
            if (places.size() != g_places.size() || !loading) {
                Send(std::move(places), loading);
            }
            if (loading) {
                LookAgain();
            }
        }

        void LookAgain()
        {
            const auto search = static_cast<std::uintptr_t>(g_looks);
            Core::Frame::After(kLookAgain, [search] { Look(reinterpret_cast<void*>(search)); });
        }

        // Gives up the keys and takes the page down. The movie's search is not touched.
        void TakeDown()
        {
            const auto* api = Core::Host::Api();
            g_up = false;
            g_standalone = false;
            ++g_looks;
            g_places.clear();
            g_message.clear();
            if (g_holdsKeys) {
                g_holdsKeys = false;
                Core::Host::ReleaseUIMode(g_view);
            }
            api->InteropCall(g_view, kPlaces, "");
            Core::Host::ShowView(g_view, false);
        }

        // The movie's search as it was: hidden as the movie hid it (hide(true) goes to the end of its fade at
        // once), or in view while the movie is still in its search.
        void PutBack(RE::GFxMovieView& a_movie, bool a_searching)
        {
            if (!a_searching) {
                RE::GFxValue search;
                const RE::GFxValue instant[] = { RE::GFxValue{ true } };
                if (a_movie.GetVariable(&search, kSearch) && search.IsObject()) {
                    search.Invoke("hide", nullptr, instant, 1);
                }
            }
            a_movie.SetVariable((std::string{ kFader } + "._visible").c_str(), RE::GFxValue{ true }, RE::GFxMovie::SetVarType::kNormal);
        }

        // The movie has gone into its search: Lodestar's comes up in its place, if it can. If not, the movie's
        // own stays, with the reason logged, until the movie leaves it.
        void Open(RE::GFxMovieView& a_movie)
        {
            RE::GFxValue fader;
            RE::GFxValue search;
            RE::GFxValue entries;
            auto* ui = RE::UI::GetSingleton();
            if (!Core::Host::MenusShowing() || (ui && ui->IsMenuOpen(RE::Console::MENU_NAME))) {
                return;
            }
            if (!g_view || !g_ready) {
                SKSE::log::warn("[map] the search's page is not up: the movie's own location search stays");
            } else if (!a_movie.GetVariable(&fader, kFader) || !fader.IsDisplayObject() || !a_movie.GetVariable(&search, kSearch) ||
                       !search.IsObject() || !Entries(a_movie, entries)) {
                SKSE::log::warn("[map] the movie has no location search as Lodestar knows it: the movie's own stays");
            } else {
                bool loading = false;
                auto places = Places(a_movie, loading);
                fader.SetMember("_visible", RE::GFxValue{ false });
                Core::Host::SendTheme(g_view);
                Send(std::move(places), loading);
                Core::Host::ShowView(g_view, true);
                const auto result = Core::Host::RequestUIMode(g_view, MAGELIGHT_API::kUIModeFlagReclaim);
                if (result == MAGELIGHT_API::Result::Ok) {
                    g_holdsKeys = true;
                    g_up = true;
                    SKSE::log::debug("[map] the movie's location search is unseen: Lodestar's is up with {} places", g_places.size());
                    if (loading) {
                        LookAgain();
                    }
                    return;
                }
                SKSE::log::warn("[map] the host would not give the search the keys ({}): the movie's own location search stays",
                    static_cast<int>(result));
                TakeDown();
                PutBack(a_movie, true);
            }
            g_given = true;
        }

        // Lodestar's search goes and the movie's own is put back as it was. a_searching: the movie is still in
        // its search, and its own is shown for the rest of it.
        void Close(RE::GFxMovieView* a_movie, bool a_searching)
        {
            if (!g_up) {
                return;
            }
            const bool standalone = g_standalone;
            TakeDown();
            if (!standalone) {
                if (a_movie) {
                    PutBack(*a_movie, a_searching);
                }
                if (a_searching) {
                    g_given = true;
                }
            }
            SKSE::log::debug("[map] Lodestar's location search is down{}", (!standalone && a_searching) ? ": the movie's own is shown" : "");
        }

        // The player picked a place: in standalone mode jumps directly via SKSE64's skse.ShowOnMap; on SkyUI's
        // movie picks the row in its search so the game returns to the world map.
        void Pick(RE::GFxMovieView& a_movie, int a_index)
        {
            const auto sent = std::ranges::find(g_places, a_index, &Place::index);
            if (sent == g_places.end()) {
                SKSE::log::warn("[map] the search picked marker {}, which it was not sent", a_index);
                return;
            }
            if (g_standalone) {
                const int         type = sent->type;
                const std::string name = sent->name;
                TakeDown();
                RE::GFxValue skse;
                if ((a_movie.GetVariable(&skse, "_global.skse") || a_movie.GetVariable(&skse, "skse")) && skse.IsObject()) {
                    const RE::GFxValue arg[] = { RE::GFxValue{ static_cast<double>(a_index) } };
                    if (!skse.Invoke("ShowOnMap", nullptr, arg, 1)) {
                        SKSE::log::warn("[map] standalone search: skse.ShowOnMap({}) returned false for '{}'", a_index, name);
                    } else {
                        SKSE::log::debug("[map] standalone search picked '{}' (marker {}): skse.ShowOnMap({})", name, a_index, a_index);
                    }
                } else {
                    SKSE::log::warn("[map] standalone search could not find _global.skse.ShowOnMap");
                }
                Glow::Mark(a_index, type, name);
                if (g_tell) {
                    g_tell();
                }
                return;
            }
            RE::GFxValue entries;
            RE::GFxValue entry;
            if (Entries(a_movie, entries)) {
                const auto count = entries.GetArraySize();
                for (std::uint32_t i = 0; i < count; ++i) {
                    if (entries.GetElement(i, &entry) && entry.IsObject()) {
                        if (const auto place = Read(entry); place.index == a_index && Trimmed(place.name) == sent->name) {
                            RE::GFxValue search;
                            RE::GFxValue event;
                            a_movie.GetVariable(&search, kSearch);
                            a_movie.CreateObject(&event);
                            event.SetMember("entry", entry);
                            const RE::GFxValue press[] = { event };
                            if (search.IsObject() && search.Invoke("onLocationListPress", nullptr, press, 1)) {
                                SKSE::log::debug("[map] the search picked {} (marker {}): the movie shows it on the map", sent->name, a_index);
                                Glow::Mark(a_index, sent->type, sent->name);
                            } else {
                                SKSE::log::warn("[map] the movie's search would not pick {}: the movie's own search is back", sent->name);
                                Close(&a_movie, true);
                                g_tell();
                            }
                            return;
                        }
                    }
                }
            }
            // The movie made its markers anew since: the page's list is stale.
            SKSE::log::warn("[map] marker {} ({}) is no longer in the movie's search: the places are sent again", a_index, sent->name);
            bool loading = false;
            Send(Places(a_movie, loading), loading);
        }

        // The player is done with the search: the movie goes back to the world map, as its World Map button
        // has it, which takes the search down.
        void Back(RE::GFxMovieView& a_movie)
        {
            if (g_standalone) {
                TakeDown();
                if (g_tell) {
                    g_tell();
                }
                SKSE::log::debug("[map] standalone location search closed");
                return;
            }
            RE::GFxValue world;
            if (a_movie.GetVariable(&world, kWorldMap) && world.IsObject() && world.Invoke("OnLocalButtonClick")) {
                SKSE::log::debug("[map] the search is closed: back to the world map");
                return;
            }
            SKSE::log::warn("[map] the movie would not go back to the world map: its own location search is back");
            Close(&a_movie, true);
            g_tell();
        }

        // What the page said on 'finder', on the game thread.
        void Heard(void* a_text)
        {
            const std::unique_ptr<std::string> text{ static_cast<std::string*>(a_text) };
            const auto                         movie = Movie();
            if (!g_up || !movie) {
                SKSE::log::debug("[map] not heard, the search is down: {}", *text);
                return;
            }
            if (*text == "close") {
                Back(*movie);
            } else if (const int index = PickedIndex(*text); index >= 0) {
                Pick(*movie, index);
            } else {
                SKSE::log::warn("[map] the search said what Lodestar does not know: {}", *text);
            }
        }

        // Magelight's page thread.
        void OnPage(MAGELIGHT_API::ViewId, const char* a_argument, void*)
        {
            auto* posted = new std::string{ a_argument ? a_argument : "" };
            if (Core::Host::Api()->PostGameTask(Heard, posted) != MAGELIGHT_API::Result::Ok) {
                delete posted;
            }
        }

        // The page has mounted, again if the host replaced it: it is sent what it shows.
        void OnReady(MAGELIGHT_API::ViewId, void*)
        {
            g_ready = true;
            if (g_up && !g_message.empty()) {
                Core::Host::Api()->InteropCall(g_view, kPlaces, g_message.c_str());
            }
        }

        // UI mode ended, not by Lodestar's own release (which finds the search down already): Escape while the
        // page does not hold it, a load screen, or the host refused it. The movie's own search is shown for the
        // rest of this one.
        void OnUiModeLeft(MAGELIGHT_API::ViewId, bool a_refused, void*)
        {
            if (!g_up) {
                return;
            }
            if (g_standalone) {
                SKSE::log::debug("[map] standalone search {}: closing cleanly", a_refused ? "never got the keys" : "lost the keys");
                TakeDown();
                if (g_tell) {
                    g_tell();
                }
                return;
            }
            SKSE::log::warn("[map] the search {}: the movie's own location search is back", a_refused ? "never got the keys" : "lost the keys");
            const auto movie = Movie();
            Close(movie.get(), true);
            g_tell();
        }
        void OnMenusHidden(bool a_hidden, void*)
        {
            if (a_hidden && g_up) {
                const bool standalone = g_standalone;
                const auto movie = Movie();
                Close(movie.get(), !standalone);
                if (standalone && g_tell) {
                    g_tell();
                }
            }
        }
    }

    bool Start(void (*a_tell)())
    {
        g_tell = a_tell;
        if (g_view) {
            return true;
        }
        const auto view = Core::Host::CreateView("mapfind", MAGELIGHT_API::Layer::Panel, { .fullscreen = true },
            { .ready = OnReady, .uiModeLeft = OnUiModeLeft, .menusHidden = OnMenusHidden }, "map");
        if (!view) {
            return false;
        }
        const auto* api = Core::Host::Api();
        api->RegisterJSListenerEx(view, "finder", OnPage, nullptr);
        // Only used inside the world map's location search: release its fullscreen render target once closed.
        api->SetViewHibernate(view, 30'000);
        // The pad as keys: the d-pad and left stick are the arrows, A is Enter, B is Escape.
        MAGELIGHT_API::GamepadConfig pad{};
        pad.size = sizeof(pad);
        pad.enabled = true;
        pad.style = MAGELIGHT_API::kGamepadStyleKeys;
        api->SetViewGamepad(view, &pad);
        g_view = view;
        return true;
    }

    void Follow(RE::GFxMovieView& a_movie, int a_state)
    {
        if (g_standalone) {
            if (a_state != 0) {
                Close(&a_movie, false);
            }
            return;
        }
        if (a_state != 2) {
            g_given = false;
            Close(&a_movie, false);
        } else if (!g_up && !g_given) {
            Open(a_movie);
        }
    }

    void OpenStandalone(const RE::MapMenu& a_menu, RE::GFxMovieView& a_movie)
    {
        auto* ui = RE::UI::GetSingleton();
        if (g_up || !Core::Host::MenusShowing() || Core::OStim::IsSceneRunning() ||
            (ui && (ui->IsMenuOpen(RE::Console::MENU_NAME) || ui->IsMenuOpen(RE::JournalMenu::MENU_NAME) ||
                       ui->IsMenuOpen(RE::MessageBoxMenu::MENU_NAME)))) {
            return;
        }
        if (!g_view || !g_ready) {
            SKSE::log::debug("[map] standalone search requested before view is ready");
            return;
        }
        bool loading = false;
        auto places = PlacesFromMenu(a_menu, a_movie, loading);
        Core::Host::SendTheme(g_view);
        Send(std::move(places), loading);
        Core::Host::ShowView(g_view, true);
        const auto result = Core::Host::RequestUIMode(g_view, MAGELIGHT_API::kUIModeFlagReclaim);
        if (result == MAGELIGHT_API::Result::Ok) {
            g_holdsKeys = true;
            g_up = true;
            g_standalone = true;
            SKSE::log::info("[map] standalone location search opened with {} places", g_places.size());
            if (g_tell) {
                g_tell();
            }
            if (loading) {
                LookAgain();
            }
            return;
        }
        SKSE::log::warn("[map] host refused UI mode for standalone location search ({})", static_cast<int>(result));
        TakeDown();
    }

    void End()
    {
        g_given = false;
        if (g_up) {
            const auto movie = Movie();
            Close(movie.get(), false);
        }
    }

    bool Up()
    {
        return g_up;
    }

    bool Standalone()
    {
        return g_up && g_standalone;
    }
}
