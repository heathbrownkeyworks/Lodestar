#include "surfaces/banners/Banners.h"

#include "core/Host.h"
#include "core/HudMovie.h"
#include "core/HudVeil.h"
#include "core/HudView.h"

#undef PlaySound  // Windows' macro, which would rename the game's function

namespace Lodestar::Banners
{
    namespace
    {
        using Call = RE::GFxFunctionHandler::Params;

        // The part of the HUD movie the game hands its banners to.
        constexpr const char* kMovieBanners = "_root.HUDMovieBaseInstance.QuestUpdateBaseInstance";

        // A page that has not said it is done after this long is taken to be gone, so the game's queue
        // cannot be held for good. Far longer than any banner stays.
        constexpr auto kLongest = std::chrono::seconds(30);

        // The whole screen, so the page can put a banner where it likes. Shown only while one is up.
        Core::HudView g_view{ "banners", { .fullscreen = true, .clickThrough = true }, 30'000 };
        Core::HudVeil g_veil{ "banners", { "QuestUpdateBaseInstance" } };
        bool          g_listening = false;

        // Banners come wherever the game calls its HUD movie, and the page answers on Magelight's page
        // thread, so the state below is guarded.
        std::mutex                            g_lock;
        std::uint32_t                         g_seq = 0;  // of the banner the page has now
        bool                                  g_busy = false;  // the page has one up
        std::chrono::steady_clock::time_point g_since;

        std::string Text(const Call& a_call, std::uint32_t a_index)
        {
            return a_index < a_call.argCount && a_call.args[a_index].IsString() ? a_call.args[a_index].GetString() : "";
        }

        double Number(const Call& a_call, std::uint32_t a_index)
        {
            return a_index < a_call.argCount && a_call.args[a_index].IsNumber() ? a_call.args[a_index].GetNumber() : 0.0;
        }

        // The game leaves a banner's objectives in the movie's ObjectivesA before it hands the banner over:
        // a text and a status for each, one after the other.
        bool ObjectiveList(const RE::GFxValue& a_banners, RE::GFxValue& a_list)
        {
            return a_banners.GetMember("ObjectivesA", &a_list) && a_list.IsArray();
        }

        Core::Json Objectives(const RE::GFxValue& a_banners, std::uint32_t a_count)
        {
            Core::Json   lines = Core::Json::array();
            RE::GFxValue list;
            if (!ObjectiveList(a_banners, list)) {
                return lines;
            }
            const std::uint32_t count = (std::min)(a_count, list.GetArraySize() / 2);
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue text;
                RE::GFxValue status;
                list.GetElement(i * 2, &text);
                list.GetElement(i * 2 + 1, &status);
                lines.push_back({ { "text", text.IsString() ? text.GetString() : "" },
                    { "status", status.IsString() ? status.GetString() : "" } });
            }
            return lines;
        }

        // The movie's own words for a level gained, in the game's language.
        std::string LevelUpText(const RE::GFxValue& a_banners)
        {
            RE::GFxValue field;
            RE::GFxValue text;
            return a_banners.GetMember("LevelUpTextInstance", &field) && field.IsObject() && field.GetMember("text", &text) &&
                           text.IsString() ?
                       text.GetString() :
                       "";
        }

