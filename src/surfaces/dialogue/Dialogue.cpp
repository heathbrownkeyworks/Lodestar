#include "surfaces/dialogue/Dialogue.h"

#include "core/MenuShell.h"
#include "core/MovieCalls.h"
#include "core/SceneDirector.h"
#include "core/Takeover.h"
#include "surfaces/mcm/Translate.h"

namespace Lodestar::Dialogue
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        // What the game tells the movie, by the names the game calls (core/MovieCalls.h).
        enum class Told : std::size_t
        {
            kSpeaker,
            kText,
            kNoText,
            kTopics,
            kList,
            kHide,
            kVoice,
        };

        struct Heard
        {
            const char* name;  // the game's
            const char* kept;  // where the movie's own function is kept while Lodestar's has its place
        };

        // In the order of Told.
        constexpr Heard kHeard[] = {
            { "SetSpeakerName", "LodestarSetSpeakerName" },
            { "ShowDialogueText", "LodestarShowDialogueText" },
            { "HideDialogueText", "LodestarHideDialogueText" },
            { "PopulateDialogueList", "LodestarPopulateDialogueList" },
            { "ShowDialogueList", "LodestarShowDialogueList" },
            { "StartHideMenu", "LodestarStartHideMenu" },
            { "NotifyVoiceReady", "LodestarNotifyVoiceReady" },
        };

        // What the game's Cancel key is to the movie.
        constexpr const char* kCancel = "Cancel";

        // How long after a line's voice is ready the movie takes the next answer (its ALLOW_PROGRESS_DELAY):
        // a topic picked, a line skipped. Until then a second press of the same key does nothing.
        constexpr auto kProgressDelay = std::chrono::milliseconds(750);

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ RE::DialogueMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "dialogue", g_shadow, g_client };

        // What the game has told the movie since the menu was built. Written where the game calls the movie,
        // read on the game thread and on the engine's input thread.
        struct Conversation
        {
            std::string   speaker;
            std::string   text;                            // the line being said, or empty
            Core::Json    topics = Core::Json::array();    // { "text", "isNew", "index" }: index is the game's
            std::int32_t  selected = -1;                   // the topic the game has selected, or -1
            std::uint32_t lists = 0;                       // counts the lists of topics the game has sent
            bool          list = false;                    // the topics are up for the player to pick from
            bool          exit = true;                     // the game shows a way out
            bool          closing = false;                 // the game is ending the conversation
            double        letterbox = 0.0;                 // active top/bottom bar height fraction (e.g. SceneDirector)
        };

        std::mutex        g_lock;
        Conversation      g_said;
        Clock::time_point g_allowAt = (Clock::time_point::max)();  // when the next answer is taken; under g_lock

        // The page has yet to hear of what the game told the movie.
        std::atomic_bool g_told{ false };

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // Scaleform's DialogueMenu translates "$KEY" tokens (e.g. NFF's "$FF_SaySubmenu",
        // "$FF_OutfitCreateMenu") through BSScaleformTranslator when setting topic labels,
        // speaker names, and dialogue lines.
        std::string Translated(std::string_view a_text)
        {
            return Mcm::TranslateText(a_text, [](std::string_view a_key) -> std::optional<std::string> {
                std::string result;
                if (SKSE::Translation::Translate(std::string{ a_key }, result) && !result.empty()) {
                    return result;
                }
                return std::nullopt;
            });
        }

        // With g_lock held.
        Core::Json Of(const Conversation& a_said)
        {
            Core::Json state{ { "speaker", a_said.speaker },
                { "text", a_said.text },
                { "topics", a_said.topics },
                { "selected", a_said.selected },
                { "lists", a_said.lists },
                { "list", a_said.list },
                { "exit", a_said.exit },
                { "closing", a_said.closing } };
            if (a_said.letterbox > 0.0) {
                state["letterbox"] = a_said.letterbox;
            }
            return state;
        }

        Core::Json Read()
        {
            const std::scoped_lock lock{ g_lock };
            return Of(g_said);
        }

        // Game thread.
        void Tell()
        {
            const auto state = Read();
            SKSE::log::debug("[dialogue] the game says: {}", Text(state));
            g_shell.Update(state);
        }

        // The game called the movie: the thread it calls it on.
        void Hear(Told a_what, const RE::GFxFunctionHandler::Params& a_params)
        {
            const auto string = [&](std::uint32_t a_at) {
                return a_at < a_params.argCount && a_params.args[a_at].IsString() ? std::string{ a_params.args[a_at].GetString() } :
                                                                                   std::string{};
            };
            const auto number = [&](std::uint32_t a_at) {
                return a_at < a_params.argCount && a_params.args[a_at].IsNumber() ? static_cast<std::int32_t>(a_params.args[a_at].GetNumber()) : -1;
            };
            const auto flag = [&](std::uint32_t a_at) {
                return a_at < a_params.argCount && a_params.args[a_at].IsBool() && a_params.args[a_at].GetBool();
            };

            bool changed = false;
            {
                const std::scoped_lock lock{ g_lock };
                const auto             before = Of(g_said);
                switch (a_what) {
                case Told::kSpeaker:
                    g_said.speaker = Translated(string(0));
                    break;
                case Told::kText:
                    g_said.text = Translated(string(0));
                    break;
                case Told::kNoText:
                    g_said.text.clear();
                    g_allowAt = (Clock::time_point::min)();
                    break;
                case Told::kTopics:
                    {
                        // Three values a topic (its text, has it never been said, the game's number for it),
                        // then the number of the topic to select, or -1.
                        auto topics = Core::Json::array();
                        for (std::uint32_t i = 0; i + 3 < a_params.argCount; i += 3) {
                            topics.push_back({ { "text", Translated(string(i)) }, { "isNew", flag(i + 1) }, { "index", number(i + 2) } });
                        }
                        const auto selected = a_params.argCount ? number(a_params.argCount - 1) : -1;
                        if (topics != g_said.topics || selected != g_said.selected) {
                            g_said.topics = std::move(topics);
                            g_said.selected = selected;
                            ++g_said.lists;
                        }
                    }
                    break;
                case Told::kList:
                    // (is the list new, is the way out hidden)
                    g_said.list = !g_said.topics.empty();
                    g_said.exit = !flag(1);
                    if (g_said.list) {
                        g_allowAt = (Clock::time_point::min)();
                    }
                    break;
                case Told::kHide:
                    g_said.closing = true;
                    break;
                case Told::kVoice:
                    g_allowAt = Clock::now() + kProgressDelay;
                    break;
                }
                changed = Of(g_said) != before;
            }
            if (a_what == Told::kVoice) {
                SKSE::log::debug("[dialogue] the game says the voice is ready");
            }
            // One word to the page for all the game says in a frame.
            if (changed && !g_told.exchange(true)) {
                SKSE::GetTaskInterface()->AddTask([] {
                    g_told = false;
                    Tell();
                });
            }
        }

        // Stands in for the function of the movie that answers one of the game's calls. The movie's own runs
        // first.
        class Tap : public RE::GFxFunctionHandler
        {
        public:
            explicit Tap(Told a_what) :
                _what(a_what)
            {}

            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(kHeard[std::to_underlying(_what)].kept, a_params.retVal, a_params.args, a_params.argCount);
                }
                Hear(_what, a_params);
            }

        private:
            Told _what;
        };

        std::array<RE::GPtr<RE::GFxFunctionHandler>, std::size(kHeard)> g_taps;  // made at the first menu built

        // Puts Lodestar's functions where the movie's answer the game, all of them or none. False when the
        // movie answers the game some other way: the page would never hear what is said.
        bool Listen(RE::GFxMovieView& a_view)
        {
            Core::MovieCalls::Answer answer;
            for (const auto& heard : kHeard) {
                if (!Core::MovieCalls::Find(a_view, heard.name, answer)) {
                    SKSE::log::warn("[dialogue] the movie has nothing that answers {} where Lodestar can listen: the game's own menu is shown",
                        heard.name);
                    return false;
                }
            }
            for (std::size_t i = 0; i < std::size(kHeard); ++i) {
                if (!g_taps[i]) {
                    g_taps[i] = RE::make_gptr<Tap>(static_cast<Told>(i));
                }
                if (!Core::MovieCalls::Tap(a_view, kHeard[i].name, kHeard[i].kept, *g_taps[i])) {
                    SKSE::log::warn("[dialogue] the movie's answer to {} could not be listened to: the game's own menu is shown", kHeard[i].name);
                    return false;
                }
            }
            return true;
        }

        // The engine's menu thread, with the menu just built: nothing has been said yet.
        bool Wants(RE::IMenu& a_built)
        {
            const double letterbox = Core::SceneDirector::LetterboxFraction();
            {
                const std::scoped_lock lock{ g_lock };
                g_said = {};
                g_said.letterbox = letterbox;
                g_allowAt = (Clock::time_point::max)();
            }
            return g_shell.Ready() && a_built.uiMovie && Listen(*a_built.uiMovie);
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        Core::Json Client::State()
        {
            const double letterbox = Core::SceneDirector::LetterboxFraction();
            Core::Json   state;
            {
                const std::scoped_lock lock{ g_lock };
                g_said.letterbox = letterbox;
                state = Of(g_said);
            }
            SKSE::log::debug("[dialogue] shown: {}", Text(state));
            return state;
        }

        // The player's cancel, as the game passes its Cancel key to the movie: the movie skips a greeting, or
        // fades out and tells the game to close the menu, and tells it again when it has faded.
        void Cancel()
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu(RE::DialogueMenu::MENU_NAME) : nullptr;
            if (!menu || !menu->uiMovie || !Core::MovieCalls::Invoke(*menu->uiMovie, kCancel)) {
                g_shadow.Call("CloseMenu");
            }
        }

        // "pick|<the game's number for a topic>": TopicClicked, as the movie calls it. "skip": SkipText, the
        // line being said is cut short. "cancel": the player wants out.
        void Client::OnPage(std::string_view a_message)
        {
            if (a_message == "cancel") {
                Cancel();
                return;
            }
            constexpr std::string_view kPick = "pick|";
            const bool                 skip = a_message == "skip";
            std::int32_t               topic = -1;
            if (!skip && (!a_message.starts_with(kPick) ||
                             std::from_chars(a_message.data() + kPick.size(), a_message.data() + a_message.size(), topic).ec != std::errc{})) {
                return;
            }
            {
                const std::scoped_lock lock{ g_lock };
                // A line is skipped while the topics are down, a topic picked while they are up.
                if (g_said.closing || skip == g_said.list ||
                    (!skip && std::ranges::none_of(g_said.topics, [&](const Core::Json& a_topic) { return a_topic["index"] == topic; }))) {
                    return;
                }
                if (Clock::now() < g_allowAt) {
                    SKSE::log::debug("[dialogue] not yet: the movie takes no answer until the voice has been ready a moment");
                    return;
                }
                if (skip) {
                    g_allowAt = Clock::now() + kProgressDelay;
                } else {
                    g_allowAt = (Clock::time_point::max)();
                    g_said.list = false;
                }
            }
            if (skip) {
                g_shadow.Call("SkipText");
            } else {
                const RE::GFxValue picked[]{ RE::GFxValue{ static_cast<double>(topic) } };
                g_shadow.Call("TopicClicked", picked);
                Tell();
            }
        }

        // The page lost the keyboard (a load screen): CloseMenu, as the movie calls it.
        void Client::Close()
        {
            g_shadow.Call("CloseMenu");
        }

        class DialogueSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "dialogue"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Dialogue" } }; }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[dialogue] not on VR: its menus are laid out differently and are not covered yet");
                    return false;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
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
        return std::make_unique<DialogueSurface>();
    }
}
