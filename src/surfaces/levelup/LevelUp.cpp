#include "surfaces/levelup/LevelUp.h"

#include "core/MenuShell.h"
#include "core/Takeover.h"

namespace Lodestar::LevelUp
{
    namespace
    {
        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ RE::LevelUpMenu::MENU_NAME };
        Client          g_client;
        // Over other menus (Skills): Popup layer, preloads at main menu, activates via ShowLate().
        Core::MenuShell g_shell{ "levelup", g_shadow, g_client, Core::MenuShell::Pad::kKeys, nullptr, true };

        bool Wants(RE::IMenu&)
        {
            return g_shell.Ready() || g_shell.LoadsAtMainMenu();
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        // The level being taken and the three attributes as they are, without what is worn or cast, with what a
        // choice adds. The level is the player's own and one more: the game raises it once the choice is made.
        // What the game does not tell is left out, and the page draws without it.
        Core::Json Client::State()
        {
            Core::Json state = Core::Json::object();
            auto*      player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return state;
            }
            state["level"] = player->GetLevel() + 1;
            if (const auto* values = player->AsActorValueOwner()) {
                state["health"] = values->GetBaseActorValue(RE::ActorValue::kHealth);
                state["magicka"] = values->GetBaseActorValue(RE::ActorValue::kMagicka);
                state["stamina"] = values->GetBaseActorValue(RE::ActorValue::kStamina);
            }
            if (auto* settings = RE::GameSettingCollection::GetSingleton()) {
                if (const auto* gain = settings->GetSetting("iAVDhmsLevelUp")) {
                    state["gain"] = gain->GetInteger();
                }
                if (const auto* carry = settings->GetSetting("fLevelUpCarryWeightMod")) {
                    state["carry"] = carry->GetFloat();
                }
            }
            return state;
        }

        // "add|health", "add|magicka" or "add|stamina": addHealth, addMagicka or addStamina, as the movie
        // calls them. The game asks in a message box whether the player is sure, and closes the menu on a yes.
        void Client::OnPage(std::string_view a_message)
        {
            const char* callback = a_message == "add|health"  ? "addHealth" :
                                   a_message == "add|magicka" ? "addMagicka" :
                                   a_message == "add|stamina" ? "addStamina" :
                                                                nullptr;
            if (callback) {
                if (g_shadow.Call(callback)) {
                    SKSE::log::debug("[levelup] called {} on LevelUp Menu", callback);
                } else {
                    SKSE::log::warn("[levelup] failed to call {} on LevelUp Menu", callback);
                }
            }
        }

        // The page lost the keyboard with nothing chosen (a load screen), and the game's menu has no way out
        // but a choice: its own movie takes it from here.
        void Client::Close()
        {
            SKSE::log::debug("[levelup] left with nothing chosen: the game's own menu shows");
            g_shadow.Reveal();
        }

        class LevelUpSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "levelup"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Level up" } }; }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[levelup] not on VR: its menus are laid out differently and are not covered yet");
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
        return std::make_unique<LevelUpSurface>();
    }

    bool Shadowing()
    {
        return g_shadow.Hidden();
    }
}