        // ShowNotification(text, status, sound, objectives, type, level, from, to, dragon text).
        // Type: 0 or none a quest (and a place discovered), 1 a skill, 2 the player's level, 3 a word of power.
        // From and to are how far the player is to the next level, 0 to 1, before and after.
        // The sound's name goes to the page as well: with the type it is all the game tells of a banner's kind
        // that is not in the game's language, and the page picks the banner's icon by it. Which names the game
        // passes has not been seen: the log line below shows them.
        bool Show(const Call& a_call)
        {
            if (!a_call.thisPtr || !g_view.Id()) {
                return false;
            }
            if (!Core::Host::MenusShowing()) {
                std::scoped_lock lock(g_lock);
                g_busy = false;
                g_view.Hide();
                RE::GFxValue list;
                if (ObjectiveList(*a_call.thisPtr, list)) {
                    list.SetArraySize(0);
                }
                return true;
            }
            const std::string sound = Text(a_call, 2);
            const double      from = Number(a_call, 6);
            const double      to = Number(a_call, 7);

            Core::Json banner{
                { "text", Text(a_call, 0) },
                { "status", Text(a_call, 1) },
                { "sound", sound },
                { "objectives", Objectives(*a_call.thisPtr, static_cast<std::uint32_t>((std::max)(Number(a_call, 3), 0.0))) },
                { "type", static_cast<int>(Number(a_call, 4)) },
                { "level", static_cast<int>(Number(a_call, 5)) },
                { "from", from },
                { "to", to },
                { "dragon", Text(a_call, 8) },
                { "levelUp", from < 1.0 && to >= 1.0 ? LevelUpText(*a_call.thisPtr) : "" },
            };

            std::scoped_lock lock(g_lock);
            banner["seq"] = g_seq + 1;
            const std::string message = banner.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
            if (!g_view.ShowOrWake("banner", message)) {
                return false;
            }
            ++g_seq;
            g_busy = true;
            g_since = std::chrono::steady_clock::now();

            // The movie empties the list as it draws the objectives. These are the page's now.
            RE::GFxValue list;
            if (ObjectiveList(*a_call.thisPtr, list)) {
                list.SetArraySize(0);
            }
            if (!sound.empty()) {
                RE::PlaySound(sound.c_str());
            }
            SKSE::log::debug("[banners] {}", message);
            return true;
        }

        // CanShowNotification(): the game asks before it hands over the next banner. While the page has one
        // up the answer is no; otherwise the movie answers for itself, as it may have one of its own up.
        bool CanShow(const Call& a_call)
        {
            std::scoped_lock lock(g_lock);
            if (!g_busy) {
                return false;
            }
            if (std::chrono::steady_clock::now() - g_since > kLongest) {
                SKSE::log::warn("[banners] the page never finished a banner: taking the next one anyway");
                g_busy = false;
                g_view.Hide();
                return false;
            }
            if (a_call.retVal) {
                a_call.retVal->SetBoolean(false);
            }
            return true;
        }

        // The number of the banner a page message is about, when it is the one the page has now.
        bool Current(const char* a_argument)
        {
            const std::string_view argument = a_argument ? a_argument : "";
            std::uint32_t          seq = 0;
            return std::from_chars(argument.data(), argument.data() + argument.size(), seq).ec == std::errc{} && g_busy &&
                   seq == g_seq;
        }

        // Page thread: Magelight calls only, nothing from RE::. The page is done with its banner.
        void OnIdle(MAGELIGHT_API::ViewId, const char* a_argument, void*)
        {
            std::scoped_lock lock(g_lock);
            if (Current(a_argument)) {
                g_busy = false;
                g_view.Hide();
            }
        }

        // Page thread. The page has put objectives up: the movie plays this sound when it does.
        void OnCue(MAGELIGHT_API::ViewId, const char* a_argument, void*)
        {
            bool current = false;
            {
                std::scoped_lock lock(g_lock);
                current = Current(a_argument);
            }
            if (current) {
                if (const auto* api = Core::Host::Api()) {
                    api->PostGameTask([](void*) { RE::PlaySound("UIObjectiveNew"); }, nullptr);
                }
            }
        }

        // Suppresses Experience's ShowLevelUpMeter Flash animation while Lodestar's banners surface is active
        // (Lodestar's Vitals player slab renders live XP progress, and actual level-up arrives via ShowNotification).
        bool OnLevelMeter(const Call&)
        {
            return true;
        }

        Core::MovieTap g_tap{ "banners", { { "ShowNotification", Show }, { "CanShowNotification", CanShow } }, kMovieBanners };
        Core::MovieTap g_levelMeterTap{ "banners", { { "ShowLevelUpMeter", OnLevelMeter } }, kMovieBanners, true };

