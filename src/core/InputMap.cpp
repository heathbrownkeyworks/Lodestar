#include "core/InputMap.h"

#include "core/KeyNames.h"

namespace Lodestar::Core::InputMap
{
    Json MenuKeys()
    {
        Json        keys = Json::object();
        const auto* events = RE::UserEvents::GetSingleton();
        if (!events) {
            return keys;
        }

        const std::pair<const char*, const RE::BSFixedString&> actions[] = {
            { "up", events->up },         { "down", events->down },     { "left", events->left },
            { "right", events->right },   { "accept", events->accept }, { "cancel", events->cancel },
        };
        for (const auto& [action, event] : actions) {
            if (Json bound = Keys(RE::UserEvents::INPUT_CONTEXT_ID::kMenuMode, event); !bound.empty()) {
                keys[action] = std::move(bound);
            }
        }
        return keys;
    }

    Json Keys(RE::UserEvents::INPUT_CONTEXT_ID a_context, const RE::BSFixedString& a_event)
    {
        Json        keys = Json::array();
        const auto* controls = RE::ControlMap::GetSingleton();
        const auto* context = controls ? controls->controlMap[a_context] : nullptr;
        if (!context) {
            return keys;
        }
        for (const auto& mapping : context->deviceMappings[RE::INPUT_DEVICE::kKeyboard]) {
            if (mapping.eventID == a_event) {
                if (const std::string_view name = KeyName(mapping.inputKey); !name.empty()) {
                    keys.push_back(std::string{ name });
                }
            }
        }
        return keys;
    }

    Json GamepadKeys(RE::UserEvents::INPUT_CONTEXT_ID a_context, const RE::BSFixedString& a_event)
    {
        Json        buttons = Json::array();
        const auto* controls = RE::ControlMap::GetSingleton();
        const auto* context = controls ? controls->controlMap[a_context] : nullptr;
        if (!context) {
            return buttons;
        }
        for (const auto& mapping : context->deviceMappings[RE::INPUT_DEVICE::kGamepad]) {
            if (mapping.eventID == a_event) {
                if (const std::string_view name = GamepadButtonName(mapping.inputKey); !name.empty()) {
                    const std::string label{ name };
                    if (std::find(buttons.begin(), buttons.end(), Json{ label }) == buttons.end()) {
                        buttons.push_back(label);
                    }
                }
            }
        }
        return buttons;
    }
}
