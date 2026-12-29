#include "surfaces/message/SkyMessage.h"

#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "surfaces/message/SkyMessageRules.h"

namespace Lodestar::Message::SkyMessage
{
    namespace
    {
        constexpr const char* kClass = "SkyMessage";

        std::mutex             g_lock;
        SkyMessageRules::Store g_store;

        class Callback final : public RE::IMessageBoxCallback
        {
        public:
            explicit Callback(std::int32_t a_id) noexcept :
                _id(a_id)
            {}

            void Run(std::uint8_t a_button) override
            {
                const std::scoped_lock lock{ g_lock };
                g_store.Complete(_id, static_cast<std::uint32_t>(a_button));
            }

        private:
            std::int32_t _id;
        };

        std::int32_t ShowArrayNonBlocking(RE::StaticFunctionTag*, std::string a_bodyText, std::vector<std::string> a_buttons)
        {
            auto filtered = SkyMessageRules::FilterButtons(std::move(a_buttons));
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                return 0;
            }

            std::int32_t id = 0;
            {
                const std::scoped_lock lock{ g_lock };
                id = g_store.Begin(filtered);
            }

            tasks->AddTask([id, body = std::move(a_bodyText), buttons = std::move(filtered)]() mutable {
                auto* manager = RE::MessageDataFactoryManager::GetSingleton();
                auto* strings = RE::InterfaceStrings::GetSingleton();
                auto* creator = (manager && strings) ? manager->GetCreator<RE::MessageBoxData>(strings->messageBoxData) : nullptr;
                auto* data = creator ? creator->Create() : nullptr;
                if (!data) {
                    SKSE::log::warn("[skymessage] could not create MessageBoxData for message id {}", id);
                    const std::scoped_lock lock{ g_lock };
                    g_store.Delete(id);
                    return;
                }

                data->bodyText = body;
                for (const auto& text : buttons) {
                    data->buttonText.push_back(text.c_str());
                }
                data->callback = RE::make_smart<Callback>(id);
                data->buttonPressOffset = 0;
                data->cancelButtonIndex = -1;
                data->useHtml = false;
                data->verticalButtons = false;
                RE::MessageBoxMenu::QueueMessage(data);
            });

            return id;
        }

        std::int32_t ShowNonBlocking(RE::StaticFunctionTag*,
            std::string a_bodyText,
            std::string a_b1,
            std::string a_b2,
            std::string a_b3,
            std::string a_b4,
            std::string a_b5,
            std::string a_b6,
            std::string a_b7,
            std::string a_b8,
            std::string a_b9,
            std::string a_b10)
        {
            std::vector<std::string> buttons;
            buttons.reserve(10);
            buttons.push_back(std::move(a_b1));
            buttons.push_back(std::move(a_b2));
            buttons.push_back(std::move(a_b3));
            buttons.push_back(std::move(a_b4));
            buttons.push_back(std::move(a_b5));
            buttons.push_back(std::move(a_b6));
            buttons.push_back(std::move(a_b7));
            buttons.push_back(std::move(a_b8));
            buttons.push_back(std::move(a_b9));
            buttons.push_back(std::move(a_b10));
            return ShowArrayNonBlocking(nullptr, std::move(a_bodyText), std::move(buttons));
        }

        void Delete(RE::StaticFunctionTag*, std::int32_t a_id)
        {
            const std::scoped_lock lock{ g_lock };
            g_store.Delete(a_id);
        }

        std::string GetResultText(RE::StaticFunctionTag*, std::int32_t a_id, bool a_deleteOnAccess)
        {
            const std::scoped_lock lock{ g_lock };
            return g_store.TakeResultText(a_id, a_deleteOnAccess);
        }

        std::int32_t GetResultIndex(RE::StaticFunctionTag*, std::int32_t a_id, bool a_deleteOnAccess)
        {
            const std::scoped_lock lock{ g_lock };
            return g_store.TakeResultIndex(a_id, a_deleteOnAccess);
        }

        bool IsMessageResultAvailable(RE::StaticFunctionTag*, std::int32_t a_id)
        {
            const std::scoped_lock lock{ g_lock };
            return g_store.IsAvailable(a_id);
        }
    }

    bool RealDllLoaded()
    {
        const HMODULE mod = GetModuleHandleW(L"SkyrimScripting.MessageBox.dll");
        return mod != nullptr && GetProcAddress(mod, "LodestarSkyMessageStandIn") == nullptr;
    }

    bool RegisterNatives(RE::BSScript::IVirtualMachine* a_vm)
    {
        if (!a_vm) {
            return false;
        }
        if (RealDllLoaded()) {
            SKSE::log::info("[skymessage] real SkyrimScripting.MessageBox.dll is loaded: leaving SkyMessage Papyrus functions to it");
            return true;
        }

        const auto bind = [&](std::string_view a_name, auto a_function) {
            a_vm->RegisterFunction(a_name, kClass, a_function, true);
        };
        bind("Show_NonBlocking", ShowNonBlocking);
        bind("ShowArray_NonBlocking", ShowArrayNonBlocking);
        bind("GetResultText", GetResultText);
        bind("GetResultIndex", GetResultIndex);
        bind("Delete", Delete);
        bind("IsMessageResultAvailable", IsMessageResultAvailable);

        const bool standInLoaded = GetModuleHandleW(L"SkyrimScripting.MessageBox.dll") != nullptr;
        SKSE::log::info("[skymessage] SkyMessage native functions bound (stand-in DLL loaded={})", standInLoaded);
        return true;
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
            const std::scoped_lock lock{ g_lock };
            g_store.ClearSession();
        }
    }
}
