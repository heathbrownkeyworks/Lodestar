#include "surfaces/compass/Compass.h"

#include <ctime>

#include "core/Frame.h"
#include "core/HudMovie.h"
#include "core/HudVeil.h"
#include "core/HudView.h"
#include "core/Stillness.h"
#include "surfaces/compass/FloatingMarkers.h"
#include "surfaces/compass/Markers.h"
#include "surfaces/compass/Marks.h"
#include "surfaces/hud/Shout.h"

namespace Lodestar::Compass
{
    namespace
    {
        using Call = RE::GFxFunctionHandler::Params;
        using Clock = std::chrono::steady_clock;

        // The view's size in units of a 1080-line screen: the Split Wings clock header above the strip, the
        // strip with the light around its ends, its needle and the voice/label under it, and no more, so a
        // turn repaints that much and not the whole screen. Both divide by six, so the view is whole pixels
        // at 720, 900, 1080, 1440 and 2160 lines. The page measures itself against the same two numbers
        // (web/packages/compass/src/App.svelte).
        constexpr int kWide = 840;
        constexpr int kTall = 168;

        // Frames with the HUD up and no word of the compass from the game before the log says so.
        constexpr int kPatience = 600;

        // How often the log gets a sample of what the game sends.
        constexpr auto kSampleEvery = std::chrono::seconds(10);

        // How often the game/wall clock header is re-read and formatted.
        constexpr auto kClockEvery = std::chrono::seconds(1);

        // Made at the first Enable, when the screen's size is known, and never taken down.
        std::optional<Core::HudView> g_view;

        // Where Place put the view, and a unit in pixels, so it can be moved where the player put the compass in the
        // arrange view (Core::Host::ShiftOf, docs/contracts/widgets.md, "Parts"). Game thread.
        MAGELIGHT_API::MagelightMod::ViewOpts g_home;
        double                                g_unit = 1.0;
        std::int32_t                          g_screenWide = 0;
        std::uint64_t                         g_shifted = ~0ull;  // the Host::ShiftsChanged the view was moved for

        // The game's own compass and shout meter. Made clear only once the game's calls have come and the
        // page can draw them: until then the game's own, or another mod's, is all the player has.
        Core::HudVeil g_veil{ "compass", { "CompassShoutMeterHolder" } };

        // The game tells its movie on whichever thread drives the HUD; the page is sent once a frame on the
        // game thread. Everything from here to g_sample is under the lock.
        std::mutex        g_lock;
        Told              g_told;
        bool              g_arrived = false;  // SetCompassAngle has been called since the surface went on
        RE::GFxMovie*     g_angleMovie = nullptr;  // the movies whose first calls are in the log
        RE::GFxMovie*     g_markerMovie = nullptr;
        RE::GFxMovie*     g_shoutMovie = nullptr;
        Frames            g_cachedFrames;          // cached six Scaleform frame lookups for g_markerMovie
        bool              g_hasFrames = false;
        Clock::time_point g_sample;  // when the markers were last sampled into the log

        // Game thread.
        Options                  g_options;  // the compass section of the settings
        Facing                   g_facing;
        Clock::time_point        g_lastFrame;  // when the tick last ran, for how long a marker has been faced
        Clock::time_point        g_clockAt;    // when the clock header was last built
        std::optional<ClockInfo> g_cachedClock;
        Reading                  g_sent;  // what the page has now
        bool    g_shown = false;
        bool    g_shoutWasOn = false;
        bool    g_veiled = false;
        int     g_waited = 0;  // frames with the HUD up and nothing from the game; -1 once the log has said so

        double Number(const Call& a_call, std::uint32_t a_index, double a_else)
        {
            return a_index < a_call.argCount && a_call.args[a_index].IsNumber() ? a_call.args[a_index].GetNumber() : a_else;
        }

        int Member(const RE::GFxValue& a_hud, const char* a_name)
        {
            RE::GFxValue value;
            return a_hud.GetMember(a_name, &value) && value.IsNumber() ? static_cast<int>(value.GetNumber()) : 0;
        }

