#include "surfaces/journal/Tabs.h"

#include "core/GfxJson.h"

// The system tab's help page, through the callbacks the game's movie calls.
//
// Topics. The game lists them into an array the movie hands it (PopulateHelpTopics), each with its text and the
// index the game knows it by, and the movie puts them in the order of their texts. Nothing but an array is
// needed, so the page's are listed into one of Lodestar's own: the movie's list stays empty, which is how the
// movie knows it has yet to ask, should the Journal go back to it.
//
// A topic's text. The game writes it into two text fields the movie hands it (RequestHelpText: the index, the
// title's field, the text's field). The movie then reads the text back from its field as plain text and, where
// it names a control in square brackets, asks the game for the button of that control
// (GetButtonFromUserEvent) and puts the button's picture there. Text fields are a movie's to have, and they
// make of the game's text what the player reads (markup, translations), so the game writes to the movie's own
// as it does for the movie, and the page gets what they hold then, with the buttons' names where the movie has
// their pictures.
namespace Lodestar::Journal::Help
{
    namespace
    {
        // The system tab's page in the game's movie (the names are the vanilla movie's, which the installed
        // replacements keep). It has the title's field as HelpTitleText and the text's as HelpText, a
        // component with the field itself as its textField.
        constexpr const char* kMoviePage = "_root.QuestJournalFader.Menu_mc.SystemFader.Page_mc";

        struct Topic
        {
            double      index;  // the game's
            std::string text;
        };

        // The topics as the page has them. Game thread. Every asking for the list replaces them, and the game
        // has the same ones for every Journal.
        std::vector<Topic> g_topics;

        std::string Dump(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // What a text field of the movie makes of a key ("$Help"): the player's language, or the key without
        // its "$" when the game has no translation for it. Any other text as it is.
        std::string Shown(const std::string& a_text)
        {
            if (!a_text.starts_with('$')) {
                return a_text;
            }
            std::string text;
            return SKSE::Translation::Translate(a_text, text) && !text.empty() && text != a_text ? text : a_text.substr(1);
        }

        // The movie's fields the game writes a topic to.
        struct Fields
        {
            RE::GFxValue title;  // the title's text field
            RE::GFxValue text;   // the text's component, which is what the movie hands the game
            RE::GFxValue field;  // and its text field
        };

        bool Find(Fields& a_fields)
        {
            auto*        movie = Movie();
            RE::GFxValue page;
            return movie && movie->GetVariable(&page, kMoviePage) && page.IsObject() && page.GetMember("HelpTitleText", &a_fields.title) &&
                   a_fields.title.IsDisplayObject() && page.GetMember("HelpText", &a_fields.text) && a_fields.text.IsDisplayObject() &&
                   a_fields.text.GetMember("textField", &a_fields.field) && a_fields.field.IsDisplayObject();
        }

        // The plain text a text field holds, with its lines ending as "\n".
        std::string Held(const RE::GFxValue& a_field)
        {
            RE::GFxValue text;
            if (!a_field.GetMember("text", &text) || !text.IsString()) {
                return {};
            }
            std::string held;
            for (const char* at = text.GetString(); *at; ++at) {
                if (*at != '\r') {
                    held += *at;
                } else if (at[1] != '\n') {
                    held += '\n';
                }
            }
            return held;
        }

        // The start of a text, for the log.
        std::string Start(std::string_view a_text)
        {
            auto end = (std::min)(a_text.size(), std::size_t{ 120 });
            while (end > 0 && end < a_text.size() && (static_cast<unsigned char>(a_text[end]) & 0xC0) == 0x80) {
                --end;  // not inside a character
            }
            std::string start{ a_text.substr(0, end) };
            std::ranges::replace(start, '\n', ' ');
            return start;
        }

        // Takes the game's answer to GetButtonFromUserEvent: the button's name.
        class Button : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                answered = true;
                name = a_params.argCount > 0 && a_params.args[0].IsString() ? a_params.args[0].GetString() : "";
            }

            bool        answered = false;
            std::string name;
        };

        RE::GPtr<Button> g_button;  // made at the first asking

