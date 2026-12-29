#include "surfaces/lockpicking/Lockpicking.h"

#include "core/Frame.h"
#include "core/HudView.h"
#include "core/MenuShellRules.h"
#include "core/OStim.h"
#include "core/Takeover.h"
#include "surfaces/lockpicking/Model.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>

namespace Lodestar::Lockpicking
{
    namespace
    {
        constexpr RE::FormID kLockpickFormId = 0x0000000A;
        constexpr RE::FormID kSkeletonKeyFormId = 0x0003A070;

        // Click-through overlay drawn while LockpickingMenu is open so native analog mouse/keyboard/gamepad
        // lockpicking input flows straight into RE::LockpickingMenu with zero latency.
        Core::HudView g_view{ "lockpicking", { .fullscreen = true, .clickThrough = true }, 30'000 };
        Core::Shadow  g_shadow{ RE::LockpickingMenu::MENU_NAME };

        std::mutex                   g_lock;
        bool                         g_open = false;
        bool                         g_shown = false;
        bool                         g_hasSent = false;
        Model::QuantizedFrame        g_lastSent{};
        Model::PickDamageTracker     g_damageTracker{};
        std::chrono::steady_clock::time_point g_lastTick{};
        bool                         g_hasLastTick = false;
        bool                         g_loggedOpen = false;
        bool                         g_loggedAnimDone = false;
        bool                         g_loggedLockMoved = false;
        bool                         g_lastStraining = false;
        std::uint32_t                g_lastLoggedBroken = 0;
        bool                         g_lastLoggedUnlocked = false;
        int                          g_strainLogCount = 0;
        std::string                  g_targetName;
        std::int32_t                 g_difficultyLevel = 2;
        Core::Json                   g_perks = Core::Json::array();
        float                        g_maxBreakSeconds = 0.55f;
        RE::TESBoundObject*          g_lockpickForm = nullptr;
        RE::TESBoundObject*          g_skeletonKeyForm = nullptr;
        bool                         g_hasSkeletonKey = false;
        std::int32_t                 g_cachedPicks = 0;
        std::uint32_t                g_cachedBrokenPicks = 0;
        bool                         g_needsInventoryRefresh = false;

        bool IsSequenceActive(const RE::NiControllerSequence* a_seq)
        {
            if (!a_seq) {
                return false;
            }
            const auto st = a_seq->state.get();
            return st == RE::NiControllerSequence::AnimState::kAnimating ||
                   st == RE::NiControllerSequence::AnimState::kEaseIn;
        }

        std::atomic_bool             g_enabled{ false };
        std::atomic_bool             g_showDegrees{ true };
        std::atomic_bool             g_hide3D{ true };
        std::uint64_t                g_openSerial = 0;

        bool HasMenuAboveLockpicking(RE::UI* a_ui, const RE::IMenu* a_own)
        {
            if (!a_ui) {
                return false;
            }
            for (const auto& [name, entry] : a_ui->menuMap) {
                const std::string_view menu = name.c_str() ? name.c_str() : "";
                if (!entry.menu || menu == RE::LockpickingMenu::MENU_NAME || !a_ui->IsMenuOpen(menu)) {
                    continue;
                }
                if (!Core::MenuShellRules::TakesInput(menu, entry.menu->menuFlags.underlying(),
                        static_cast<std::uint32_t>(entry.menu->inputContext.underlying()))) {
                    continue;
                }
                if (a_own && !Core::MenuShellRules::IsStrictlyAbove(a_own->depthPriority, a_own->Modal(),
                        entry.menu->depthPriority, entry.menu->Modal())) {
                    continue;
                }
                return true;
            }
            return false;
        }

        class Ticker final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override;
        };
        Ticker g_ticker;

        // Cull only leaf BSGeometry meshes so parent NiNodes and their NiControllerManagers
        // (lockIntro, lockRotate, pickIntro, pickDamage, pickBreak) keep updating natively.
        void CullGeometryOnly(RE::NiAVObject* a_obj, bool a_culled)
        {
            if (!a_obj) {
                return;
            }
            if (a_obj->AsGeometry()) {
                a_obj->SetAppCulled(a_culled);
                return;
            }
            a_obj->SetAppCulled(false);
            if (auto* node = a_obj->AsNode()) {
                for (const auto& child : node->GetChildren()) {
                    if (child) {
                        CullGeometryOnly(child.get(), a_culled);
                    }
                }
            }
        }

