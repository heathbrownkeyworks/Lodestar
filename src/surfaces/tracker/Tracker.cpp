#include "surfaces/tracker/Tracker.h"

#include "core/Frame.h"
#include "core/Hud.h"
#include "core/HudView.h"
#include "core/QuestWords.h"
#include "core/Stillness.h"
#include "surfaces/tracker/Board.h"

namespace Lodestar::Tracker
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        // How often the player's objectives are read. The list holds every objective the game has shown this
        // playthrough, so it is not read every frame; the stillness, which changes at once, is.
        constexpr auto kReadEvery = std::chrono::milliseconds(250);

        // The painted icon of a quest by the game's number for its kind, as the Journal's page has them.
        constexpr const char* kQuestArts[] = { "quest-side", "quest-main", "quest-college", "quest-thieves", "quest-brotherhood",
            "quest-companions", "quest-misc", "quest-daedric", "quest-side", "quest-civil-war", "quest-dawnguard", "quest-dragonborn" };

        // Made at the first Enable and never taken down. The whole screen, as the other HUD pages have: the page
        // measures in 1080ths of the screen's height and puts its column at the upper right.
        std::optional<Core::HudView> g_view;

        // Game thread.
        int               g_opacity = kDefaultOpacity;
        Board             g_board;
        Reading           g_read;  // the quests as last read, without the stillness
        Reading           g_sent;  // what the page has now
        bool              g_shown = false;
        Clock::time_point g_readAt;  // when the objectives were last read
        Clock::time_point g_start = Clock::now();
        std::string       g_miscName;
        bool              g_logged = false;  // the first reading is in the log

        double Seconds(Clock::time_point a_at)
        {
            return std::chrono::duration<double>(a_at - g_start).count();
        }

        // The Miscellaneous entry's name in the player's language, as the Journal names it.
        const std::string& MiscName()
        {
            if (g_miscName.empty()) {
                std::string name;
                g_miscName = SKSE::Translation::Translate("$MISCELLANEOUS", name) && !name.empty() ? name : "Miscellaneous";
            }
            return g_miscName;
        }

        State StateOf(const RE::BGSInstancedQuestObjective& a_shown, const RE::TESQuest& a_quest)
        {
            switch (a_shown.InstanceState) {
            case RE::QUEST_OBJECTIVE_STATE::kDisplayed:
                // Believed, not seen: a quest completed without its last objective marked done leaves it displayed.
                return a_quest.IsCompleted() ? State::kDone : State::kShown;
            case RE::QUEST_OBJECTIVE_STATE::kCompleted:
            case RE::QUEST_OBJECTIVE_STATE::kCompletedDisplayed:
                return State::kDone;
            case RE::QUEST_OBJECTIVE_STATE::kFailed:
            case RE::QUEST_OBJECTIVE_STATE::kFailedDisplayed:
                return State::kFailed;
            default:
                return State::kOther;
            }
        }

        // The player's objectives, in the game's order. Believed, not seen: read on the game thread, as the
        // loading screen reads them; scripts change the list on their own threads, and an objective's words
        // are read under its quest's alias lock.
        std::vector<Seen> Objectives(RE::PlayerCharacter& a_player)
        {
            std::vector<Seen> all;
            for (const auto& shown : a_player.GetObjectives()) {
                const auto* objective = shown.Objective;
                auto*       quest = objective ? objective->ownerQuest : nullptr;
                if (!quest) {
                    continue;
                }
                const State state = StateOf(shown, *quest);
                const bool  tracked = quest->IsActive();
                // Words are filled only for what may be drawn: an objective to do of a tracked quest, or one
                // done or failed that was on the board.
                if (state == State::kOther || (state == State::kShown ? !tracked : !g_board.Wants(quest->GetFormID(), objective->index))) {
                    continue;
                }
                const auto  type = quest->GetType();
                const auto  kind = static_cast<std::size_t>(type);
                const char* name = quest->GetName();
                Seen        seen{ .quest = quest->GetFormID(),
                           .name = name ? name : "",
                           .art = kind < std::size(kQuestArts) ? kQuestArts[kind] : "quest-side",
                           .misc = type == RE::QUEST_DATA::Type::kNone || type == RE::QUEST_DATA::Type::kMiscellaneous,
                           .tracked = tracked,
                           .index = objective->index,
                           .state = state };
                if (auto words = Core::FilledObjective(*quest, objective->displayText.c_str())) {
                    seen.text = std::move(*words);
                }
                all.push_back(std::move(seen));
            }
            return all;
        }

        // The HUD modes the tracker is drawn in. Unknown (before the first mode message) counts as one of them.
        bool ModeShows(const std::string& a_mode)
        {
            constexpr std::string_view kShown[] = { "", "All", "StealthMode", "Swimming", "HorseMode", "WarHorseMode" };
            return std::ranges::find(kShown, std::string_view{ a_mode }) != std::end(kShown);
        }

        // The character's making leaves the HUD open and its mode as it was, so it is asked for by name.
        bool Making()
        {
            auto* ui = RE::UI::GetSingleton();
            return ui && ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME);
        }

        class ModeEar final : public Core::Hud::Tap
        {
        public:
            bool OnHudMessage(RE::HUDMenu&, RE::UIMessage&) override { return false; }
        };

        ModeEar g_modeEar;

        class Tick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                auto*      ui = RE::UI::GetSingleton();
                auto*      player = RE::PlayerCharacter::GetSingleton();
                const bool up = ui && !ui->GameIsPaused() && player && Core::Hud::Visible() && ModeShows(Core::Hud::Mode()) && !Making();
                if (!up) {
                    if (g_shown) {
                        g_shown = false;
                        g_view->Hide();
                    }
                    return;
                }

                // Read again on time, and as soon as an objective that was done or failed has had its time.
                const auto   now = Clock::now();
                const double next = g_board.NextChange();
                if (now - g_readAt >= kReadEvery || (next > 0.0 && Seconds(now) >= next)) {
                    g_readAt = now;
                    g_read = g_board.Update(Objectives(*player), Seconds(now), MiscName());
                    if (!g_logged && !g_read.quests.empty()) {
                        g_logged = true;
                        SKSE::log::debug("[tracker] first reading: {}", Text(g_read));
                    }
                }

                if (g_read.quests.empty()) {
                    if (g_shown) {
                        g_shown = false;
                        g_view->Hide();
                    }
                    return;
                }
                const bool still = Stillness::Still();
                // Compare in place without copying g_read on unchanged frames; a page not up yet retries next frame.
                if (!g_shown || g_read.quests != g_sent.quests || g_read.more != g_sent.more || still != g_sent.still ||
                    g_opacity != g_sent.opacity) {
                    g_read.still = still;
                    g_read.opacity = g_opacity;
                    if (g_view->Show("tracker", Text(g_read))) {
                        g_sent = g_read;
                        g_shown = true;
                    }
                }
            }
        };

        Tick g_tick;

        class TrackerSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "tracker"; }
            Core::Json       Defaults() const override { return { { "opacity", kDefaultOpacity } }; }
            Core::Json       Panel() const override
            {
                using Core::Json;
                const Json opacity{ { "key", "opacity" }, { "label", "Opacity" }, { "min", 0 }, { "max", 100 }, { "step", 5 }, { "unit", "%" } };
                return { { "title", "Quest tracker" }, { "fields", Json::array({ opacity }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (!g_view) {
                    g_view.emplace("tracker", MAGELIGHT_API::MagelightMod::ViewOpts{ .fullscreen = true, .clickThrough = true });
                }
                if (!g_view->Create()) {
                    return false;
                }
                g_opacity = ReadOpacity(a_settings);
                g_board.Clear();
                g_read = {};
                g_readAt = {};
                Core::Hud::Use(g_modeEar);
                Stillness::Use();
                Core::Frame::Use(g_tick);
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_tick);
                Stillness::Unuse();
                Core::Hud::Unuse(g_modeEar);
                g_shown = false;
                if (g_view) {
                    g_view->Hide();
                }
            }

            void Configure(const Core::Json& a_settings) override
            {
                g_opacity = ReadOpacity(a_settings);
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<TrackerSurface>();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
            g_board.Clear();
            g_read = {};
            g_sent = {};
            g_readAt = {};
            if (g_shown && g_view) {
                g_shown = false;
                g_view->Hide();
            }
        }
    }
}
