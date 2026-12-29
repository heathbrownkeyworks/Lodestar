#include "surfaces/quickloot/Input.h"

#include <algorithm>
#include <set>
#include <tuple>

#include "core/ControlGroups.h"
#include "surfaces/quickloot/QuickLoot.h"

namespace Lodestar::QuickLoot::Input
{
    namespace
    {
        using UEFlag = RE::UserEvents::USER_EVENT_FLAG;
        using Context = RE::UserEvents::INPUT_CONTEXT_ID;
        using Mouse = RE::BSWin32MouseDevice::Key;
        using Pad = RE::BSWin32GamepadDevice::Key;

        // The codes Plan (Model.cpp) writes as numbers.
        static_assert(Mouse::kWheelUp == 8 && Mouse::kWheelDown == 9);
        static_assert(Pad::kA == 0x1000 && Pad::kX == 0x4000 && Pad::kBack == 0x0020 && Pad::kUp == 0x0001 && Pad::kDown == 0x0002);
        constexpr std::uint32_t kArrowUp = 200;    // DIK_UP
        constexpr std::uint32_t kArrowDown = 208;  // DIK_DOWN

        // How long Activate is held before it grabs, as the game has it.
        constexpr float kGrabDelayDefault = 0.4f;

        UEFlag                      g_flag = UEFlag::kNone;  // Lodestar's control group; none until Start
        std::atomic_bool            g_blocked{ false };
        KeyPlan                     g_plan;
        std::atomic<std::uint32_t>  g_activateKb{ 0 };
        std::atomic<std::uint32_t>  g_takeAllKb{ 0 };
        std::atomic<std::uint32_t>  g_searchKb{ 0 };
        std::atomic_bool            g_activateDown{ false };  // Activate went down while the keys were taken: its release takes
        std::atomic_bool            g_grabTried{ false };     // the press has been held long enough to grab

        // The mappings that had no control group before Block gave them Lodestar's: (device, event, key).
        std::set<std::tuple<int, std::string, std::uint16_t>> g_ungrouped;

        RE::ControlMap::InputContext* Gameplay()
        {
            auto* controls = RE::ControlMap::GetSingleton();
            return controls ? controls->controlMap[Context::kGameplay] : nullptr;
        }

        const std::vector<std::uint32_t>& PlanFor(int a_device)
        {
            static const std::vector<std::uint32_t> none;
            switch (a_device) {
            case RE::INPUT_DEVICE::kKeyboard: return g_plan.keyboard;
            case RE::INPUT_DEVICE::kMouse: return g_plan.mouse;
            case RE::INPUT_DEVICE::kGamepad: return g_plan.pad;
            default: return none;
            }
        }

        constexpr int kDevices[] = { RE::INPUT_DEVICE::kKeyboard, RE::INPUT_DEVICE::kMouse, RE::INPUT_DEVICE::kGamepad };

        // Takes Lodestar's group off every gameplay mapping that has it, and gives the ones that had no group
        // their "none" back.
        void ClearFlags()
        {
            auto* context = Gameplay();
            if (!context || g_flag == UEFlag::kNone) {
                g_ungrouped.clear();
                return;
            }
            for (const int device : kDevices) {
                for (auto& mapping : context->deviceMappings[device]) {
                    if (mapping.userEventGroupFlag.all(UEFlag::kInvalid) || mapping.userEventGroupFlag.none(g_flag)) {
                        continue;
                    }
                    mapping.userEventGroupFlag.reset(g_flag);
                    if (mapping.userEventGroupFlag.none(UEFlag::kAll) &&
                        g_ungrouped.contains({ device, std::string{ mapping.eventID.c_str() }, mapping.inputKey })) {
                        mapping.userEventGroupFlag = UEFlag::kInvalid;
                    }
                }
            }
            g_ungrouped.clear();
        }

