#include "surfaces/journal/Tabs.h"

#include "core/GfxJson.h"
#include "core/MovieCalls.h"

// The system tab's settings page: the game's settings by category, changed and saved through the callbacks
// the game's movie calls.
//
// The game does not list its settings. The movie hands it a list of its own making, an entry for each setting
// with its name and its kind of control, and the game writes each setting's id and value into the entry at
// that setting's place (RequestGameplayOptions, RequestDisplayOptions; for RequestAudioOptions it adds
// entries of its own to the list). An entry the game gives no id is one it does not offer here, and the movie
// takes it out. So the list has to be the one this game expects, place for place. Lodestar's is that of the
// game's own movie for 1.6.1130 and later, which the installed replacement has too; on an older game, which
// may expect another list, the page stays the game's own Journal's.
// The list is Lodestar's own, kept in the movie: the movie's list is only made by its function for a press on
// a category, which also moves the movie's panels, so the movie is left as it is for the game's own Journal.
//
// A change goes to the game at once (OptionChange: the id, the value). Nothing is saved until the player
// leaves the categories: if one was opened the movie shows that it saves, waits a second and calls
// SaveSettings, and the game answers SettingsSaved. The page keeps to that, the second too. The movie saves
// nothing when the Journal closes from inside its settings, and neither does the page.
namespace Lodestar::Journal::Settings
{
    namespace
    {
        // Where the game's movie keeps the categories it offers (the names are the vanilla movie's, which the
        // installed replacements keep), and Lodestar's list in the movie: it goes when the movie does.
        constexpr const char* kMovieCategories = "_root.QuestJournalFader.Menu_mc.SystemFader.Page_mc.SettingsList.entryList";
        constexpr const char* kList = "_root.LodestarSettings";

        // What the game tells the movie once it has saved, and where the movie's own function for it is kept
        // while Lodestar's has its place (core/MovieCalls.h).
        constexpr const char* kSaved = "SettingsSaved";
        constexpr const char* kKept = "LodestarSettingsSaved";

        // The kinds of control, by the movie's numbers for them (an entry's "movieType").
        enum Kind : std::uint32_t
        {
            kSlider,  // a part of the whole, 0 to 1, moved a twentieth at a time
            kSteps,   // one of the entry's "options", by its place
            kCheck,   // 0 or 1
        };

        constexpr const char* kKindNames[] = { "slider", "steps", "check" };

        struct Setting
        {
            const char*                  text;  // a key the game translates
            Kind                         kind;
            std::span<const char* const> choices{};
        };

        constexpr const char* kDifficulty[] = { "$Very Easy", "$Easy", "$Normal", "$Hard", "$Very Hard", "$Legendary" };
        constexpr const char* kSaveOnPause[] = { "$5 Mins", "$10 Mins", "$15 Mins", "$30 Mins", "$45 Mins", "$60 Mins", "$Disabled" };

        // In the order the game writes to them.
        constexpr Setting kGameplay[] = {
            { "$Invert Y", kCheck },
            { "$Look Sensitivity", kSlider },
            { "$Vibration", kCheck },
            { "$360 Controller", kCheck },
            { "$SaveGameMissingCreationsCheck", kCheck },
            { "$Survival Mode", kCheck },
            { "$Difficulty", kSteps, kDifficulty },
            { "$Show Floating Markers", kCheck },
            { "$Save on Rest", kCheck },
            { "$Save on Wait", kCheck },
            { "$Save on Travel", kCheck },
            { "$Save on Pause", kSteps, kSaveOnPause },
            { "$Use Kinect Commands", kCheck },
        };

        constexpr Setting kDisplay[] = {
            { "$Brightness", kSlider },
            { "$HUD Opacity", kSlider },
            { "$Actor Fade", kSlider },
            { "$Item Fade", kSlider },
            { "$Object Fade", kSlider },
            { "$Grass Fade", kSlider },
            { "$Shadow Fade", kSlider },
            { "$Light Fade", kSlider },
            { "$Specularity Fade", kSlider },
            { "$Tree LOD Fade", kSlider },
            { "$Crosshair", kCheck },
            { "$Dialogue Subtitles", kCheck },
            { "$General Subtitles", kCheck },
            { "$DDOF Intensity", kSlider },
        };

        // The game adds the other volumes to the list, each with a name of its own; the movie makes every
        // entry a slider afterwards.
        constexpr Setting kAudio[] = {
            { "$Master", kSlider },
        };

