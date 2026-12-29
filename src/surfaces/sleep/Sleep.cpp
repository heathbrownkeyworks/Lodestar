#include "surfaces/sleep/Sleep.h"

#include "core/MenuShell.h"
#include "core/Takeover.h"

namespace Lodestar::Sleep
{
    namespace
    {
        // Marks a movie whose functions Lodestar stands in for already.
        constexpr const char* kPrepared = "LodestarSleep";

        // Where the movie's own functions are kept while Lodestar's have their names.
        constexpr const char* kKeptTime = "LodestarSetCurrentTime";
        constexpr const char* kKeptSleeping = "LodestarSetSleeping";
        constexpr const char* kKeptSlider = "LodestarSliderChange";

        // The most hours when the movie does not say: the game's own limit.
        constexpr double kMostHours = 24.0;

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ RE::SleepWaitMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "sleep", g_shadow, g_client };

        // The game was told how many hours and is passing them. Until the menu is built anew.
        std::atomic_bool g_waiting{ false };

        // The movie was told something and the page has yet to hear of it.
        std::atomic_bool g_told{ false };

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // What the page draws from, as the game and its movie have it: is the player "sleeping" (else
        // waiting), the "time" as the game writes it, the "hours" the movie's slider is at (those left, while
        // they pass), the "max" it goes to, and "waiting": the hours are passing. Empty when the menu is not
        // open.
        Core::Json Read()
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu<RE::SleepWaitMenu>() : nullptr;
            if (!menu) {
                return Core::Json::object();
            }
            auto& data = menu->GetRuntimeData();
            auto& movie = data.root;

            RE::GFxValue field;
            RE::GFxValue text;
            std::string  time;
            if (movie.IsObject() && movie.GetMember("CurrentTime", &field) && field.IsObject() && field.GetMember("text", &text) &&
                text.IsString()) {
                time = text.GetString();
            }
            RE::GFxValue at;
            const double hours = movie.IsObject() && movie.Invoke("getSliderValue", &at) && at.IsNumber() ? at.GetNumber() : 1.0;
            RE::GFxValue slider;
            RE::GFxValue most;
            const bool   told = movie.IsObject() && movie.GetMember("HoursSlider", &slider) && slider.IsObject() &&
                              slider.Invoke("__get__maximum", &most) && most.IsNumber() && most.GetNumber() >= 1.0;