        // Gives Lodestar's group to every gameplay mapping of the plan's keys that lacks it, noting the ones that
        // had no group.
        void Flag(RE::ControlMap::InputContext& a_context)
        {
            for (const int device : kDevices) {
                const auto& keys = PlanFor(device);
                for (auto& mapping : a_context.deviceMappings[device]) {
                    if (std::ranges::find(keys, static_cast<std::uint32_t>(mapping.inputKey)) == keys.end()) {
                        continue;
                    }
                    if (mapping.userEventGroupFlag.all(UEFlag::kInvalid)) {
                        g_ungrouped.insert({ device, std::string{ mapping.eventID.c_str() }, mapping.inputKey });
                        mapping.userEventGroupFlag = UEFlag::kNone;
                    }
                    mapping.userEventGroupFlag.set(g_flag);
                }
            }
        }

        float GrabDelay()
        {
            const auto* setting = RE::GetINISetting("fZKeyDelay:Controls");
            return setting ? setting->GetFloat() : kGrabDelayDefault;
        }

        // Holding Activate grabs what the crosshair is on, as it does without quick loot. Game thread.
        void Grab()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!g_blocked || !player) {
                return;
            }
            player->StartGrabObject();
            if (!player->IsGrabbing()) {
                // Nothing to grab, a chest: the release takes, as QuickLoot IE has it.
                return;
            }
            g_activateDown = false;
            // The game's Activate, given back once the panel hides, then does not act on the key's release.
            if (auto* controls = RE::PlayerControls::GetSingleton()) {
                if (auto* activate = controls->GetActivateHandler()) {
                    activate->SetHeldButtonActionSuccess(true);
                }
            }
            // The keys go back at once, so the game sees the release of the press it now holds the thing by;
            // the panel goes at the next frame (FactsOf: grabbing).
            Unblock();
            QuickLoot::Reread();
            SKSE::log::debug("[quickloot] Activate held: grabbed");
        }

        void Queue(void (*a_action)())
        {
            SKSE::GetTaskInterface()->AddTask([a_action] { a_action(); });
        }

        bool IsShiftDown()
        {
            auto* input = RE::BSInputDeviceManager::GetSingleton();
            auto* device = input ? input->devices[std::to_underlying(RE::INPUT_DEVICE::kKeyboard)] : nullptr;
            auto* kb = device ? SKSE::stl::unrestricted_cast<RE::BSWin32KeyboardDevice*>(device) : nullptr;
            if (!kb) {
                return false;
            }
            const auto& state = kb->GetRuntimeData().curState;
            return (state[0x2A] & 0x80u) != 0 || (state[0x36] & 0x80u) != 0;
        }

        // The presses of the keys quick loot has taken. The thread the game reads its input on.
        class Presses final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_event || !g_blocked) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                for (const RE::InputEvent* event = *a_event; event; event = event->next) {
                    if (const auto* button = event->AsButtonEvent()) {
                        Press(*button);
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            static void Press(const RE::ButtonEvent& a_button)
            {
                const auto device = a_button.GetDevice();
                const auto code = a_button.GetIDCode();
                const bool keys = device == RE::INPUT_DEVICE::kKeyboard;
                const bool pad = device == RE::INPUT_DEVICE::kGamepad;
                const bool mouse = device == RE::INPUT_DEVICE::kMouse;

                if ((keys && g_activateKb != 0 && code == g_activateKb) || (pad && code == Pad::kA)) {
                    // Take on the release, as the game activates; held, a grab.
                    if (a_button.IsDown()) {
                        g_activateDown = true;
                        g_grabTried = false;
                    } else if (!a_button.IsPressed()) {
                        if (g_activateDown) {
                            g_activateDown = false;
                            Queue((keys && IsShiftDown()) ? QuickLoot::ReadSelectedBook : QuickLoot::Take);
                        }
                    } else if (g_activateDown && !g_grabTried && a_button.IsHeld() && a_button.HeldDuration() >= GrabDelay()) {
                        g_grabTried = true;
                        Queue(Grab);
                    }
                    return;
                }
                if (!a_button.IsDown()) {
                    return;
                }
                if ((keys && g_takeAllKb != 0 && code == g_takeAllKb) || (pad && code == Pad::kX)) {
                    Queue(QuickLoot::TakeAll);
                } else if ((keys && g_searchKb != 0 && code == g_searchKb) || (pad && code == Pad::kBack)) {
                    Queue(QuickLoot::Search);
                } else if ((keys && code == kArrowUp) || (mouse && code == Mouse::kWheelUp) || (pad && code == Pad::kUp)) {
                    Queue([] { QuickLoot::Move(true); });
                } else if ((keys && code == kArrowDown) || (mouse && code == Mouse::kWheelDown) || (pad && code == Pad::kDown)) {
                    Queue([] { QuickLoot::Move(false); });
                }
            }
        };

        Presses g_presses;
        bool    g_listening = false;
    }

    bool Start()
    {
        auto* controls = RE::ControlMap::GetSingleton();
        auto* devices = RE::BSInputDeviceManager::GetSingleton();
        if (!controls || !devices) {
            SKSE::log::warn("[quickloot] the game's control map or input is not there: quick loot stays off");
            return false;
        }
        if (g_flag == UEFlag::kNone) {
            // A bit no mapping of any context carries and no other part of Lodestar holds; Block switches it off
            // while it takes the keys.
            const UEFlag bit = Core::ControlGroups::Reserve();
            if (bit == UEFlag::kNone) {
                SKSE::log::warn("[quickloot] every control group bit from 12 to 30 is on some mapping or held by Lodestar (another mod takes keys the same way): quick loot stays off");
                return false;
            }
            g_flag = bit;
            SKSE::log::info("[quickloot] takes its keys with control group 0x{:08X} (the game has 0x{:08X} switched on)",
                static_cast<std::uint32_t>(bit), controls->GetRuntimeData().enabledControls.underlying());
        }
        if (!g_listening) {
            devices->AddEventSink(&g_presses);
            g_listening = true;
        }
        return true;
    }

    void Stop()
    {
        Unblock();
        if (g_flag != UEFlag::kNone) {
            Core::ControlGroups::Release(g_flag);
            g_flag = UEFlag::kNone;
        }
        if (g_listening) {
            if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
                devices->RemoveEventSink(&g_presses);
            }
            g_listening = false;
        }
    }

    void Block(std::uint32_t a_activateKb, std::uint32_t a_takeAllKb, std::uint32_t a_searchKb)
    {
        auto* controls = RE::ControlMap::GetSingleton();
        auto* context = Gameplay();
        if (g_flag == UEFlag::kNone || !controls || !context) {
            return;
        }
        const KeyPlan plan = Plan(a_activateKb, a_takeAllKb, a_searchKb);
        if (g_blocked && plan.keyboard == g_plan.keyboard) {
            // Taken already. Taken again all the same where the game has undone it (a load, a script that put
            // the controls back as they were), without forgetting a press under way.
            Flag(*context);
            if (controls->AreControlsEnabled(g_flag)) {
                controls->ToggleControls(g_flag, false, false);
            }
            return;
        }
        Unblock();
        g_plan = plan;
        g_activateKb = a_activateKb == 0xFF ? 0 : a_activateKb;
        g_takeAllKb = a_takeAllKb;
        g_searchKb = a_searchKb;
        Flag(*context);
        controls->ToggleControls(g_flag, false, false);
        g_blocked = true;
        g_activateDown = false;
        g_grabTried = false;
    }

    void Unblock()
    {
        if (!g_blocked) {
            return;
        }
        if (auto* controls = RE::ControlMap::GetSingleton()) {
            controls->ToggleControls(g_flag, true, false);
        }
        ClearFlags();
        g_blocked = false;
        g_activateDown = false;
        g_grabTried = false;
    }
}