        void Set3DNodesCulled(RE::LockpickingMenu* a_menu, bool a_culled)
        {
            if (!a_menu) {
                return;
            }
            auto& data = a_menu->GetRuntimeData();
            auto  cullControllerTarget = [a_culled](RE::NiControllerManager* a_ctrl) {
                if (!a_ctrl) {
                    return;
                }
                if (auto* target = a_ctrl->target) {
                    if (auto* av = netimmerse_cast<RE::NiAVObject*>(target)) {
                        CullGeometryOnly(av, a_culled);
                    }
                }
            };
            cullControllerTarget(data.lockController);
            cullControllerTarget(data.pickController);
        }

        std::int32_t CountCachedItem(RE::PlayerCharacter* a_player, RE::TESBoundObject*& a_cache, RE::FormID a_id)
        {
            if (!a_player) {
                return 0;
            }
            if (!a_cache) {
                a_cache = RE::TESForm::LookupByID<RE::TESBoundObject>(a_id);
            }
            return a_cache ? a_player->GetItemCount(a_cache) : 0;
        }

        Core::Json ActiveLockpickingPerks(RE::PlayerCharacter* a_player)
        {
            Core::Json out = Core::Json::array();
            if (!a_player) {
                return out;
            }
            auto* avList = RE::ActorValueList::GetSingleton();
            auto* info = avList ? avList->GetActorValueInfo(RE::ActorValue::kLockpicking) : nullptr;
            if (!info || !info->perkTree) {
                return out;
            }
            std::vector<RE::BGSSkillPerkTreeNode*> stack{ info->perkTree };
            std::vector<RE::BGSSkillPerkTreeNode*> seen;
            while (!stack.empty()) {
                auto* node = stack.back();
                stack.pop_back();
                if (!node || std::ranges::find(seen, node) != seen.end()) {
                    continue;
                }
                seen.push_back(node);
                if (auto* perk = node->perk) {
                    // Walk perk rank chain to show the highest owned rank on this node.
                    RE::BGSPerk* owned = nullptr;
                    for (auto* p = perk; p; p = p->nextPerk) {
                        if (a_player->HasPerk(p)) {
                            owned = p;
                        }
                    }
                    if (owned) {
                        const char* name = owned->GetName();
                        if (name && *name) {
                            out.push_back(name);
                        }
                    }
                }
                for (auto* child : node->children) {
                    if (child) {
                        stack.push_back(child);
                    }
                }
            }
            return out;
        }

        void RefreshStaticContext()
        {
            g_targetName.clear();
            if (const auto target = RE::LockpickingMenu::GetTargetReference()) {
                if (const char* name = target->GetDisplayFullName(); name && *name) {
                    g_targetName = name;
                } else if (const auto* base = target->GetBaseObject()) {
                    if (const char* bname = base->GetName(); bname && *bname) {
                        g_targetName = bname;
                    }
                }
            }
            g_difficultyLevel = RE::LockpickingMenu::GetCurrentLockDifficulty();

            g_maxBreakSeconds = 0.55f;
            auto tryBreakSetting = [](const RE::Setting* a_s) {
                if (!a_s) {
                    return false;
                }
                const float v = a_s->GetFloat();
                if (std::isfinite(v) && v > 0.05f && v < 30.0f) {
                    g_maxBreakSeconds = v;
                    return true;
                }
                return false;
            };
            bool foundSetting = false;
            if (auto* ini = RE::INISettingCollection::GetSingleton()) {
                foundSetting = tryBreakSetting(ini->GetSetting("fPickBreakSeconds:Interface")) ||
                               tryBreakSetting(ini->GetSetting("fPickBreakSeconds:Gameplay")) ||
                               tryBreakSetting(ini->GetSetting("fPickBreakSeconds"));
            }
            if (!foundSetting) {
                if (auto* gmst = RE::GameSettingCollection::GetSingleton()) {
                    tryBreakSetting(gmst->GetSetting("fPickBreakSeconds"));
                }
            }

            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                g_perks = ActiveLockpickingPerks(player);
                g_hasSkeletonKey = CountCachedItem(player, g_skeletonKeyForm, kSkeletonKeyFormId) > 0;
                g_cachedPicks = CountCachedItem(player, g_lockpickForm, kLockpickFormId);
            } else {
                g_perks = Core::Json::array();
                g_hasSkeletonKey = false;
                g_cachedPicks = 0;
            }
            g_cachedBrokenPicks = 0;
            g_needsInventoryRefresh = false;
        }

