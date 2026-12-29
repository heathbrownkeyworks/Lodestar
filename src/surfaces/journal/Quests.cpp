#include "surfaces/journal/Tabs.h"

#include "core/GfxJson.h"
#include "surfaces/map/Glow.h"

// The Journal's quests tab. The game lists the quests into the entryList of a list the movie hands it
// (RequestQuestsData), and keeps that list: the objectives it gives later (RequestObjectivesData) are those of
// the list's selected entry, written into that entry. So the tab hands the game a list of its own, kept in
// the movie, selects in it what the page selects, and reads what the game writes there.
namespace Lodestar::Journal::Quests
{
    namespace
    {
        // The tab's list in the Journal's movie: it goes when the movie does.
        constexpr const char* kList = "_root.LodestarQuests";

        // The quest selected on the page, as the game knows a quest: its form ID (0 for the Miscellaneous
        // entry) and which instance of it. kNone until the page has selected one.
        constexpr double    kNone = -1.0;
        std::atomic<double> g_id{ kNone };
        std::atomic<double> g_instance{ 0.0 };

        // The game allows "show on map" (it says so with the quests).
        std::atomic_bool g_showOnMap{ false };

        // The game's answer to the call being made (Ask): its numbers and yes-or-nos, null until it answers.
        // Game thread.
        Core::Json g_answer;