            Core::Json state{ { "sleeping", data.isSleeping },
                { "time", std::move(time) },
                { "hours", hours },
                { "max", told ? most.GetNumber() : kMostHours },
                { "waiting", g_waiting.load() } };
            // The clock in the text above is written in the game's language: the hour itself, 0 up to 24.
            if (const auto* calendar = RE::Calendar::GetSingleton()) {
                state["hour"] = calendar->GetHour();
            }
            return state;
        }

        // Game thread. The game told its movie something: the time moved on, an hour passed.
        void Changed()
        {
            const auto state = Read();
            if (state.empty()) {
                return;
            }
            SKSE::log::debug("[sleep] the game says: {}", Text(state));
            g_shell.Update(state);
        }

        // Stands in for a function of the movie that the game calls, or that the movie calls as the game moves
        // its slider. The movie's own runs first.
        class ChangeHandler : public RE::GFxFunctionHandler
        {
        public:
            explicit ChangeHandler(const char* a_kept) :
                _kept(a_kept)
            {}

            void Call(Params& a_params) override
            {
                if (a_params.thisPtr) {
                    a_params.thisPtr->Invoke(_kept, a_params.retVal, a_params.args, a_params.argCount);
                }
                // One word to the page for all the game says in a frame.
                if (!g_told.exchange(true)) {
                    SKSE::GetTaskInterface()->AddTask([] {
                        g_told = false;
                        Changed();
                    });
                }
            }

        private:
            const char* _kept;
        };

        RE::GPtr<RE::GFxFunctionHandler> g_timeHandler;  // made at the first open
        RE::GPtr<RE::GFxFunctionHandler> g_sleepingHandler;
        RE::GPtr<RE::GFxFunctionHandler> g_sliderHandler;

        // Puts Lodestar's functions in the open menu's movie, once for each movie.
        void Prepare()
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu<RE::SleepWaitMenu>() : nullptr;
            auto*      view = menu ? menu->uiMovie.get() : nullptr;
            if (!view || !menu->GetRuntimeData().root.IsObject()) {
                SKSE::log::warn("[sleep] the game's menu has no movie to listen to: the hours pass unseen");
                return;
            }
            auto&        movie = menu->GetRuntimeData().root;
            RE::GFxValue marked;
            if (movie.GetMember(kPrepared, &marked) && !marked.IsUndefined()) {
                return;
            }
            movie.SetMember(kPrepared, RE::GFxValue{ true });
            if (!g_timeHandler) {
                g_timeHandler = RE::make_gptr<ChangeHandler>(kKeptTime);
                g_sleepingHandler = RE::make_gptr<ChangeHandler>(kKeptSleeping);
                g_sliderHandler = RE::make_gptr<ChangeHandler>(kKeptSlider);
            }
            const auto wrap = [&](const char* a_name, const char* a_kept, RE::GFxFunctionHandler* a_handler) {
                RE::GFxValue own;
                RE::GFxValue standIn;
                view->CreateFunction(&standIn, a_handler);
                if (!movie.GetMember(a_name, &own) || own.IsUndefined() || !movie.SetMember(a_kept, own) || !movie.SetMember(a_name, standIn)) {
                    SKSE::log::warn("[sleep] the movie has no {} to listen to", a_name);
                }
            };
            wrap("SetCurrentTime", kKeptTime, g_timeHandler.get());
            wrap("SetSleeping", kKeptSleeping, g_sleepingHandler.get());
            // The movie's slider calls this by name each time its value changes.
            wrap("sliderChange", kKeptSlider, g_sliderHandler.get());
        }

        bool Wants(RE::IMenu&)
        {
            g_waiting = false;
            return g_shell.Ready();
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        Core::Json Client::State()
        {
            Prepare();
            auto state = Read();
            SKSE::log::debug("[sleep] shown: {}", Text(state));
            return state;
        }

        // "ok|<hours>": OK, as the movie calls it.
        void Client::OnPage(std::string_view a_message)
        {
            constexpr std::string_view kOk = "ok|";
            std::uint32_t              hours = 0;
            if (!a_message.starts_with(kOk) ||
                std::from_chars(a_message.data() + kOk.size(), a_message.data() + a_message.size(), hours).ec != std::errc{}) {
                return;
            }
            const auto state = Read();
            if (state.empty() || g_waiting.exchange(true)) {
                return;
            }
            hours = (std::min)((std::max)(hours, 1u), static_cast<std::uint32_t>(state["max"].get<double>()));
            SKSE::log::debug("[sleep] {} hours", hours);

            if (const auto menu = RE::UI::GetSingleton()->GetMenu<RE::SleepWaitMenu>()) {
                auto& movie = menu->GetRuntimeData().root;
                // The movie's slider is at the hours the game is told, as when the movie's own button is
                // pressed: the game takes them off there as they pass, one each second. With the slider left
                // at 1, all of them passed in the first second.
                RE::GFxValue       slider;
                const RE::GFxValue value{ static_cast<double>(hours) };
                if (!movie.GetMember("HoursSlider", &slider) || !slider.IsObject() || !slider.Invoke("__set__value", nullptr, &value, 1)) {
                    SKSE::log::warn("[sleep] the movie's slider could not be set: the hours may pass at once");
                }
                // What the movie's own button does before it tells the game: should the movie come into view
                // while the hours pass, it does not take another answer.
                movie.SetMember("bDisableControls", RE::GFxValue{ true });
            }
            const RE::GFxValue asked[]{ RE::GFxValue{ static_cast<double>(hours) } };
            g_shadow.Call("OK", asked);
        }

        // Cancel, as the movie calls it: the menu closes, and hours that are passing stop.
        void Client::Close()
        {
            g_shadow.Call("Cancel");
        }

        class SleepSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "sleep"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Waiting and sleeping" } }; }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[sleep] not on VR: its menus are laid out differently and are not covered yet");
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
        return std::make_unique<SleepSurface>();
    }
}