        void PushFrame(bool a_force)
        {
            auto* ui = RE::UI::GetSingleton();
            auto  menuPtr = ui ? ui->GetMenu<RE::LockpickingMenu>() : nullptr;
            if (!menuPtr) {
                return;
            }
            // Hide the opaque painted overlay whenever ToggleMenus (`tm`) is hiding UI or another interactive
            // menu (e.g. MessageBox, Console, Journal) is stacked above LockpickingMenu.
            if (!Core::Host::MenusShowing() || HasMenuAboveLockpicking(ui, menuPtr.get())) {
                if (g_shown) {
                    g_view.Hide();
                    g_shown = false;
                    g_hasSent = false;
                }
                g_needsInventoryRefresh = true;
                if (!Core::Host::MenusShowing()) {
                    Set3DNodesCulled(menuPtr.get(), false);
                }
                return;
            }
            if (!g_view.Ready()) {
                g_view.Wake();
                return;
            }

            const bool hide3D = g_hide3D.load();
            if (hide3D) {
                Set3DNodesCulled(menuPtr.get(), true);
            }
            g_shadow.HideAgain();

            const auto& data = menuPtr->GetRuntimeData();
            auto*       player = RE::PlayerCharacter::GetSingleton();
            if (g_needsInventoryRefresh) {
                g_needsInventoryRefresh = false;
                g_cachedBrokenPicks = data.numBrokenPicks;
                g_hasSkeletonKey = CountCachedItem(player, g_skeletonKeyForm, kSkeletonKeyFormId) > 0;
                g_cachedPicks = CountCachedItem(player, g_lockpickForm, kLockpickFormId);
            } else if (data.numBrokenPicks != g_cachedBrokenPicks) {
                g_cachedBrokenPicks = data.numBrokenPicks;
                g_cachedPicks = CountCachedItem(player, g_lockpickForm, kLockpickFormId);
            }
            const bool skeletonKey = g_hasSkeletonKey;
            const auto picks = g_cachedPicks;

            int    skill = 15;
            double xpProgress = 0.0;
            if (player) {
                if (const auto* av = player->AsActorValueOwner()) {
                    skill = static_cast<int>(std::floor(av->GetActorValue(RE::ActorValue::kLockpicking) + 0.001f));
                }
                if (const auto* skills = player->GetInfoRuntimeData().skills; skills && skills->data) {
                    constexpr auto idx = static_cast<std::size_t>(RE::ActorValue::kLockpicking) - static_cast<std::size_t>(RE::ActorValue::kOneHanded);
                    if constexpr (idx < std::size(skills->data->skills)) {
                        const auto& s = skills->data->skills[idx];
                        if (s.levelThreshold > 0.0f) {
                            xpProgress = std::clamp(static_cast<double>(s.xp) / static_cast<double>(s.levelThreshold), 0.0, 1.0);
                        }
                    }
                }
            }

            const auto now = std::chrono::steady_clock::now();
            const double dtSec = g_hasLastTick
                                     ? std::chrono::duration<double>(now - g_lastTick).count()
                                     : 0.0;
            g_lastTick = now;
            g_hasLastTick = true;

            const double pickDeg = Model::ClampPickAngle(data.pickAngle);
            double       lockDeg = Model::ClampLockAngle(data.lockAngle);
            if (lockDeg < 0.1 && data.init3DElements && data.lockRotate &&
                data.currentLockSequence == data.lockRotate && data.lockRotate->endKeyTime > 0.01f &&
                data.lockKeyTime > 0.001f && data.lockKeyTime < 1000.0f) {
                const double ratio = std::clamp(
                    static_cast<double>(data.lockKeyTime) / static_cast<double>(data.lockRotate->endKeyTime), 0.0, 1.0);
                lockDeg = std::round(ratio * 90.0 * 10.0) / 10.0;
            }
            const bool unlocked = data.menuCleared || lockDeg >= 89.0;
            const bool inIntro = IsSequenceActive(data.pickIntro);
            const bool inBreakAnim = IsSequenceActive(data.pickBreak);
            const bool soundValid = data.pickTensionSound.IsValid();
            const bool tensionPlaying = soundValid &&
                                        data.pickTensionSound.state.get() == RE::BSSoundHandle::AssumedState::kPlaying;

            const auto dmg = g_damageTracker.Update({
                .pickBreakSeconds = data.pickBreakSeconds,
                .fallbackMaxBreakSec = g_maxBreakSeconds,
                .dtSeconds = dtSec,
                .lockDeg = lockDeg,
                .brokenCount = data.numBrokenPicks,
                .init3D = data.init3DElements,
                .inIntro = inIntro,
                .inBreakAnim = inBreakAnim,
                .turningLock = data.unk10A,
                .tensionSound = tensionPlaying,
                .skeletonKey = skeletonKey,
                .unlocked = unlocked,
            });
            const double stress = dmg.stress;
            const bool   straining = dmg.straining;

            auto logTelemetry = [&](const char* a_tag) {
                SKSE::log::debug(
                    "[lockpicking] {}: init3D={} anim={} u10A={} pick={:.1f} lock={:.1f} dmgAng={:.1f} "
                    "brkSec={:.3f} u0F8={:.3f} snd(v={},st={}) brk={} clr={} -> strain={} stress={:.2f}",
                    a_tag, data.init3DElements, data.animating, data.unk10A, data.pickAngle, data.lockAngle,
                    data.damagePickAngle, data.pickBreakSeconds, data.unk0F8, soundValid,
                    static_cast<int>(data.pickTensionSound.state.get()), data.numBrokenPicks, data.menuCleared,
                    straining, stress);
            };
            if (!g_loggedOpen && data.init3DElements) {
                g_loggedOpen = true;
                logTelemetry("ready");
            }
            if (g_loggedOpen && !g_loggedAnimDone && !data.animating) {
                g_loggedAnimDone = true;
                logTelemetry("intro-done");
            }
            if (data.init3DElements && !g_loggedLockMoved && std::abs(data.lockAngle) > 0.5f) {
                g_loggedLockMoved = true;
                logTelemetry("lock-moved");
            }
            if (straining != g_lastStraining) {
                g_lastStraining = straining;
                if (g_strainLogCount < 8) {
                    ++g_strainLogCount;
                    logTelemetry(straining ? "strain-start" : "strain-stop");
                }
            }
            if (data.numBrokenPicks != g_lastLoggedBroken) {
                g_lastLoggedBroken = data.numBrokenPicks;
                logTelemetry("pick-broken");
            }
            if (unlocked && !g_lastLoggedUnlocked) {
                g_lastLoggedUnlocked = true;
                logTelemetry("unlocked");
            }

            auto*      input = RE::BSInputDeviceManager::GetSingleton();
            const bool gamepad = input && input->IsGamepadEnabled();
            const bool showDegrees = g_showDegrees.load();

            const auto q = Model::Quantize(pickDeg, lockDeg, stress, straining, picks, data.numBrokenPicks, unlocked,
                data.isLockpickingCrime, skeletonKey, skill, xpProgress, gamepad, showDegrees, hide3D);

            if (!a_force && g_shown && g_hasSent && q == g_lastSent) {
                return;
            }
            g_lastSent = q;
            g_hasSent = true;

            const auto diff = Model::DifficultyOf(g_difficultyLevel);
            Core::Json payload{
                { "target", g_targetName },
                { "difficulty", diff.id },
                { "difficultyLabel", diff.label },
                { "gem", diff.gem },
                { "pickAngle", pickDeg },
                { "lockAngle", lockDeg },
                { "stress", stress },
                { "straining", straining },
                { "stressLabel", Model::StressLabel(stress, straining, lockDeg, skeletonKey, unlocked) },
                { "picks", picks },
                { "broken", data.numBrokenPicks },
                { "skeletonKey", skeletonKey },
                { "unlocked", unlocked },
                { "crime", data.isLockpickingCrime },
                { "skill", skill },
                { "xp", std::round(xpProgress * 1000.0) / 1000.0 },
                { "perks", g_perks },
                { "gamepad", gamepad },
                { "showDegrees", showDegrees },
                { "hide3D", hide3D },
            };

            const std::string text = payload.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
            if (g_view.Show("lockpicking", text)) {
                g_shown = true;
            }
        }

