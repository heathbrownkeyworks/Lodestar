#include "surfaces/training/Training.h"

#include "core/MenuShell.h"
#include "core/Takeover.h"

namespace Lodestar::Training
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

        Core::Shadow    g_shadow{ RE::TrainingMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "training", g_shadow, g_client };

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // What the page draws from, as the game wrote it into its movie: the "skill", the "trainer"'s rank,
        // how many times the player has "trained" this level and may ("0/5"), the "cost", the player's "gold",
        // and "progress", the percent of the way to the skill's next level. Empty when the menu is not open.
        Core::Json Read()
        {
            auto*      ui = RE::UI::GetSingleton();
            const auto menu = ui ? ui->GetMenu<RE::TrainingMenu>() : nullptr;
            if (!menu) {
                return Core::Json::object();
            }
            auto&      data = menu->GetRuntimeData();
            const auto text = [](RE::GFxValue& a_field) {
                RE::GFxValue written;
                return a_field.IsObject() && a_field.GetMember("text", &written) && written.IsString() ? std::string{ written.GetString() } :
                                                                                                         std::string{};
            };
            Core::Json state{ { "skill", text(data.skillName) },
                { "trainer", text(data.trainerSkill) },
                { "trained", text(data.timesTrained) },
                { "cost", text(data.trainCost) },
                { "gold", text(data.currentGold) } };
            // From the game's own count of the skill: the movie's meter only plays the lesson, filling up and
            // emptying whatever the skill has.
            using Skill = RE::PlayerCharacter::PlayerSkills::Data::Skill;
            const auto  skill = std::to_underlying(data.skill) - std::to_underlying(RE::ActorValue::kOneHanded);
            // The texts above are in the game's language: the skill by its actor value's name, the trainer by
            // name, and the level the trainer's class teaches to.
            static constexpr std::array<const char*, 18> kIds{ "OneHanded", "TwoHanded", "Marksman", "Block", "Smithing", "HeavyArmor",
                "LightArmor", "Pickpocket", "Lockpicking", "Sneak", "Alchemy", "Speechcraft", "Alteration", "Conjuration", "Destruction",
                "Illusion", "Restoration", "Enchanting" };
            if (skill >= 0 && skill < static_cast<int>(kIds.size())) {
                state["id"] = kIds[static_cast<std::size_t>(skill)];
            }
            if (data.trainer) {
                if (const char* name = data.trainer->GetDisplayFullName(); name && *name) {
                    state["trainerName"] = name;
                }
                const auto* base = data.trainer->GetActorBase();
                if (base && base->npcClass && base->npcClass->data.maximumTrainingLevel > 0) {
                    state["limit"] = base->npcClass->data.maximumTrainingLevel;
                }
            }
            const auto* player = RE::PlayerCharacter::GetSingleton();
            const auto* skills = player ? player->GetInfoRuntimeData().skills : nullptr;
            if (skills && skills->data && skill >= 0 && skill < Skill::kTotal && skills->data->skills[skill].levelThreshold > 0.0f) {
                state["progress"] = skills->data->skills[skill].xp / skills->data->skills[skill].levelThreshold * 100.0f;
            }
            return state;
        }

        // Game thread. The page hears what the game's movie says now.
        void Tell()
        {
            const auto state = Read();
            if (state.empty()) {
                return;
            }
            SKSE::log::debug("[training] the game says: {}", Text(state));
            g_shell.Update(state);
        }

        bool Wants(RE::IMenu&)
        {
            return g_shell.Ready();
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        Core::Json Client::State()
        {
            auto state = Read();
            SKSE::log::debug("[training] shown: {}", Text(state));
            return state;
        }

        // "train": Train, as the movie calls it. The game writes the new figures into its movie, or says in a
        // message box why not.
        void Client::OnPage(std::string_view a_message)
        {
            if (a_message != "train") {
                return;
            }
            g_shadow.Call("Train");
            SKSE::GetTaskInterface()->AddTask([] { Tell(); });
        }

        // Exit, as the movie calls it.
        void Client::Close()
        {
            g_shadow.Call("Exit");
        }

        class TrainingSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "training"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Training" } }; }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[training] not on VR: its menus are laid out differently and are not covered yet");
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
        return std::make_unique<TrainingSurface>();
    }
}
