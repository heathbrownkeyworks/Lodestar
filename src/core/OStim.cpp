#include "core/OStim.h"

#include <atomic>
#include <chrono>
#include <string>

#include "core/Frame.h"
#include "core/OStimRules.h"

namespace Lodestar::Core::OStim
{
    namespace
    {
        // Documented stable API factions in OStim.esp (SKSE/Plugins/OStim/list of API forms.txt).
        // Actors are added to these factions only while participating in an active OStim scene.
        constexpr const char*  kPluginName = "OStim.esp";
        constexpr RE::FormID   kActorCountFactionId = 0xECA;  // OStimActorCountFaction
        constexpr RE::FormID   kExcitementFactionId = 0xD93;  // OStimExcitementFaction
        constexpr auto         kPollInterval = std::chrono::milliseconds(100);

        using Clock = std::chrono::steady_clock;

        std::atomic_bool g_loaded{ false };
        std::atomic_bool g_started{ false };
        std::atomic_bool g_eventActive{ false };
        std::atomic_bool g_menuActive{ false };
        std::atomic_bool g_sceneRunning{ false };

        RE::TESFaction* g_actorCountFaction = nullptr;
        RE::TESFaction* g_excitementFaction = nullptr;

        bool AnyOStimMenuOpen()
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui) {
                return false;
            }
            return ui->IsMenuOpen("OstimSceneMenu") || ui->IsMenuOpen("OStimAlignMenu") ||
                   ui->IsMenuOpen("OStimSearchMenu");
        }

        bool PlayerInOStimFaction()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return false;
            }
            if (g_actorCountFaction && player->IsInFaction(g_actorCountFaction)) {
                return true;
            }
            if (g_excitementFaction && player->IsInFaction(g_excitementFaction)) {
                return true;
            }
            return false;
        }

        void SetRunning(bool a_running, const char* a_reason)
        {
            if (g_sceneRunning.exchange(a_running, std::memory_order_acq_rel) != a_running) {
                SKSE::log::info("[compat] OStim scene {} ({}): Lodestar windows (except Console) and HUD are {}",
                    a_running ? "started" : "ended", a_reason, a_running ? "suppressed" : "restored");
            }
        }

        void Refresh(const char* a_reason)
        {
            const bool menuOpen = AnyOStimMenuOpen();
            g_menuActive.store(menuOpen, std::memory_order_relaxed);
            const bool running = g_eventActive.load(std::memory_order_acquire) || menuOpen || PlayerInOStimFaction();
            SetRunning(running, a_reason);
        }

        void SuppressMenu(const RE::BSFixedString& a_menuName)
        {
            const std::string_view name = a_menuName.c_str() ? a_menuName.c_str() : "";
            SKSE::log::debug("[compat] OStim scene active: suppressing {}", name);
            if (OStimRules::EqualsCI(name, RE::TweenMenu::MENU_NAME)) {
                SKSE::GetTaskInterface()->AddTask([] { RE::TweenMenu::CloseTweenMenu(); });
                return;
            }
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(a_menuName, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        }

        class ModEvents final : public RE::BSTEventSink<SKSE::ModCallbackEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event,
                RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const std::string_view name = a_event->eventName.c_str() ? a_event->eventName.c_str() : "";
                if (OStimRules::IsPlayerSceneStartEvent(name, a_event->numArg)) {
                    g_eventActive.store(true, std::memory_order_release);
                    SetRunning(true, "mod event");
                } else if (OStimRules::IsPlayerSceneEndEvent(name, a_event->numArg)) {
                    g_eventActive.store(false, std::memory_order_release);
                    // Re-evaluate on game thread once OStim finishes removing factions / hiding menus.
                    SKSE::GetTaskInterface()->AddTask([] { Refresh("mod event end"); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        class MenuEvents final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const std::string_view name = a_event->menuName.c_str() ? a_event->menuName.c_str() : "";
                if (a_event->opening && OStimRules::EqualsCI(name, RE::MainMenu::MENU_NAME)) {
                    g_eventActive.store(false, std::memory_order_release);
                    g_menuActive.store(false, std::memory_order_release);
                    SetRunning(false, "main menu");
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (OStimRules::IsOStimMenu(name)) {
                    if (a_event->opening) {
                        g_menuActive.store(true, std::memory_order_release);
                        SetRunning(true, "OStim menu");
                    } else {
                        SKSE::GetTaskInterface()->AddTask([] { Refresh("OStim menu closed"); });
                    }
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->opening && IsSceneRunning() && OStimRules::ShouldSuppressMenuDuringScene(name)) {
                    SuppressMenu(a_event->menuName);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        class PollTick final : public Frame::Tick
        {
        public:
            void OnFrame() override
            {
                const auto now = Clock::now();
                if (_hasChecked && (now - _lastCheck) < kPollInterval) {
                    return;
                }
                _lastCheck = now;
                _hasChecked = true;
                Refresh("poll");
            }

        private:
            Clock::time_point _lastCheck{};
            bool              _hasChecked = false;
        };

        ModEvents  g_modEvents;
        MenuEvents g_menuEvents;
        PollTick   g_pollTick;
    }

    bool Loaded()
    {
        return g_loaded.load(std::memory_order_acquire);
    }

    void Start()
    {
        if (g_started.exchange(true)) {
            return;
        }
        const bool present = REX::W32::GetModuleHandleW(L"OStim.dll") != nullptr;
        g_loaded.store(present, std::memory_order_release);
        if (!present) {
            return;
        }

        if (auto* data = RE::TESDataHandler::GetSingleton()) {
            g_actorCountFaction = data->LookupForm<RE::TESFaction>(kActorCountFactionId, kPluginName);
            g_excitementFaction = data->LookupForm<RE::TESFaction>(kExcitementFactionId, kPluginName);
        }
        if (auto* modEvents = SKSE::GetModCallbackEventSource()) {
            modEvents->AddEventSink(&g_modEvents);
        }
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_menuEvents);
        }
        Frame::Use(g_pollTick);
        SKSE::log::info("[compat] OStim Standalone (OStim.dll) detected (factions: actorCount={}, excitement={})",
            g_actorCountFaction != nullptr, g_excitementFaction != nullptr);
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (!Loaded()) {
            return;
        }
        if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
            g_eventActive.store(false, std::memory_order_release);
            g_menuActive.store(false, std::memory_order_release);
            SetRunning(false, "game load");
        }
    }

    bool IsSceneRunning()
    {
        return g_sceneRunning.load(std::memory_order_acquire);
    }
}