        struct Category
        {
            const char*              text;     // as the movie names it
            const char*              request;  // the callback that has the game write to its list
            std::span<const Setting> settings;
            bool                     sliders = false;  // the game adds entries, and all are sliders
        };

        // In the movie's order: which callback a category is for goes by its place there.
        constexpr Category kCategories[] = {
            { "$Gameplay", "RequestGameplayOptions", kGameplay },
            { "$Display", "RequestDisplayOptions", kDisplay },
            { "$Audio", "RequestAudioOptions", kAudio, true },
        };

        // The page can be Lodestar's with this Journal's movie (Own).
        std::atomic_bool g_own{ false };

        // The category Lodestar's list in the movie is of, or -1.
        std::atomic<int> g_category{ -1 };

        // The game was asked to save for the page and has yet to say it has.
        std::atomic_bool g_saving{ false };

        std::string Dump(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // Game text for the page: a key ("$Invert Y") in the player's language, as the movie's text fields
        // have it, or without its "$" when the game has no translation for it.
        std::string Translated(std::string a_text)
        {
            std::string text;
            if (!a_text.starts_with('$')) {
                return a_text;
            }
            return SKSE::Translation::Translate(a_text, text) && !text.empty() && text != a_text ? text : a_text.substr(1);
        }

        void Sound(const char* a_sound)
        {
            const RE::GFxValue sound[]{ RE::GFxValue{ a_sound } };
            Menu().Call("PlaySound", sound);
        }

        // A yes or no of the game's, taken as the movie takes it: anything but false and 0 is yes.
        bool Truth(const RE::GFxValue& a_value)
        {
            return a_value.IsBool() ? a_value.GetBool() : a_value.IsNumber() && a_value.GetNumber() != 0.0;
        }

        // Lodestar's list in the movie, as the game and the page left it. False when there is none.
        bool Entries(RE::GFxValue& a_entries)
        {
            auto* movie = Movie();
            return movie && g_category >= 0 && movie->GetVariable(&a_entries, kList) && a_entries.IsArray();
        }

        // What the page gets for an entry of the list: its name, its kind of control ("slider", "steps",
        // "check"), its value as that control shows it (a slider 0 to 1, a choice by its place, 0 or 1), the
        // choices of a list of them, "disabled" for one the game marks so, and "default" when the game says
        // what it is reset to.
        Core::Json Row(const RE::GFxValue& a_entry)
        {
            RE::GFxValue text;
            RE::GFxValue kind;
            RE::GFxValue value;
            RE::GFxValue options;
            RE::GFxValue disabled;
            RE::GFxValue reset;
            a_entry.GetMember("text", &text);
            a_entry.GetMember("movieType", &kind);
            a_entry.GetMember("value", &value);
            a_entry.GetMember("options", &options);
            a_entry.GetMember("disabled", &disabled);
            a_entry.GetMember("defaultVal", &reset);

            const auto   name = Translated(text.IsString() ? text.GetString() : "");
            const auto   control = !kind.IsNumber() ? kCheck : kind.GetNumber() == 0.0 ? kSlider : kind.GetNumber() == 1.0 ? kSteps : kCheck;
            const double raw = value.IsNumber() ? value.GetNumber() : value.IsBool() && value.GetBool() ? 1.0 : 0.0;
            Core::Json   choices = Core::Json::array();
            if (control == kSteps && options.IsArray()) {
                for (std::uint32_t i = 0; i < options.GetArraySize(); ++i) {
                    RE::GFxValue choice;
                    options.GetElement(i, &choice);
                    choices.push_back(Translated(choice.IsString() ? choice.GetString() : ""));
                }
            }
            // The movie's controls keep to their range whatever the game gives them.
            const double last = choices.empty() ? 0.0 : static_cast<double>(choices.size() - 1);
            const double shown = control == kSlider ? std::clamp(raw, 0.0, 1.0) : control == kSteps ? std::clamp(std::floor(raw), 0.0, last) : raw != 0.0 ? 1.0 : 0.0;
            if (!(value.IsNumber() || value.IsBool()) || (control != kSlider && shown != raw)) {
                SKSE::log::warn("[journal] settings: '{}' has a value from the game that a {} does not take ({}): shown as {}", name, kKindNames[control],
                    value.IsNumber() ? std::format("{}", raw) : value.IsBool() ? "a yes or no" : "none", shown);
            }
            return { { "text", name },
                { "kind", kKindNames[control] },
                { "value", shown },
                { "choices", std::move(choices) },
                { "disabled", Truth(disabled) },
                { "default", !reset.IsUndefined() && !reset.IsNull() } };
        }

        // The page gets the list as it is now: { "list": { "category", "rows" } }, a row for each entry, in
        // the list's order. A row's place is what the page names a setting by.
        void Rows()
        {
            RE::GFxValue entries;
            if (!Entries(entries)) {
                return;
            }
            Core::Json rows = Core::Json::array();
            for (std::uint32_t i = 0; i < entries.GetArraySize(); ++i) {
                RE::GFxValue entry;
                entries.GetElement(i, &entry);
                rows.push_back(Row(entry));
            }
            SKSE::log::debug("[journal] settings: the page gets {} rows of category {}: {}", rows.size(), g_category.load(), Dump(rows));
            System::TellPage("settings", { { "list", { { "category", g_category.load() }, { "rows", std::move(rows) } } } });
        }

        // The page asked for what cannot be done: it gets the list as it is.
        void Refuse(std::string_view a_why)
        {
            SKSE::log::debug("[journal] settings: not done: {}", a_why);
            Rows();
        }

        // "open": the categories, in the movie's order: { "categories": [name] }. Own has seen that they are
        // the movie's.
        void Open()
        {
            Core::Json categories = Core::Json::array();
            for (const auto& category : kCategories) {
                categories.push_back(Translated(category.text));
            }
            SKSE::log::debug("[journal] settings: the page is up; the categories are {}", Dump(categories));
            System::TellPage("settings", { { "categories", std::move(categories) } });
        }

        // "list|<category>": the player opened a category. A list is made as the movie makes its own, the
        // game writes to it, and what the game gave no id is taken out, as in the movie; then the movie's
        // sound for it.
        void List(std::uint32_t a_category)
        {
            auto* movie = Movie();
            if (!movie || a_category >= std::size(kCategories)) {
                return;
            }
            const auto&  category = kCategories[a_category];
            RE::GFxValue entries;
            movie->CreateArray(&entries);
            for (const auto& setting : category.settings) {
                RE::GFxValue entry;
                movie->CreateObject(&entry);
                entry.SetMember("text", RE::GFxValue{ setting.text });
                entry.SetMember("movieType", RE::GFxValue{ static_cast<double>(setting.kind) });
                if (!setting.choices.empty()) {
                    RE::GFxValue options;
                    movie->CreateArray(&options);
                    for (const auto* choice : setting.choices) {
                        options.PushBack(RE::GFxValue{ choice });
                    }
                    entry.SetMember("options", options);
                }
                entries.PushBack(entry);
            }
            movie->SetVariable(kList, entries);
            g_category = static_cast<int>(a_category);

            const RE::GFxValue list[]{ entries };
            const bool         called = Menu().Call(category.request, list);

            // Everything the game wrote, for the log, before anything is taken out.
            Core::Json wrote = Core::Json::array();
            bool       taken = true;  // what was to be taken out, was
            for (std::uint32_t i = 0; taken && i < entries.GetArraySize();) {
                RE::GFxValue entry;
                RE::GFxValue id;
                entries.GetElement(i, &entry);
                wrote.push_back(Core::Plain(entry));
                if (entry.IsObject() && entry.GetMember("ID", &id) && !id.IsUndefined()) {
                    if (category.sliders) {
                        entry.SetMember("movieType", RE::GFxValue{ static_cast<double>(kSlider) });
                    }
                    ++i;
                } else {
                    taken = entries.RemoveElements(i, 1);
                }
            }
            const auto kept = entries.GetArraySize();
            SKSE::log::debug("[journal] settings: {}(a list of {}) {}: the game gave {} of {} entries an id; the entries: {}", category.request,
                category.settings.size(), called ? "called" : "could not be called", kept, wrote.size(), Dump(wrote));
            if (!called || !taken || kept == 0) {
                SKSE::log::warn("[journal] settings: {} did not leave a list of settings the page can show: the game's own Journal is shown", category.request);
                g_category = -1;
                System::ToGame("the game listed no settings when asked");
                return;
            }
            Sound("UIMenuOK");
            Rows();
        }

        // "set|<row>|<value>": the player changed a setting. The game is told as the movie's controls tell it
        // (OptionChange: the id, the value), with the movie's sound, and the entry keeps the value.
        void Set(std::uint32_t a_row, double a_value)
        {
            RE::GFxValue entries;
            RE::GFxValue entry;
            RE::GFxValue id;
            RE::GFxValue was;
            if (!Entries(entries) || a_row >= entries.GetArraySize() || !entries.GetElement(a_row, &entry) || !entry.IsObject() ||
                !entry.GetMember("ID", &id) || id.IsUndefined()) {
                Refuse("no such setting in the list");
                return;
            }
            const Core::Json row = Row(entry);
            const auto&      kind = row["kind"].get_ref<const std::string&>();
            const bool       fits = kind == kKindNames[kSlider] ? a_value >= 0.0 && a_value <= 1.0 :
                                    kind == kKindNames[kSteps]  ? a_value >= 0.0 && a_value < static_cast<double>(row["choices"].size()) && a_value == std::floor(a_value) :
                                                                  a_value == 0.0 || a_value == 1.0;
            if (row["disabled"].get<bool>() || !fits) {
                Refuse(row["disabled"].get<bool>() ? "the game marks the setting as not to be changed" : "not a value the setting takes");
                return;
            }
            entry.GetMember("value", &was);
            const RE::GFxValue change[]{ id, RE::GFxValue{ a_value } };
            const bool         called = Menu().Call("OptionChange", change);
            Sound("UIMenuPrevNext");
            entry.SetMember("value", RE::GFxValue{ a_value });
            SKSE::log::debug("[journal] settings: OptionChange({}, {}) {} for row {} '{}', a {} that was {}", id.IsNumber() ? std::format("{}", id.GetNumber()) : "?",
                a_value, called ? "called" : "could not be called", a_row, row["text"].get_ref<const std::string&>(), kind,
                was.IsNumber() ? std::format("{}", was.GetNumber()) : was.IsBool() ? std::string{ was.GetBool() ? "true" : "false" } : "?");
        }

        // "reset": the player said yes to the open category's defaults. As the movie does it: every entry
        // the game gave a default takes it, and the game is told of each (OptionChange), last entry first.
        void Reset()
        {
            RE::GFxValue entries;
            if (!Entries(entries)) {
                Refuse("no category is open");
                return;
            }
            Sound("UIMenuOK");
            std::uint32_t reset = 0;
            for (std::uint32_t i = entries.GetArraySize(); i-- > 0;) {
                RE::GFxValue entry;
                RE::GFxValue id;
                RE::GFxValue value;
                RE::GFxValue text;
                if (!entries.GetElement(i, &entry) || !entry.IsObject() || !entry.GetMember("defaultVal", &value) || value.IsUndefined() || value.IsNull() ||
                    !entry.GetMember("ID", &id)) {
                    continue;
                }
                entry.GetMember("text", &text);
                entry.SetMember("value", value);
                const RE::GFxValue change[]{ id, value };
                const bool         called = Menu().Call("OptionChange", change);
                ++reset;
                SKSE::log::debug("[journal] settings: reset: OptionChange({}, {}) {} for row {} '{}'", id.IsNumber() ? std::format("{}", id.GetNumber()) : "?",
                    value.IsNumber() ? std::format("{}", value.GetNumber()) : value.IsBool() ? std::string{ value.GetBool() ? "true" : "false" } : "?",
                    called ? "called" : "could not be called", i, text.IsString() ? text.GetString() : "");
            }
            SKSE::log::debug("[journal] settings: reset: the game gave {} of the {} entries of category {} a default", reset, entries.GetArraySize(),
                g_category.load());
            Rows();
        }

        // "save": the player left the categories after opening one, and the second the movie waits is over.
        // SaveSettings, as the movie calls it; the game answers SettingsSaved (Saved), and the page gets
        // { "saved" }.
        void Save()
        {
            g_saving = true;
            const bool called = Menu().Call("SaveSettings");
            SKSE::log::debug("[journal] settings: SaveSettings() {}{}", called ? "called" : "could not be called",
                called && g_saving ? "; the game has yet to say SettingsSaved" : "");
            if (!called) {
                g_saving = false;
                System::TellPage("settings", { { "saved", true } });
            }
        }

        // Stands in for the movie's function that answers SettingsSaved. The movie's own runs first. The
        // thread the game calls the movie on.
        class Saved : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kKept, a_params.retVal, a_params.args, a_params.argCount);
                }
                // The movie calls this function itself too, when its own categories are left with nothing to
                // save.
                const bool asked = g_saving.exchange(false);
                SKSE::log::debug("[journal] settings: {}", asked ? "the game calls SettingsSaved, in answer to the page's SaveSettings" :
                                                                   "the movie's answer to SettingsSaved ran, and not for the page");
                if (asked && Menu().Hidden()) {
                    SKSE::GetTaskInterface()->AddTask([] { System::TellPage("settings", { { "saved", true } }); });
                }
            }
        };

        RE::GPtr<Saved> g_saved;  // made at the first asking

        // Why the page cannot be Lodestar's with this movie and this game, or nothing when it can.
        std::string Missing(RE::GFxMovieView& a_movie)
        {
            const auto version = REL::Module::get().version();
            if (version < SKSE::RUNTIME_SSE_1_6_1130) {
                return std::format("this game ({}) writes its settings to a list other than the one Lodestar has, which is for 1.6.1130 and later", version.string("."));
            }
            RE::GFxValue categories;
            if (!a_movie.GetVariable(&categories, kMovieCategories) || !categories.IsArray() || categories.GetArraySize() != std::size(kCategories)) {
                return std::format("the movie's categories are not at {}, or not {} of them", kMovieCategories, std::size(kCategories));
            }
            for (std::uint32_t i = 0; i < std::size(kCategories); ++i) {
                RE::GFxValue category;
                RE::GFxValue text;
                if (!categories.GetElement(i, &category) || !category.IsObject() || !category.GetMember("text", &text) || !text.IsString() ||
                    std::string_view{ text.GetString() } != kCategories[i].text) {
                    return std::format("the movie's category {} is not {}", i, kCategories[i].text);
                }
            }
            if (!g_saved) {
                g_saved = RE::make_gptr<Saved>();
            }
            if (!Core::MovieCalls::Tap(a_movie, kSaved, kKept, *g_saved)) {
                return std::format("the movie has nothing that answers {} where Lodestar can listen", kSaved);
            }
            return {};
        }

        template <class T>
        std::optional<T> Number(std::string_view a_text)
        {
            T          number{};
            const auto read = std::from_chars(a_text.data(), a_text.data() + a_text.size(), number);
            return read.ec == std::errc{} && read.ptr == a_text.data() + a_text.size() ? std::optional{ number } : std::nullopt;
        }
    }

    // The engine's menu thread, with the menu just built: what was known of the last Journal is forgotten.
    void Built(RE::GFxMovieView&)
    {
        g_own = false;
        g_category = -1;
        g_saving = false;
    }

    // The movie offers the categories Lodestar has, in its order, the game is one whose list of settings
    // Lodestar has, and the game's word that it has saved can be listened to. The movie's parts load after
    // the menu is built, so a no is looked into again at the next asking; a yes stands for this Journal.
    bool Own()
    {
        auto* movie = Movie();
        if (!movie) {
            return false;
        }
        if (g_own) {
            return true;
        }
        const auto missing = Missing(*movie);
        if (!missing.empty()) {
            SKSE::log::debug("[journal] settings: the page is the game's own Journal's: {}", missing);
            return false;
        }
        SKSE::log::debug("[journal] settings: the page is Lodestar's: the movie has its three categories and answers {}", kSaved);
        g_own = true;
        return true;
    }

    // What the page's part sends, and what it gets ({ "settings": ... } of the tab's messages):
    //   "open"                the page has come up: { "categories": [name] }
    //   "list|<category>"     the player opened a category: { "list": { "category", "rows" } }, a row
    //                         { "text", "kind", "value", "choices", "disabled", "default" } for each setting
    //   "set|<row>|<value>"   the player changed a setting: nothing, or { "list" } again when it cannot be done
    //   "reset"               the open category's defaults (the player said yes): { "list" } again
    //   "save"                the player left the categories after opening one: { "saved" } once the game says so
    void OnPage(std::string_view a_message)
    {
        if (!Own()) {
            SKSE::log::warn("[journal] settings: the page asks {} of a Journal whose settings are not Lodestar's", a_message);
            System::ToGame("the settings page is not Lodestar's with this Journal");
            return;
        }
        const auto bar = a_message.find('|');
        const auto what = a_message.substr(0, bar);
        const auto rest = bar == std::string_view::npos ? std::string_view{} : a_message.substr(bar + 1);
        const auto next = rest.find('|');
        const auto row = Number<std::uint32_t>(rest.substr(0, next));
        const auto value = next == std::string_view::npos ? std::nullopt : Number<double>(rest.substr(next + 1));
        if (what == "open") {
            Open();
        } else if (what == "list" && row) {
            List(*row);
        } else if (what == "set" && row && value) {
            Set(*row, *value);
        } else if (what == "reset") {
            Reset();
        } else if (what == "save") {
            Save();
        } else {
            SKSE::log::debug("[journal] settings: the page asks {}, which is nothing the page's code knows", a_message);
        }
    }
}