        // SetCompassAngle(aPlayerAngle, aCompassAngle, abShowCompass), in degrees. The movie's own runs as
        // well: it costs nothing while its clip is clear, and keeps whatever reads the movie working.
        bool OnAngle(const Call& a_call)
        {
            if (a_call.argCount < 2 || !a_call.args[0].IsNumber() || !a_call.args[1].IsNumber()) {
                return false;
            }
            const double player = a_call.args[0].GetNumber();
            const double compass = a_call.args[1].GetNumber();
            // The movie shows its compass for anything but a plain no.
            const bool show = a_call.argCount < 3 || !a_call.args[2].IsBool() || a_call.args[2].GetBool();

            std::scoped_lock lock(g_lock);
            g_told.player = player;
            g_told.compass = compass;
            g_told.show = show;
            g_arrived = true;
            if (g_angleMovie != a_call.movie) {
                g_angleMovie = a_call.movie;
                // Believed, not seen: both angles are degrees, 0 north and 90 east, and equal on foot.
                SKSE::log::debug("[compass] SetCompassAngle arrives: player {}, compass {}, show {} ({} arguments)", player, compass,
                    show, a_call.argCount);
            }
            return false;
        }

        // SetCompassMarkers(): the game has left its markers in the movie's CompassTargetDataA, four numbers
        // for each: heading, alpha, the frame of its icon, scale. The scale is not used: the page sizes a
        // marker by its kind.
        bool OnMarkers(const Call& a_call)
        {
            if (!a_call.thisPtr) {
                return false;
            }
            const RE::GFxValue& hud = *a_call.thisPtr;

            RE::GFxValue list;
            const bool   listed = hud.GetMember("CompassTargetDataA", &list) && list.IsArray();
            const auto   count = listed ? list.GetArraySize() / 4 : 0;

            std::vector<Raw> marks;
            std::string      sample;
            const auto       now = Clock::now();

            std::scoped_lock lock(g_lock);
            const bool       first = !g_hasFrames || g_markerMovie != a_call.movie;
            if (first) {
                // Believed, not seen: these six names. The movie reads each from a label of its marker clip.
                g_cachedFrames = Frames{ .quest = Member(hud, "CompassMarkerQuest"),
                    .questDoor = Member(hud, "CompassMarkerQuestDoor"),
                    .playerSet = Member(hud, "CompassMarkerPlayerSet"),
                    .enemy = Member(hud, "CompassMarkerEnemy"),
                    .locations = Member(hud, "CompassMarkerLocations"),
                    .undiscovered = Member(hud, "CompassMarkerUndiscovered") };
                g_hasFrames = true;
            }
            const Frames frames = g_cachedFrames;
            const bool   sampled = first || now - g_sample >= kSampleEvery;
            for (std::uint32_t i = 0; i < count && marks.size() < kMost; ++i) {
                RE::GFxValue values[4];
                bool         whole = true;
                for (std::uint32_t part = 0; part < 4; ++part) {
                    whole = list.GetElement(i * 4 + part, &values[part]) && values[part].IsNumber() && whole;
                }
                if (!whole) {
                    continue;
                }
                marks.push_back({ values[0].GetNumber(), values[1].GetNumber(), static_cast<int>(values[2].GetNumber()) });
                if (sampled && i < 8) {
                    sample += std::format(" [{:.1f} {:.0f} {:.0f} {:.0f}]", values[0].GetNumber(), values[1].GetNumber(),
                        values[2].GetNumber(), values[3].GetNumber());
                }
            }
            if (first) {
                g_markerMovie = a_call.movie;
                SKSE::log::debug(
                    "[compass] marker frames: quest {}, quest door {}, the player's {}, enemy {}, places from {}, undiscovered from {}{}",
                    frames.quest, frames.questDoor, frames.playerSet, frames.enemy, frames.locations, frames.undiscovered,
                    listed ? "" : "; the movie has no CompassTargetDataA");
            }
            if (sampled) {
                g_sample = now;
                SKSE::log::debug("[compass] {} markers, the first as [heading alpha frame scale]:{}", count, sample);
            }
            // What the hooks saw, in the same order. Read() pairs them only when the counts agree.
            g_told.details = Markers::Take();
            if (sampled && !g_told.details.empty()) {
                std::string pairs;
                for (std::size_t i = 0; i < marks.size() && i < g_told.details.size() && i < 8; ++i) {
                    pairs += std::format(" [{} {}]", Name(Classify(frames, marks[i].frame).kind), Name(g_told.details[i].kind));
                }
                SKSE::log::debug("[compass] {} markers, {} details, as [movie hook]:{}", marks.size(), g_told.details.size(), pairs);
            }
            g_told.frames = frames;
            g_told.marks = std::move(marks);
            return false;
        }

