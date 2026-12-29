#include "surfaces/hub/Hub.h"

#include "core/MenuShell.h"
#include "core/Takeover.h"
#include "surfaces/cheats/Cheats.h"
#include "surfaces/effects/SurvivalLevel.h"
#include "surfaces/hub/Character.h"
#include "surfaces/notifications/History.h"

namespace Lodestar::Hub
{
    namespace
    {
        struct Entry
        {
            std::string_view id;         // what the page calls it
            double           selection;  // the number the game's own movie gives the engine for it
        };

        // The numbers are the movie's: its FrameToLabelMap is None, Skills, Magic, Inventory, Map (read from the
        // ActionScript of an installed tweenmenu.swf that keeps the vanilla layout).
        constexpr Entry kEntries[] = {
            { "skills", 1 },
            { "magic", 2 },
            { "items", 3 },
            { "map", 4 },
        };

        RE::IMenu* Build();

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void Close() override { RE::TweenMenu::CloseTweenMenu(); }
        };

        Core::Shadow         g_shadow{ RE::TweenMenu::MENU_NAME };
        Client               g_client;
        Core::MenuShell      g_shell{ "hub", g_shadow, g_client };

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        // What the vanilla menu shows besides its four entries: the date, the level, how far the next level
        // is, and whether one is waiting to be taken. Read on the engine's input thread: values only.
        Core::Json Client::State()
        {
            Core::Json state = Core::Json::object();
            auto*      player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return state;
            }
            state["level"] = player->GetLevel();
            // Enable Cheats: the star's list has the two Cheat Menu rows while it is on.
            state["cheats"] = Cheats::Enabled();
            if (const auto* skills = player->GetInfoRuntimeData().skills; skills && skills->data) {
                const float xp = skills->data->xp;
                const float needed = skills->data->levelThreshold;
                const bool  hasXp = needed > 0.0f && xp >= needed;
                const bool  sleepReq = Effects::SurvivalLevel::SleepToLevelUpRequired();
                const bool  sleeping = Effects::SurvivalLevel::IsPlayerSleeping();
                state["progress"] = needed > 0.0f ? std::clamp(xp / needed, 0.0f, 1.0f) : 0.0f;
                state["levelUp"] = Effects::SurvivalLevel::CanLevelUpNow(hasXp, sleepReq, sleeping);
                state["sleepToLevelUp"] = Effects::SurvivalLevel::NeedsSleepToLevelUp(hasXp, sleepReq, sleeping);
            }
            if (const auto* calendar = RE::Calendar::GetSingleton()) {
                char date[160]{};
                calendar->GetTimeDateString(date, static_cast<std::uint32_t>(std::size(date)), true);
                state["date"] = date;
            }
            SKSE::log::debug("[hub] shown: {}", state.dump(-1, ' ', false, Core::Json::error_handler_t::replace));
            return state;
        }

        // The page sends "open|<id>". The game's menu is asked as its own movie asks when the player picks an
        // entry: HighlightMenu(n), then OpenHighlightedMenu(n). Leaving the menu that opens closes the Tab
        // menu too, so the page never comes back from one.
        void Client::OnPage(std::string_view a_message)
        {
            if (a_message == "history") {
                // The history screen asks for the session's notifications, newest first.
                g_shell.Update({ { "history", Notifications::Lines().List() } });
                return;
            }
            if (a_message == "character") {
                // The Character Sheet asks for the player, both of its tabs in the one answer.
                if (auto character = ReadCharacter(); !character.is_null()) {
                    g_shell.Update({ { "character", std::move(character) } });
                }
                return;
            }
            if (a_message == "followers") {
                // The followers' sheets ask for everyone following the player, both tabs of each in the one answer.
                g_shell.Update({ { "followers", ReadFollowers() } });
                return;
            }
            if (a_message == "racemenu") {
                // The page steps aside at once; the race menu opens once the Tab menu has closed.
                g_shell.StepAside();
                OpenRaceMenu();
                return;
            }
            if (a_message == "cheats|mod" || a_message == "cheats|item") {
                // As RaceMenu: the page steps aside, and the Cheat Menu opens once the Tab menu has closed.
                // Nothing when cheats were switched off since the page was shown.
                if (!Cheats::Enabled()) {
                    return;
                }
                const bool itemSearch = a_message == "cheats|item";
                g_shell.StepAside();
                OpenAfterTabMenu([itemSearch] { Cheats::Open(itemSearch); });
                return;
            }
            if (!a_message.starts_with("open|")) {
                return;
            }
            const auto entry = std::ranges::find(kEntries, a_message.substr(5), &Entry::id);
            if (entry == std::end(kEntries)) {
                return;
            }
            g_shell.StepAside();
            const RE::GFxValue selection[]{ RE::GFxValue{ entry->selection } };
            g_shadow.Call("HighlightMenu", selection);
            g_shadow.Call("OpenHighlightedMenu", selection);
        }

        class HubSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "hub"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[hub] not on VR: its menus are laid out differently and are not covered yet");
                    return false;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                // Until the page has mounted, the game's own menu opens.
                if (!g_shadow.Install(&Build, [](RE::IMenu&) { return g_shell.Ready(); })) {
                    g_shell.Stop();
                    return false;
                }
                return true;
            }

            // Switched off with the menu open: the page goes and the game's own menu comes into view.
            void Disable() override
            {
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<HubSurface>();
    }
}
