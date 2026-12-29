#include "surfaces/cheats/Keys.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <set>
#include <utility>

#include "core/ControlGroups.h"
#include "core/KeyNames.h"
#include "core/OStim.h"

namespace Lodestar::Cheats::Keys
{
    namespace
    {
        using UEFlag = RE::UserEvents::USER_EVENT_FLAG;

        // The six modifier keys, one bit each, left and right apart, so letting go of one Shift while the other is
        // held keeps Shift held.
        constexpr std::uint8_t kShiftKeys = 0b000011;
        constexpr std::uint8_t kCtrlKeys = 0b001100;
        constexpr std::uint8_t kAltKeys = 0b110000;

        // The bit of a modifier key's scan code among the six, 0 for any other key.
        std::uint8_t ModifierKeyBit(std::uint32_t a_code)
        {
            switch (a_code) {
            case 0x2A: return 0b000001;  // left Shift
            case 0x36: return 0b000010;  // right Shift
            case 0x1D: return 0b000100;  // left Ctrl
            case 0x9D: return 0b001000;  // right Ctrl
            case 0x38: return 0b010000;  // left Alt
            case 0xB8: return 0b100000;  // right Alt
            default: return 0;
            }
        }

        // Game thread.
        UEFlag                       g_flag = UEFlag::kNone;  // the control group; none until Start
        bool                         g_running = false;
        std::array<Model::Combo, 2>  g_bindings;              // Mod Search's, then Item Search's
        void                       (*g_open)(bool) = nullptr;
        std::uint8_t                 g_down = 0;              // the modifier keys down, as ModifierKeyBit has them
        bool                         g_suspended = false;     // a game-pausing menu is open: nothing is taken
        std::vector<std::uint32_t>   g_taken;                 // the scan codes taken now

        // The keyboard mappings that had no control group before Flag gave them the cheats' one: (event, key).
        std::set<std::pair<std::string, std::uint16_t>> g_ungrouped;

        // Counts the Starts and Stops, so a task queued before a Stop does nothing after it. The bound keys' scan
        // codes, so the input sink queues only their presses. Read on the thread the game reads its input on.
        std::atomic<std::uint32_t> g_session{ 0 };
        std::atomic<std::uint32_t> g_modCode{ 0 };
        std::atomic<std::uint32_t> g_itemCode{ 0 };

        RE::ControlMap::InputContext* Gameplay()
        {
            auto* controls = RE::ControlMap::GetSingleton();
            return controls ? controls->controlMap[RE::UserEvents::INPUT_CONTEXT_ID::kGameplay] : nullptr;
        }

        // Takes the cheats' group off every gameplay keyboard mapping that has it, and gives the ones that had no
        // group their "none" back.
        void ClearFlags(RE::ControlMap::InputContext& a_context, UEFlag a_flag)
        {
            for (auto& mapping : a_context.deviceMappings[RE::INPUT_DEVICE::kKeyboard]) {
                if (mapping.userEventGroupFlag.all(UEFlag::kInvalid) || mapping.userEventGroupFlag.none(a_flag)) {
                    continue;
                }
                mapping.userEventGroupFlag.reset(a_flag);
                if (mapping.userEventGroupFlag.none(UEFlag::kAll) &&
                    g_ungrouped.contains({ std::string{ mapping.eventID.c_str() }, mapping.inputKey })) {
                    mapping.userEventGroupFlag = UEFlag::kInvalid;
                }
            }
            g_ungrouped.clear();
        }

        // Gives the cheats' group to every gameplay keyboard mapping of a_codes, noting the ones that had no group.
        void Flag(RE::ControlMap::InputContext& a_context, UEFlag a_flag, const std::vector<std::uint32_t>& a_codes)
        {
            for (auto& mapping : a_context.deviceMappings[RE::INPUT_DEVICE::kKeyboard]) {
                if (std::ranges::find(a_codes, static_cast<std::uint32_t>(mapping.inputKey)) == a_codes.end()) {
                    continue;
                }
                if (mapping.userEventGroupFlag.all(UEFlag::kInvalid)) {
                    g_ungrouped.insert({ std::string{ mapping.eventID.c_str() }, mapping.inputKey });
                    mapping.userEventGroupFlag = UEFlag::kNone;
                }
                mapping.userEventGroupFlag.set(a_flag);
            }
        }