        // The name of the place the player has come to, which the game shows for a moment on arriving. It
        // has a view of its own, as it comes and goes whatever banner is up.
        Core::HudView g_placeView{ "place", { .fullscreen = true, .clickThrough = true }, 30'000 };
        std::mutex    g_placeLock;
        std::uint32_t g_placeSeq = 0;  // of the name the page has now
        bool          g_placeUp = false;

        // SetLocationName(name). The page gets "<number>|<name>" and sends the number back when it is done.
        bool ShowPlace(const Call& a_call)
        {
            const std::string name = Text(a_call, 0);
            if (!Core::Host::MenusShowing()) {
                std::scoped_lock lock(g_placeLock);
                g_placeUp = false;
                g_placeView.Hide();
                return !name.empty();
            }
            std::scoped_lock  lock(g_placeLock);
            if (name.empty() || !g_placeView.ShowOrWake("place", std::format("{}|{}", g_placeSeq + 1, name))) {
                return false;
            }
            ++g_placeSeq;
            g_placeUp = true;
            SKSE::log::debug("[banners] place \"{}\"", name);
            return true;
        }

        // Page thread: Magelight calls only. A late answer must not hide the view under a newer name.
        void OnPlaceIdle(MAGELIGHT_API::ViewId, const char* a_argument, void*)
        {
            const std::string_view argument = a_argument ? a_argument : "";
            std::uint32_t          seq = 0;
            if (std::from_chars(argument.data(), argument.data() + argument.size(), seq).ec != std::errc{}) {
                return;
            }
            std::scoped_lock lock(g_placeLock);
            if (g_placeUp && seq == g_placeSeq) {
                g_placeUp = false;
                g_placeView.Hide();
            }
        }

        void OnBannerMenusHidden(bool a_hidden)
        {
            if (!a_hidden) {
                return;
            }
            std::scoped_lock lock(g_lock);
            g_busy = false;
            g_view.Hide();
        }

        void OnPlaceMenusHidden(bool a_hidden)
        {
            if (!a_hidden) {
                return;
            }
            std::scoped_lock lock(g_placeLock);
            g_placeUp = false;
            g_placeView.Hide();
        }

        Core::MovieTap g_placeTap{ "banners", { { "SetLocationName", ShowPlace } } };

        class BannersSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "banners"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Banners" } }; }

            bool Enable(const Core::Json&) override
            {
                g_view.OnMenusHiddenDo(OnBannerMenusHidden);
                g_placeView.OnMenusHiddenDo(OnPlaceMenusHidden);
                if (!g_view.Create() || !g_placeView.Create()) {
                    return false;
                }
                if (!g_listening) {
                    g_view.Listen("idle", OnIdle);
                    g_view.Listen("cue", OnCue);
                    g_placeView.Listen("idle", OnPlaceIdle);
                    g_listening = true;
                }
                if (!g_tap.Install()) {
                    return false;
                }
                if (!g_placeTap.Install()) {
                    g_tap.Remove();
                    return false;
                }
                g_levelMeterTap.Install();
                g_veil.Install();
                return true;
            }

            // What the pages have up goes; the game hands the next ones to its movie.
            void Disable() override
            {
                g_veil.Remove();
                g_levelMeterTap.Remove();
                g_tap.Remove();
                g_placeTap.Remove();
                {
                    std::scoped_lock lock(g_lock);
                    g_busy = false;
                    g_view.Hide();
                }
                std::scoped_lock lock(g_placeLock);
                g_placeUp = false;
                g_placeView.Hide();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<BannersSurface>();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
            {
                std::scoped_lock lock(g_lock);
                g_busy = false;
                g_view.Hide();
            }
            {
                std::scoped_lock lock(g_placeLock);
                g_placeUp = false;
                g_placeView.Hide();
            }
        }
    }
}