        // The button the game has on a control a text names ("Sprint"), by the name the game gives it ("E",
        // "L-Shift", "360_A"): the movie asks the same way and shows the picture of that name. Empty when the
        // game knows of none.
        std::string ButtonOf(const std::string& a_control)
        {
            if (!g_button) {
                g_button = RE::make_gptr<Button>();
            }
            g_button->answered = false;
            g_button->name.clear();
            const RE::GFxValue control[]{ RE::GFxValue{ a_control.c_str() } };
            const bool         asked = Journal::Ask("GetButtonFromUserEvent", control, *g_button);
            SKSE::log::debug("[journal] help: GetButtonFromUserEvent({}) {}", a_control,
                !asked ? std::string{ "could not be asked" } :
                !g_button->answered ? std::string{ "is not answered" } :
                                      "is answered '" + g_button->name + "'");
            return g_button->name;
        }

        // A text as the page draws it: its lines that are not empty, each a list of pieces, a piece plain text
        // or { "key": the button's name } where the text names a control in square brackets. What is in
        // brackets and no control of the game's stays as it is, as in the movie. a_keys counts the buttons.
        Core::Json Lines(std::string_view a_text, std::size_t& a_keys)
        {
            Core::Json lines = Core::Json::array();
            while (!a_text.empty()) {
                const auto end = a_text.find('\n');
                auto       line = a_text.substr(0, end);
                a_text = end == a_text.npos ? std::string_view{} : a_text.substr(end + 1);
                if (line.find_first_not_of(" \t") == line.npos) {
                    continue;
                }
                Core::Json  pieces = Core::Json::array();
                std::string plain;
                for (;;) {
                    const auto open = line.find('[');
                    const auto close = open == line.npos ? line.npos : line.find(']', open);
                    if (close == line.npos) {
                        break;
                    }
                    plain += line.substr(0, open);
                    const auto button = close > open + 1 ? ButtonOf(std::string{ line.substr(open + 1, close - open - 1) }) : std::string{};
                    if (button.empty()) {
                        plain += line.substr(open, close - open + 1);
                    } else {
                        if (!plain.empty()) {
                            pieces.push_back(std::exchange(plain, {}));
                        }
                        pieces.push_back({ { "key", button } });
                        ++a_keys;
                    }
                    line.remove_prefix(close + 1);
                }
                plain += line;
                if (!plain.empty()) {
                    pieces.push_back(std::move(plain));
                }
                lines.push_back(std::move(pieces));
            }
            return lines;
        }

        // "open": the page has come up. The game lists the topics, and the page gets them in the movie's
        // order: { "topics": [{ "index", "text" }] }, "index" the game's, which is what the page names a topic
        // by.
        void List()
        {
            auto* movie = Movie();
            if (!movie) {
                return;
            }
            RE::GFxValue entries;
            movie->CreateArray(&entries);
            const RE::GFxValue list[]{ entries };
            SKSE::log::debug("[journal] help: PopulateHelpTopics(an array of Lodestar's own)");
            Menu().Call("PopulateHelpTopics", list);

            g_topics.clear();
            Core::Json first;
            const auto count = entries.GetArraySize();
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue entry;
                RE::GFxValue text;
                RE::GFxValue index;
                if (!entries.GetElement(i, &entry) || !entry.IsObject() || !entry.GetMember("text", &text) || !text.IsString() ||
                    !entry.GetMember("index", &index) || !index.IsNumber()) {
                    SKSE::log::warn("[journal] help: topic {} of {} came with no text or no index ({})", i, count, Dump(Core::Plain(entry)));
                    g_topics.clear();
                    break;
                }
                if (i == 0) {
                    first = Core::Plain(entry);
                }
                g_topics.push_back({ index.GetNumber(), text.GetString() });
            }
            if (g_topics.empty()) {
                SKSE::log::warn("[journal] help: the game listed no help topics Lodestar can show ({} came): the game's own Journal is shown", count);
                System::ToGame("the help topics could not be listed");
                return;
            }

