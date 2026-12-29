#include "surfaces/journal/Tabs.h"

// The Journal's stats tab. The game hands its movie every stat at once, in answer to updateStats; the tab asks
// the same way and sends the page the answer, with what the Journal's bottom bar shows of the player.
namespace Lodestar::Journal::Stats
{
    namespace
    {
        // The categories, by the numbers the game files each stat under. The movie has them as these keys,
        // for the game to translate.
        constexpr const char* kCategories[] = { "$GENERAL", "$QUEST", "$COMBAT", "$MAGIC", "$CRAFTING", "$CRIME" };

        // The game's answer to the last asking. Game thread only.
        struct Answered
        {
            Core::Json    categories;   // for each of kCategories: { "text", "stats": [{ "text", "value" }] }
            Core::Json    first;        // the first stat as it came, for the log
            std::uint32_t calls = 0;    // the times the game answered
            std::uint32_t values = 0;   // the values it answered with
            std::uint32_t skipped = 0;  // the stats with no name or a category the movie does not have
        };

        Answered g_answered;

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // What the movie's text fields make of a key ("$Locations Discovered"): the player's language, or the
        // key without its "$" when the game has no translation for it.
        std::string Translated(const std::string& a_key)
        {
            std::string text;
            return SKSE::Translation::Translate(a_key, text) && !text.empty() && text != a_key ? text : a_key.substr(1);
        }

        Core::Json Plain(const RE::GFxValue& a_value)
        {
            if (a_value.IsString()) {
                return a_value.GetString();
            }
            if (a_value.IsNumber()) {
                return a_value.GetNumber();
            }
            if (a_value.IsBool()) {
                return a_value.GetBool();
            }
            return nullptr;
        }

        // What the movie's PopulateStatsList takes: four values a stat. Its name, which the movie puts "$"
        // before to have it translated, its value, which the movie shows as it comes, the number of its
        // category, and a fourth the movie does not read.
        class Answer : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                ++g_answered.calls;
                g_answered.values += a_params.argCount;
                for (std::uint32_t i = 0; i + 3 < a_params.argCount; i += 4) {
                    const auto& name = a_params.args[i];
                    const auto& value = a_params.args[i + 1];
                    const auto& category = a_params.args[i + 2];
                    if (g_answered.first.is_null()) {
                        g_answered.first = { Plain(name), Plain(value), Plain(category), Plain(a_params.args[i + 3]) };
                    }
                    if (!name.IsString() || !category.IsNumber() || category.GetNumber() < 0.0 ||
                        category.GetNumber() >= static_cast<double>(std::size(kCategories))) {
                        ++g_answered.skipped;
                        continue;
                    }
                    g_answered.categories[static_cast<std::size_t>(category.GetNumber())]["stats"].push_back(
                        { { "text", Translated(std::string{ "$" } + name.GetString()) }, { "value", Plain(value) } });
                }
            }
        };

        RE::GPtr<RE::GFxFunctionHandler> g_answer;  // made at the first asking

        // Asks the game as the movie does with GameDelegate.call("updateStats", [], this, "PopulateStatsList").
        // False when the game did not answer.
        bool Ask()
        {
            if (!g_answer) {
                g_answer = RE::make_gptr<Answer>();
            }
            g_answered = {};
            g_answered.categories = Core::Json::array();
            for (const char* category : kCategories) {
                g_answered.categories.push_back({ { "text", Translated(category) }, { "stats", Core::Json::array() } });
            }
            SKSE::log::debug("[journal] stats: asking the game (updateStats)");
            Journal::Ask("updateStats", {}, *g_answer);
            return g_answered.calls > 0;
        }

        // What the game's Journal shows under every tab: the date, the level and how far the next one is, read
        // as the Tab menu's page has them (surfaces/hub/Hub.cpp). And the player's name.
        Core::Json Player()
        {
            Core::Json player = Core::Json::object();
            auto*      pc = RE::PlayerCharacter::GetSingleton();
            if (!pc) {
                return player;
            }
            const char* name = pc->GetName();
            player["name"] = name ? name : "";
            player["level"] = pc->GetLevel();
            if (const auto* skills = pc->GetInfoRuntimeData().skills; skills && skills->data && skills->data->levelThreshold > 0.0f) {
                player["progress"] = std::clamp(skills->data->xp / skills->data->levelThreshold, 0.0f, 1.0f);
            }
            if (const auto* calendar = RE::Calendar::GetSingleton()) {
                char date[160]{};
                calendar->GetTimeDateString(date, static_cast<std::uint32_t>(std::size(date)), true);
                player["date"] = date;
            }
            return player;
        }
    }

    // Nothing is kept from one Journal to the next: the stats are asked for each time the tab comes up.
    void Built(RE::GFxMovieView&) {}

    // "list": the tab has come up. The page gets { "categories", "player" }. When the game gives no stats
    // this way, the Journal is the game's own from here on.
    void OnPage(std::string_view a_message)
    {
        if (a_message != "list" || !Movie()) {
            return;
        }
        if (!Ask()) {
            SKSE::log::warn("[journal] stats: the game did not answer updateStats: the game's own Journal is shown");
            Shell().GiveBack();
            return;
        }
        std::string counts;
        for (std::size_t i = 0; i < std::size(kCategories); ++i) {
            counts += std::format("{}{} {}", i ? ", " : "", kCategories[i] + 1, g_answered.categories[i]["stats"].size());
        }
        Core::Json player = Player();
        SKSE::log::debug("[journal] stats: the game answered {} time(s) with {} values: {}; {} not taken; the first stat came as {}; player {}",
            g_answered.calls, g_answered.values, counts, g_answered.skipped, Text(g_answered.first), Text(player));
        Tell("stats", { { "categories", std::move(g_answered.categories) }, { "player", std::move(player) } });
    }
}