        class AnswerHandler : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                g_answer = Core::Json::array();
                for (std::uint32_t i = 0; i < a_params.argCount; ++i) {
                    const RE::GFxValue& value = a_params.args[i];
                    if (value.IsNumber()) {
                        g_answer.push_back(value.GetNumber());
                    } else if (value.IsBool()) {
                        g_answer.push_back(value.GetBool());
                    } else {
                        g_answer.push_back(nullptr);
                    }
                }
            }
        };

        // Calls one of the game's callbacks that answers. Null when nothing was asked or the game did not
        // answer.
        Core::Json Ask(const char* a_callback, std::span<const RE::GFxValue> a_arguments)
        {
            static const RE::GPtr<AnswerHandler> handler = RE::make_gptr<AnswerHandler>();
            g_answer = nullptr;
            Journal::Ask(a_callback, a_arguments, *handler);
            return std::exchange(g_answer, nullptr);
        }

        double Number(const RE::GFxValue& a_entry, const char* a_name, double a_else)
        {
            RE::GFxValue value;
            return a_entry.GetMember(a_name, &value) && value.IsNumber() ? value.GetNumber() : a_else;
        }

        // A yes or no of the game's, taken as the movie takes it: anything but false and 0 is yes.
        bool Truth(const RE::GFxValue& a_entry, const char* a_name)
        {
            RE::GFxValue value;
            a_entry.GetMember(a_name, &value);
            return value.IsBool() ? value.GetBool() : value.IsNumber() && value.GetNumber() != 0.0;
        }

        bool Truth(const Core::Json& a_answer)
        {
            return a_answer.is_boolean() ? a_answer.get<bool>() : a_answer.is_number() && a_answer.get<double>() != 0.0;
        }

        std::string Dump(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // The tab's list in the movie and its entry a_index, as the game listed them last. False when there
        // is none.
        bool Entry(std::uint32_t a_index, RE::GFxValue& a_list, RE::GFxValue& a_entry)
        {
            auto*        movie = Movie();
            RE::GFxValue entries;
            return movie && movie->GetVariable(&a_list, kList) && a_list.IsObject() && a_list.GetMember("entryList", &entries) &&
                   entries.IsArray() && entries.GetElement(a_index, &a_entry) && a_entry.IsObject();
        }

        // Has the game list the quests, as the movie does when its quests page comes up, and tells the page:
        //   quests     in the game's order, each with what the game says of it: text, formID, instance, active
        //              (tracked), completed, type (the game's number for the kind of quest), and "index", its
        //              place here, which is what the page names a quest by. Last, when the game says there
        //              are miscellaneous objectives, the Miscellaneous entry the movie makes for them: formID
        //              0, "misc" true, active when those objectives are shown.
        //   at         the place of the quest to select: the one selected before, or else the one the game
        //              kept from the last time the Journal was open; -1 when it is not listed
        //   showOnMap  the game allows "show on map"
        // The Journal goes back to the game's own movie when the game does not answer as expected.
        void List()
        {
            auto* movie = Movie();
            if (!movie) {
                return;
            }
            RE::GFxValue list;
            RE::GFxValue entries;
            movie->CreateObject(&list);
            movie->CreateArray(&entries);
            list.SetMember("entryList", entries);

            // The game answers (the quest it kept: form ID, instance; there are miscellaneous objectives; they
            // are shown; show on map is allowed).
            const RE::GFxValue arguments[]{ list };
            const Core::Json   answer = Ask("RequestQuestsData", arguments);
            if (!answer.is_array() || answer.size() < 5 || !list.GetMember("entryList", &entries) || !entries.IsArray()) {
                SKSE::log::warn("[journal] quests: RequestQuestsData was not answered as expected ({}): the game's own Journal is shown",
                    Dump(answer));
                Shell().GiveBack();
                return;
            }
            if (Truth(answer[2])) {
                RE::GFxValue misc;
                movie->CreateObject(&misc);
                misc.SetMember("text", RE::GFxValue{ "$MISCELLANEOUS" });
                misc.SetMember("formID", RE::GFxValue{ 0.0 });
                misc.SetMember("instance", RE::GFxValue{ 0.0 });
                misc.SetMember("active", RE::GFxValue{ Truth(answer[3]) });
                misc.SetMember("completed", RE::GFxValue{ false });
                misc.SetMember("type", RE::GFxValue{ 0.0 });
                entries.PushBack(misc);
            }
            movie->SetVariable(kList, list);
            g_showOnMap = Truth(answer[4]);

            // The quest to select.
            const double id = g_id != kNone ? g_id.load() : answer[0].is_number() ? answer[0].get<double>() : kNone;
            const double instance = g_id != kNone ? g_instance.load() : answer[1].is_number() ? answer[1].get<double>() : 0.0;

            Core::Json          quests = Core::Json::array();
            int                 at = -1;
            std::size_t         completed = 0;
            const std::uint32_t count = entries.GetArraySize();
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue entry;
                if (!entries.GetElement(i, &entry) || !entry.IsObject()) {
                    continue;
                }
                Core::Json quest = Core::Plain(entry);
                quest["index"] = i;
                if (Number(entry, "formID", kNone) == 0.0) {
                    std::string name;
                    quest["text"] = SKSE::Translation::Translate("$MISCELLANEOUS", name) && !name.empty() ? name : "Miscellaneous";
                    quest["misc"] = true;
                }
                if (Number(entry, "formID", kNone) == id && Number(entry, "instance", 0.0) == instance) {
                    at = static_cast<int>(i);
                }
                completed += Truth(entry, "completed") ? 1 : 0;
                quests.push_back(std::move(quest));
            }
            // Whether the game kept the tab's list is only for the log: it is what the objectives depend on.
            const auto journal = RE::UI::GetSingleton()->GetMenu<RE::JournalMenu>();
            SKSE::log::debug("[journal] quests: {} listed, {} of them completed; the game answered {} and keeps {}; to select: {} (form {:X}, instance {}); first: {}",
                quests.size(), completed, Dump(answer),
                journal && journal->GetRuntimeData().questsTab.titleList == list ? "the tab's list" : "another list",
                at, static_cast<std::uint32_t>((std::max)(id, 0.0)), instance, quests.empty() ? "none" : Dump(quests.front()));
            Tell("quests", { { "quests", std::move(quests) }, { "at", at }, { "showOnMap", g_showOnMap.load() } });
        }

        // The page's selection is on quest a_index. The game is told as the movie's list would tell it, and
        // asked for the quest's objectives the first time, as the movie asks. The page gets:
        //   of           the quest's place
        //   description  the quest's text
        //   objectives   each with what the game says of it: text, active, completed, failed (under the
        //                Miscellaneous entry each is a quest of its own, with a formID and an instance, and
        //                active is "tracked"), "index", its place here, which is what the page names it by,
        //                and "target": it can be shown on the map
        void Select(std::uint32_t a_index)
        {
            RE::GFxValue list;
            RE::GFxValue entry;
            RE::GFxValue objectives;
            RE::GFxValue description;
            if (!Entry(a_index, list, entry)) {
                return;
            }
            g_id = Number(entry, "formID", 0.0);
            g_instance = Number(entry, "instance", 0.0);
            // The game reads the selection from the list it was handed: as an entry, or else as a place.
            list.SetMember("selectedEntry", entry);
            list.SetMember("selectedIndex", RE::GFxValue{ static_cast<double>(a_index) });

            bool asked = false;
            if (!entry.GetMember("objectives", &objectives) || !objectives.IsArray()) {
                asked = true;
                Menu().Call("RequestObjectivesData");
                if (!entry.GetMember("objectives", &objectives) || !objectives.IsArray()) {
                    SKSE::log::warn("[journal] quests: the game gave quest {} no objectives when asked: none are shown", a_index);
                }
            }

            Core::Json          rows = Core::Json::array();
            const std::uint32_t count = objectives.IsArray() ? objectives.GetArraySize() : 0;
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue objective;
                RE::GFxValue target;
                if (!objectives.GetElement(i, &objective) || !objective.IsObject()) {
                    continue;
                }
                Core::Json row = Core::Plain(objective);
                row["index"] = i;
                row["target"] = objective.GetMember("questTargetID", &target) && !target.IsUndefined();
                rows.push_back(std::move(row));
            }
            entry.GetMember("description", &description);
            SKSE::log::debug("[journal] quests: selected {} (form {:X}, instance {}){}: {} objectives {}", a_index,
                static_cast<std::uint32_t>(g_id.load()), g_instance.load(), asked ? ", the game was asked for its objectives" : "",
                rows.size(), Dump(rows));
            Tell("quests", { { "of", a_index },
                               { "description", description.IsString() ? description.GetString() : "" },
                               { "objectives", std::move(rows) } });
        }

        // Asks the game to track a quest or to stop (a_quest: its form ID and instance), and plays the game's
        // sound for its answer, as the movie does. Null when the game does not say what the quest is now.
        std::optional<bool> Track(std::span<const RE::GFxValue> a_quest)
        {
            const Core::Json answer = Ask("ToggleQuestActiveStatus", a_quest);
            if (!answer.is_array() || answer.empty() || answer[0].is_null()) {
                SKSE::log::warn("[journal] quests: ToggleQuestActiveStatus was not answered as expected ({}): nothing changes", Dump(answer));
                return std::nullopt;
            }
            const bool         active = Truth(answer[0]);
            const RE::GFxValue sound[]{ RE::GFxValue{ active ? "UIQuestActive" : "UIQuestInactive" } };
            Menu().Call("PlaySound", sound);
            return active;
        }

        // Accept on quest a_index, as the movie takes it: a quest that is not completed is tracked or no
        // longer, and the Miscellaneous entry shows its objectives during play or hides them. The page gets
        // { "quest": { "index", "active" } }.
        void Toggle(std::uint32_t a_index)
        {
            RE::GFxValue list;
            RE::GFxValue entry;
            RE::GFxValue quest[2];
            if (!Entry(a_index, list, entry) || Truth(entry, "completed")) {
                return;
            }
            entry.GetMember("formID", &quest[0]);
            entry.GetMember("instance", &quest[1]);
            bool active = !Truth(entry, "active");
            if (quest[0].IsNumber() && quest[0].GetNumber() == 0.0) {
                const RE::GFxValue shown[]{ RE::GFxValue{ active } };
                Menu().Call("ToggleShowMiscObjectives", shown);
            } else if (const auto now = Track(quest)) {
                active = *now;
            } else {
                return;
            }
            entry.SetMember("active", RE::GFxValue{ active });
            SKSE::log::debug("[journal] quests: quest {} (form {:X}) is now {}", a_index,
                static_cast<std::uint32_t>(Number(entry, "formID", 0.0)), active ? "active" : "inactive");
            Tell("quests", { { "quest", { { "index", a_index }, { "active", active } } } });
        }

        // Accept on an objective under the Miscellaneous entry: its quest is tracked or no longer. The game's
        // answer goes to every objective of that quest, as in the movie, and the page gets the objectives
        // again.
        void ToggleObjective(std::uint32_t a_index, std::uint32_t a_objective)
        {
            RE::GFxValue list;
            RE::GFxValue entry;
            RE::GFxValue objectives;
            RE::GFxValue objective;
            RE::GFxValue quest[2];
            if (!Entry(a_index, list, entry) || Number(entry, "formID", kNone) != 0.0 || !entry.GetMember("objectives", &objectives) ||
                !objectives.IsArray() || !objectives.GetElement(a_objective, &objective) || !objective.IsObject()) {
                return;
            }
            objective.GetMember("formID", &quest[0]);
            objective.GetMember("instance", &quest[1]);
            const auto active = Track(quest);
            if (!active) {
                return;
            }
            const double        id = Number(objective, "formID", kNone);
            const double        instance = Number(objective, "instance", 0.0);
            const std::uint32_t count = objectives.GetArraySize();
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue other;
                if (objectives.GetElement(i, &other) && other.IsObject() && Number(other, "formID", kNone) == id &&
                    Number(other, "instance", 0.0) == instance) {
                    other.SetMember("active", RE::GFxValue{ *active });
                }
            }
            SKSE::log::debug("[journal] quests: miscellaneous objective {} (form {:X}) is now {}", a_objective,
                static_cast<std::uint32_t>((std::max)(id, 0.0)), *active ? "active" : "inactive");
            Select(a_index);
        }

        // "Show on map", as the movie does it: the target is objective a_objective's, or else the first
        // objective's; the Journal closes on the quests tab and the selected quest, and the game opens the
        // map on the target.
        void ShowOnMap(std::uint32_t a_index, int a_objective)
        {
            RE::GFxValue list;
            RE::GFxValue entry;
            RE::GFxValue objectives;
            RE::GFxValue target;
            if (!g_showOnMap || !Entry(a_index, list, entry) || !entry.GetMember("objectives", &objectives) || !objectives.IsArray()) {
                return;
            }
            const auto targetOf = [&](std::uint32_t a_at) {
                RE::GFxValue objective;
                return objectives.GetElement(a_at, &objective) && objective.IsObject() && objective.GetMember("questTargetID", &target) &&
                       !target.IsUndefined();
            };
            if (!(a_objective >= 0 && targetOf(static_cast<std::uint32_t>(a_objective))) && !targetOf(0)) {
                SKSE::log::debug("[journal] quests: quest {} has no target to show on the map", a_index);
                return;
            }
            SKSE::log::debug("[journal] quests: show on map, quest {}, objective {}: the Journal closes", a_index, a_objective);
            RE::GFxValue close[3];
            close[0] = 0.0;  // the quests tab
            Selected(close[1], close[2]);
            Menu().Call("CloseMenu", close);
            const RE::GFxValue shown[]{ target };
            Map::Glow::MarkTarget();  // the target glows on the map
            Menu().Call("ShowTargetOnMap", shown);
        }
    }

    void Built(RE::GFxMovieView&)
    {
        g_id = kNone;
        g_instance = 0.0;
        g_showOnMap = false;
    }

    // The page's part sends "open" when the tab comes up, "select|<quest>" when its selection moves,
    // "toggle|<quest>" for accept on a quest, "objective|<quest>|<objective>" for accept on an objective and
    // "map|<quest>|<objective, or -1 for none selected>" for show on map. A quest is named by its "index", an
    // objective by its place among the quest's.
    void OnPage(std::string_view a_message)
    {
        // The numbers after the message's name.
        std::array<int, 2> numbers{ 0, 0 };
        std::size_t        count = 0;
        const auto         bar = a_message.find('|');
        const auto         name = a_message.substr(0, bar);
        auto               rest = bar == a_message.npos ? std::string_view{} : a_message.substr(bar + 1);
        while (!rest.empty() && count < numbers.size()) {
            const auto next = rest.find('|');
            const auto part = rest.substr(0, next);
            if (std::from_chars(part.data(), part.data() + part.size(), numbers[count]).ec != std::errc{}) {
                return;
            }
            ++count;
            rest = next == rest.npos ? std::string_view{} : rest.substr(next + 1);
        }
        const auto quest = static_cast<std::uint32_t>(numbers[0]);

        if (name == "open") {
            List();
        } else if (count == 0 || numbers[0] < 0) {
            return;
        } else if (name == "select") {
            Select(quest);
        } else if (name == "toggle") {
            Toggle(quest);
        } else if (name == "objective" && count == 2 && numbers[1] >= 0) {
            ToggleObjective(quest, static_cast<std::uint32_t>(numbers[1]));
        } else if (name == "map" && count == 2) {
            ShowOnMap(quest, numbers[1]);
        }
    }

    void Selected(RE::GFxValue& a_id, RE::GFxValue& a_instance)
    {
        if (g_id != kNone) {
            a_id = g_id.load();
            a_instance = g_instance.load();
        }
    }
}