            // The movie's order: by the texts as they came.
            std::ranges::stable_sort(g_topics, {}, &Topic::text);
            Core::Json topics = Core::Json::array();
            for (auto& topic : g_topics) {
                topic.text = Shown(topic.text);
                topics.push_back({ { "index", topic.index }, { "text", topic.text } });
            }
            SKSE::log::debug("[journal] help: the game listed {} topics, the first as it came {}; in the movie's order the first is '{}' (index {}), the last '{}' (index {})",
                count, Dump(first), g_topics.front().text, g_topics.front().index, g_topics.back().text, g_topics.back().index);
            System::TellPage("help", { { "topics", std::move(topics) } });
        }

        // "text|<index>": the text of that topic. The page gets { "text": { "index", "title", "lines" } }, the
        // lines as Lines makes them.
        void Text(double a_index)
        {
            const auto topic = std::ranges::find(g_topics, a_index, &Topic::index);
            if (topic == g_topics.end()) {
                SKSE::log::debug("[journal] help: not done: no topic with index {} is listed", a_index);
                return;
            }
            Fields fields;
            if (!Find(fields)) {
                SKSE::log::warn("[journal] help: the movie's help fields are not where Lodestar looks ({}.HelpTitleText, .HelpText.textField): the game's own Journal is shown",
                    kMoviePage);
                System::ToGame("the help text cannot be asked for");
                return;
            }
            // Emptied first: what they hold afterwards is what the game wrote now.
            fields.title.SetMember("text", RE::GFxValue{ "" });
            fields.field.SetMember("text", RE::GFxValue{ "" });
            const RE::GFxValue which[]{ RE::GFxValue{ a_index }, fields.title, fields.text };
            SKSE::log::debug("[journal] help: RequestHelpText({}, the movie's title field, the movie's text field) for '{}'", a_index, topic->text);
            Menu().Call("RequestHelpText", which);

            std::string       title = Shown(Held(fields.title));
            const std::string text = Held(fields.field);
            RE::GFxValue      html;
            fields.field.GetMember("html", &html);
            if (title.empty() && text.empty()) {
                SKSE::log::warn("[journal] help: the game wrote nothing to the movie's fields for topic {} '{}': the game's own Journal is shown", a_index,
                    topic->text);
                System::ToGame("the help text did not come");
                return;
            }
            if (text.empty()) {
                SKSE::log::warn("[journal] help: the game wrote a title and no text for topic {} '{}'", a_index, topic->text);
            }
            if (title.empty()) {
                title = topic->text;
            }
            std::size_t keys = 0;
            Core::Json  lines = Lines(text, keys);
            SKSE::log::debug("[journal] help: topic {} is titled '{}'; its text ({}) is {} long, {} lines with {} buttons named, and starts: {}", a_index, title,
                html.IsBool() ? html.GetBool() ? "written as markup" : "written as plain text" : "written in a way the field does not tell", text.size(),
                lines.size(), keys, Start(text));
            System::TellPage("help", { { "text", { { "index", a_index }, { "title", std::move(title) }, { "lines", std::move(lines) } } } });
        }
    }

    // Nothing is kept of a movie: its fields are looked for when they are needed.
    void Built(RE::GFxMovieView&) {}

    // The page needs the movie's two fields for the game to write a topic to.
    bool Own()
    {
        Fields     fields;
        const bool own = Find(fields);
        if (!own) {
            SKSE::log::debug("[journal] help: the movie has no {}.HelpTitleText and .HelpText.textField (yet): Help is the game's own Journal's", kMoviePage);
        }
        return own;
    }

    // What the page's part sends: "open" and "text|<index>".
    void OnPage(std::string_view a_message)
    {
        constexpr std::string_view kText = "text|";
        if (a_message == "open") {
            List();
        } else if (a_message.starts_with(kText)) {
            const auto   number = a_message.substr(kText.size());
            std::int32_t index = 0;
            const auto   read = std::from_chars(number.data(), number.data() + number.size(), index);
            if (read.ec == std::errc{} && read.ptr == number.data() + number.size()) {
                Text(index);
            }
        }
    }
}