        // The modifiers held now. A modifier key the system says is up is dropped first: its release never reached
        // the game (the window lost its focus with the key down), and the key it guards would stay taken.
        std::uint8_t Held()
        {
            const auto up = [](int a_virtualKey) { return (::GetAsyncKeyState(a_virtualKey) & 0x8000) == 0; };
            if ((g_down & kShiftKeys) && up(VK_SHIFT)) {
                g_down &= ~kShiftKeys;
            }
            if ((g_down & kCtrlKeys) && up(VK_CONTROL)) {
                g_down &= ~kCtrlKeys;
            }
            if ((g_down & kAltKeys) && up(VK_MENU)) {
                g_down &= ~kAltKeys;
            }
            std::uint8_t held = 0;
            if (g_down & kShiftKeys) {
                held |= Model::kShift;
            }
            if (g_down & kCtrlKeys) {
                held |= Model::kCtrl;
            }
            if (g_down & kAltKeys) {
                held |= Model::kAlt;
            }
            return held;
        }

        // Whether the player is in play: no game-pausing menu, the console shut, no load screen, not in dialogue,
        // the player able to move.
        bool InPlay()
        {
            auto* ui = RE::UI::GetSingleton();
            const auto* controls = RE::ControlMap::GetSingleton();
            return ui && controls && ui->numPausesGame == 0 && controls->IsMovementControlsEnabled() &&
                   !Core::OStim::IsSceneRunning() &&
                   !ui->IsMenuOpen(RE::Console::MENU_NAME) && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) &&
                   !ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME);
        }

        // Takes the keys KeysToTake names now and gives back the rest; the group is off while any key is taken
        // and on when none is. Taken again all the same where the game has undone it (a load, a script that put
        // the controls back as they were).
        void Apply()
        {
            auto* controls = RE::ControlMap::GetSingleton();
            auto* context = Gameplay();
            if (!g_running || !controls || !context) {
                return;
            }
            const std::vector<std::uint32_t> codes =
                (g_suspended || !InPlay()) ? std::vector<std::uint32_t>{} : Model::KeysToTake(g_bindings, Held(), Core::KeyCode);
            if (codes != g_taken) {
                ClearFlags(*context, g_flag);
                g_taken = codes;
            }
            if (g_taken.empty()) {
                if (!controls->AreControlsEnabled(g_flag)) {
                    controls->ToggleControls(g_flag, true, false);
                }
                return;
            }
            Flag(*context, g_flag, g_taken);
            if (controls->AreControlsEnabled(g_flag)) {
                controls->ToggleControls(g_flag, false, false);
            }
        }

        void OnModifier(std::uint8_t a_bit, bool a_down)
        {
            if (a_down) {
                g_down |= a_bit;
            } else {
                g_down &= ~a_bit;
            }
            Apply();
        }

        // A bound key went down: its search opens if its modifiers are held and the player is in play.
        // Applying first gives the keys back that a modifier lost without a release was guarding.
        void OnPress(std::uint32_t a_code)
        {
            Apply();
            const std::uint8_t held = Held();
            for (std::size_t i = 0; i < g_bindings.size(); ++i) {
                const Model::Combo& combo = g_bindings[i];
                if (Core::KeyCode(combo.key) != a_code || combo.modifiers != held) {
                    continue;
                }
                if (g_open && InPlay()) {
                    g_open(i == 1);
                }
                return;
            }
        }

        // A menu opened or closed. A game-pausing menu gives every key back. Once none is open the modifiers are
        // forgotten, so a combination's key is taken again when its modifiers are next pressed in play, and a
        // plain key at once.
        void OnMenu()
        {
            const auto* ui = RE::UI::GetSingleton();
            if (!ui) {
                return;
            }
            if (ui->numPausesGame > 0) {
                if (!g_suspended) {
                    g_suspended = true;
                    Apply();
                }
            } else if (g_suspended) {
                g_suspended = false;
                g_down = 0;
                Apply();
            }
        }

        // Runs a_action on the game thread unless the keys have been stopped or started again since.
        template <class Action>
        void Queue(std::uint32_t a_session, Action a_action)
        {
            SKSE::GetTaskInterface()->AddTask([a_session, a_action] {
                if (a_session == g_session.load()) {
                    a_action();
                }
            });
        }

        // The modifier keys going down and up, and the bound keys' presses. The thread the game reads its input on.
        class Presses final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const std::uint32_t session = g_session.load();
                for (const RE::InputEvent* event = *a_event; event; event = event->next) {
                    const auto* button = event->AsButtonEvent();
                    if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard) {
                        continue;
                    }
                    const std::uint32_t code = button->GetIDCode();
                    const bool          down = button->IsDown();
                    if (const std::uint8_t bit = ModifierKeyBit(code)) {
                        if (down || button->IsUp()) {
                            Queue(session, [bit, down] { OnModifier(bit, down); });
                        }
                    } else if (down && code != 0 && (code == g_modCode.load() || code == g_itemCode.load())) {
                        Queue(session, [code] { OnPress(code); });
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // Menus opening and closing.
        class Menus final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_event) {
                    Queue(g_session.load(), [] { OnMenu(); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        Presses g_presses;
        Menus   g_menus;
    }

    bool Start(Model::Combo a_mod, Model::Combo a_item, void (*a_open)(bool a_itemSearch))
    {
        if (g_running) {
            g_open = a_open;
            Bind(std::move(a_mod), std::move(a_item));
            return true;
        }
        auto* ui = RE::UI::GetSingleton();
        auto* devices = RE::BSInputDeviceManager::GetSingleton();
        if (!ui || !devices || !Gameplay()) {
            SKSE::log::warn("[cheats] the game's control map, input or UI is not there: the cheat keys stay off");
            return false;
        }
        const UEFlag flag = Core::ControlGroups::Reserve();
        if (flag == UEFlag::kNone) {
            SKSE::log::warn("[cheats] every control group bit from 12 to 30 is on some mapping or held by Lodestar (another mod takes keys the same way): the cheat keys stay off");
            return false;
        }
        g_flag = flag;
        g_open = a_open;
        g_down = 0;
        g_suspended = ui->numPausesGame > 0;  // started from a menu: the keys are taken once it has gone
        g_taken.clear();
        g_ungrouped.clear();
        ++g_session;
        g_running = true;
        devices->AddEventSink(&g_presses);
        ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_menus);
        SKSE::log::info("[cheats] takes its keys with control group 0x{:08X}", static_cast<std::uint32_t>(flag));
        Bind(std::move(a_mod), std::move(a_item));
        return true;
    }

    void Bind(Model::Combo a_mod, Model::Combo a_item)
    {
        if (!g_running) {
            return;
        }
        g_modCode = Core::KeyCode(a_mod.key);
        g_itemCode = Core::KeyCode(a_item.key);
        g_bindings = { std::move(a_mod), std::move(a_item) };
        Apply();
    }

    void Stop()
    {
        if (!g_running) {
            return;
        }
        ++g_session;
        if (auto* context = Gameplay()) {
            ClearFlags(*context, g_flag);
        }
        if (auto* controls = RE::ControlMap::GetSingleton(); controls && !controls->AreControlsEnabled(g_flag)) {
            controls->ToggleControls(g_flag, true, false);
        }
        if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
            devices->RemoveEventSink(&g_presses);
        }
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_menus);
        }
        Core::ControlGroups::Release(g_flag);
        g_flag = UEFlag::kNone;
        g_running = false;
        g_open = nullptr;
        g_down = 0;
        g_suspended = false;
        g_taken.clear();
        g_modCode = 0;
        g_itemCode = 0;
    }
}