        void Ticker::OnFrame()
        {
            const std::scoped_lock lock{ g_lock };
            if (!g_open) {
                return;
            }
            PushFrame(false);
        }

        void OnPageReady()
        {
            const std::scoped_lock lock{ g_lock };
            if (g_enabled.load() && g_open) {
                PushFrame(true);
            }
        }

        void OnMenusHidden(bool a_hidden)
        {
            const std::scoped_lock lock{ g_lock };
            if (!g_enabled.load() || !g_open) {
                return;
            }
            if (a_hidden) {
                if (g_shown) {
                    g_view.Hide();
                    g_shown = false;
                    g_hasSent = false;
                }
                if (auto* ui = RE::UI::GetSingleton()) {
                    if (auto menu = ui->GetMenu<RE::LockpickingMenu>()) {
                        Set3DNodesCulled(menu.get(), false);
                    }
                }
            } else {
                PushFrame(true);
            }
        }

        class MenuWatcher final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event || a_event->menuName != RE::LockpickingMenu::MENU_NAME) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const bool opening = a_event->opening;
                SKSE::GetTaskInterface()->AddTask([opening] {
                    const std::scoped_lock lock{ g_lock };
                    if (!g_enabled.load()) {
                        return;
                    }
                    auto* ui = RE::UI::GetSingleton();
                    if (opening) {
                        if (Core::OStim::IsSceneRunning() || !ui || !ui->IsMenuOpen(RE::LockpickingMenu::MENU_NAME)) {
                            return;
                        }
                        g_open = true;
                        const auto serial = ++g_openSerial;
                        g_hasSent = false;
                        g_hasLastTick = false;
                        g_damageTracker.Reset();
                        g_loggedOpen = false;
                        g_loggedAnimDone = false;
                        g_loggedLockMoved = false;
                        g_lastStraining = false;
                        g_lastLoggedBroken = 0;
                        g_lastLoggedUnlocked = false;
                        g_strainLogCount = 0;
                        RefreshStaticContext();
                        SKSE::log::debug("[lockpicking] menu opened: target='{}' diff={} maxBreakSec={:.3f} hide3D={}",
                            g_targetName, g_difficultyLevel, g_maxBreakSeconds, g_hide3D.load());
                        Core::Frame::Use(g_ticker);
                        PushFrame(true);
                        if (!g_view.Ready()) {
                            Core::Frame::After(std::chrono::seconds(5), [serial] {
                                const std::scoped_lock inner{ g_lock };
                                if (!g_enabled.load() || !g_open || g_openSerial != serial || g_view.Ready()) {
                                    return;
                                }
                                SKSE::log::warn("[lockpicking] the page is not ready five seconds on: revealing the game's own Lockpicking Menu");
                                g_shadow.Reveal();
                                if (auto* innerUi = RE::UI::GetSingleton()) {
                                    if (auto menu = innerUi->GetMenu<RE::LockpickingMenu>()) {
                                        Set3DNodesCulled(menu.get(), false);
                                    }
                                }
                            });
                        }
                    } else {
                        g_open = false;
                        g_hasSent = false;
                        g_hasLastTick = false;
                        g_damageTracker.Reset();
                        SKSE::log::debug("[lockpicking] menu closed");
                        Core::Frame::Unuse(g_ticker);
                        if (g_shown) {
                            g_view.Hide();
                            g_shown = false;
                        }
                    }
                });
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        MenuWatcher g_watcher;

        bool Wants(RE::IMenu&)
        {
            return !Core::OStim::IsSceneRunning();
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        class LockpickingSurface final : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "lockpicking"; }

            Core::Json Defaults() const override
            {
                return {
                    { "showDegrees", true },
                    { "hide3D", true },
                };
            }

            Core::Json Panel() const override
            {
                return {
                    { "title", "Lockpicking" },
                    { "fields", Core::Json::array({
                        { { "key", "showDegrees" }, { "label", "Show degree markings" } },
                        { { "key", "hide3D" }, { "label", "Use Lodestar painted lock" } },
                    }) },
                };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[lockpicking] not on VR");
                    return false;
                }
                Configure(a_settings);
                g_view.OnReadyDo(&OnPageReady);
                g_view.OnMenusHiddenDo(&OnMenusHidden);
                if (!g_view.Create()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    return false;
                }
                g_enabled = true;
                if (auto* ui = RE::UI::GetSingleton()) {
                    ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_watcher);
                }
                return true;
            }

            void Disable() override
            {
                g_enabled = false;
                Core::Frame::Unuse(g_ticker);
                if (auto* ui = RE::UI::GetSingleton()) {
                    ui->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_watcher);
                    if (auto menu = ui->GetMenu<RE::LockpickingMenu>()) {
                        Set3DNodesCulled(menu.get(), false);
                    }
                }
                {
                    const std::scoped_lock lock{ g_lock };
                    g_open = false;
                    g_hasSent = false;
                    if (g_shown) {
                        g_view.Hide();
                        g_shown = false;
                    }
                }
                g_shadow.Remove();
            }

            void Configure(const Core::Json& a_settings) override
            {
                const bool showDeg = a_settings.value("showDegrees", true);
                const bool hide3D = a_settings.value("hide3D", true);
                g_showDegrees = showDeg;
                g_hide3D = hide3D;
                const std::scoped_lock lock{ g_lock };
                if (g_open) {
                    if (auto* ui = RE::UI::GetSingleton()) {
                        if (auto menu = ui->GetMenu<RE::LockpickingMenu>()) {
                            Set3DNodesCulled(menu.get(), hide3D);
                        }
                    }
                    PushFrame(true);
                }
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<LockpickingSurface>();
    }
}