        // SetShoutMeterPercent(aPercent, abForce): how far the voice has come back.
        // Believed, not seen: 0 just after a shout, 100 when it can be used again.
        bool OnShout(const Call& a_call)
        {
            const double percent = Number(a_call, 0, 100.0);

            std::scoped_lock lock(g_lock);
            g_told.shout = percent;
            if (g_shoutMovie != a_call.movie) {
                g_shoutMovie = a_call.movie;
                SKSE::log::debug("[compass] SetShoutMeterPercent arrives: {} ({} arguments)", percent, a_call.argCount);
            }
            return false;
        }

        // FlashShoutMeter(): the player called on a voice that has not come back.
        bool OnFlash(const Call&)
        {
            std::scoped_lock lock(g_lock);
            ++g_told.flashes;
            SKSE::log::debug("[compass] FlashShoutMeter, with the shout meter at {}", g_told.shout);
            return false;
        }

        // Two taps, so a HUD movie that lacks the shout meter's functions still gives up its compass.
        Core::MovieTap g_compassTap{ "compass", { { "SetCompassAngle", OnAngle }, { "SetCompassMarkers", OnMarkers } } };
        Core::MovieTap g_shoutTap{ "compass", { { "SetShoutMeterPercent", OnShout }, { "FlashShoutMeter", OnFlash } } };

        // The HUD modes in which the compass shows: the movie's own, less "DialogueMode", since no compass
        // shows while the player talks. Unknown (before the first mode message) counts as one of them.
        bool ModeShows(const std::string& a_mode)
        {
            constexpr std::string_view kShown[] = { "", "All", "Favor", "Swimming", "HorseMode", "WarHorseMode", "StealthMode" };
            return std::ranges::find(kShown, std::string_view{ a_mode }) != std::end(kShown);
        }

        // Menus that leave the HUD open with its mode not saying so, asked for by name: the character's making
        // (the game's RaceSex Menu, which RaceMenu takes over) keeps the mode as it was, and the Dialogue Menu
        // may open before its mode message comes, or close a menu it opened (the trade window) without one.
        bool Covered()
        {
            auto* ui = RE::UI::GetSingleton();
            return ui && (ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME) || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) ||
                             ui->IsMenuOpen(RE::MainMenu::MENU_NAME) || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME));
        }

        // Sends the page what the game last said, when it differs from what the page has, and takes the view
        // down while the game would draw no compass.
        // The view where the player put the compass, or back at its home, whenever the parts' shifts change. The
        // page draws where it always does inside its view, so the view itself moves. Kept on the screen.
        void MoveView()
        {
            const auto  changed = Core::Host::ShiftsChanged();
            const auto* api = Core::Host::Api();
            if (changed == g_shifted || !api || !g_view || !g_view->Id()) {
                return;
            }
            g_shifted = changed;
            const auto shift = Core::Host::ShiftOf("Compass").value_or(std::pair{ 0.0, 0.0 });
            const int  x = std::clamp(g_home.x + static_cast<int>(std::lround(shift.first * g_unit)), 0, (std::max)(0, g_screenWide - g_home.w));
            const int  y = (std::max)(0, g_home.y + static_cast<int>(std::lround(shift.second * g_unit)));
            api->SetViewBounds(g_view->Id(), x, y, g_home.w, g_home.h);
            SKSE::log::debug("[compass] the view is at {}, {}", x, y);
        }

        std::optional<ClockInfo> ReadClock(Clock::time_point a_now)
        {
            if (g_cachedClock && g_clockAt != Clock::time_point{} && a_now - g_clockAt < kClockEvery) {
                return g_cachedClock;
            }
            const auto* calendar = RE::Calendar::GetSingleton();
            if (!calendar) {
                g_cachedClock.reset();
                g_clockAt = {};
                return std::nullopt;
            }
            std::tm           local{};
            const std::time_t wall = std::time(nullptr);
            localtime_s(&local, &wall);
            g_cachedClock = BuildClock(calendar->GetHour(), static_cast<int>(calendar->GetDayOfWeek()),
                static_cast<int>(calendar->GetDay()), static_cast<int>(calendar->GetMonth()),
                static_cast<int>(calendar->GetYear()), local.tm_hour, local.tm_min, calendar->GetDayName(),
                calendar->GetMonthName());
            g_clockAt = a_now;
            return g_cachedClock;
        }

        class Tick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                MoveView();
                const bool up = Core::Hud::Visible() && ModeShows(Core::Hud::Mode()) && !Covered();
                const auto tick = Clock::now();
                Reading    now;
                {
                    std::scoped_lock lock(g_lock);
                    if (!g_arrived) {
                        // Another compass (Compass Navigation Overhaul replaces the game's in native code) may
                        // mean these calls never come. The page then stays empty, and the game's HUD untouched.
                        if (up && g_waited >= 0 && ++g_waited == kPatience) {
                            g_waited = -1;
                            SKSE::log::warn("[compass] the game has not called SetCompassAngle in {} frames with its HUD up: "
                                            "another mod draws the compass, and Lodestar's stays empty",
                                kPatience);
                        }
                        return;
                    }
                    now = Read(g_told, g_options);
                    const bool shoutOn = Shout::On();
                    if (shoutOn) {
                        LeaveVoice(now);
                    } else if (g_shoutWasOn) {
                        // Sync flash baseline so flashes that occurred while Shout Gauge owned voice do not replay.
                        g_sent.flash = now.flash;
                    }
                    g_shoutWasOn = shoutOn;
                    // Capped, as Stillness is, so a load screen or a hitch is no long look at a marker.
                    const double seconds = g_lastFrame == Clock::time_point{} ? 0.0 :
                                               (std::min)(std::chrono::duration<double>(tick - g_lastFrame).count(), 0.25);
                    g_lastFrame = tick;
                    if (const auto faced = g_facing.Update(now, seconds)) {
                        now.focus = Describe(now, *faced, g_told, g_options);
                    }
                }
                now.still = Stillness::Still();
                if (g_options.clock && now.strip) {
                    now.clock = ReadClock(tick);
                }
                if (!g_veiled && g_view->Ready()) {
                    g_veiled = g_veil.Install();
                }
                if (!up || !Draws(now)) {
                    if (g_shown) {
                        g_shown = false;
                        g_view->Hide();
                    }
                    return;
                }
                if (!g_view->Ready()) {
                    g_view->Wake();
                    return;
                }
                // A page that is not up yet is tried again at the next frame. When only the heading/shout/focus
                // changed, send a marker-less delta via Send() so turning does not resend all 49 markers every 0.1°
                // AND HudView's stored replay payload keeps the full marker set.
                const bool sendMarks = !g_shown || now.marks != g_sent.marks;
                if (!g_shown || now != g_sent) {
                    const bool ok = sendMarks ? g_view->Show("compass", Text(now, true)) :
                                                g_view->Send("compass", Text(now, false).c_str());
                    if (ok) {
                        g_sent = std::move(now);
                        g_shown = true;
                    }
                }
            }
        };

        Tick g_tick;

        // The host places a view in pixels of the backbuffer from one of its corners, so the top middle is
        // worked out from the screen's size. False when neither the host nor the game knows the size yet.
        bool Place(MAGELIGHT_API::MagelightMod::ViewOpts& a_options)
        {
            std::int32_t wide = 0;
            std::int32_t tall = 0;
            if (const auto* api = Core::Host::Api()) {
                api->GetDisplaySize(&wide, &tall);
            }
            if (wide <= 0 || tall <= 0) {
                // The host has drawn no frame yet. Believed, not seen: the game's own size is the backbuffer's.
                if (const auto* state = RE::BSGraphics::State::GetSingleton()) {
                    wide = static_cast<std::int32_t>(state->screenWidth);
                    tall = static_cast<std::int32_t>(state->screenHeight);
                }
            }
            if (wide <= 0 || tall <= 0) {
                return false;
            }
            a_options.clickThrough = true;
            a_options.anchor = MAGELIGHT_API::Anchor::TopLeft;
            a_options.w = (std::min)(kWide * tall / 1080, wide);
            a_options.h = kTall * tall / 1080;
            a_options.x = (wide - a_options.w) / 2;
            a_options.y = 0;
            g_home = a_options;
            g_unit = tall / 1080.0;
            g_screenWide = wide;
            SKSE::log::info("[compass] the screen is {} by {}: the view is {} by {} at {}, 0", wide, tall, a_options.w, a_options.h,
                a_options.x);
            return true;
        }

        class CompassSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "compass"; }
            Core::Json       Defaults() const override { return SettingDefaults(); }
            Core::Json       Panel() const override { return { { "title", "Compass" }, { "fields", SettingFields() } }; }

            bool Enable(const Core::Json& a_settings) override
            {
                if (!g_view) {
                    MAGELIGHT_API::MagelightMod::ViewOpts options;
                    if (!Place(options)) {
                        SKSE::log::warn("[compass] the screen's size is not known: the game draws its own compass");
                        return false;
                    }
                    g_view.emplace("compass", options);
                    g_view->OnReadyDo([] { g_shown = false; });
                }
                if (!g_view->Create()) {
                    return false;
                }
                g_shifted = ~0ull;
                Configure(a_settings);
                g_facing.Reset();
                g_lastFrame = {};
                g_clockAt = {};
                g_cachedClock.reset();
                {
                    std::scoped_lock lock(g_lock);
                    g_told = {};
                    g_arrived = false;
                    g_angleMovie = nullptr;
                    g_markerMovie = nullptr;
                    g_shoutMovie = nullptr;
                    g_cachedFrames = {};
                    g_hasFrames = false;
                }
                g_waited = 0;
                if (!g_compassTap.Install()) {
                    return false;
                }
                if (!g_shoutTap.Install()) {
                    g_compassTap.Remove();
                    return false;
                }
                // Without the hooks the compass is as it was: no names, distances or city places.
                if (Markers::Install()) {
                    Markers::SetRecording(true);
                }
                Floating::SetEnabled(true);
                Stillness::Use();
                Core::Frame::Use(g_tick);
                return true;
            }

            // The page's compass goes, and the game's shows again at the next HUD message.
            void Disable() override
            {
                Core::Frame::Unuse(g_tick);
                Stillness::Unuse();
                Floating::SetEnabled(false);
                Markers::SetRecording(false);
                // The game's own compass gets its places back as they were: no city's from outside.
                Markers::SetInside(false);
                g_compassTap.Remove();
                g_shoutTap.Remove();
                if (g_veiled) {
                    g_veil.Remove();
                    g_veiled = false;
                }
                g_shown = false;
                g_clockAt = {};
                g_cachedClock.reset();
                if (g_view) {
                    g_view->Hide();
                }
            }

            void Configure(const Core::Json& a_settings) override
            {
                g_options = OptionsFrom(a_settings);
                Markers::SetInside(g_options.inside);
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<CompassSurface>();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
            {
                std::scoped_lock lock(g_lock);
                g_told = {};
                g_arrived = false;
                g_angleMovie = nullptr;
                g_markerMovie = nullptr;
                g_shoutMovie = nullptr;
                g_cachedFrames = {};
                g_hasFrames = false;
            }
            g_facing.Reset();
            g_lastFrame = {};
            g_clockAt = {};
            g_cachedClock.reset();
            g_sent = {};
            g_shoutWasOn = false;
            g_waited = 0;
            if (g_shown) {
                g_shown = false;
                if (g_view) {
                    g_view->Hide();
                }
            }
            Floating::Reset();
            Markers::Reset();
        }
    }
}
