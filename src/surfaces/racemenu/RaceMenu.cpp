#include "surfaces/racemenu/RaceMenu.h"

#include "core/Clipboard.h"
#include "core/Frame.h"
#include "core/MenuShell.h"
#include "core/Takeover.h"
#include "surfaces/racemenu/Film.h"
#include "surfaces/racemenu/HeadLookRules.h"
#include "surfaces/racemenu/Model.h"
#include "surfaces/racemenu/PresetRules.h"
#include "surfaces/racemenu/Presets.h"
#include "surfaces/racemenu/Sculpt.h"

#include <atomic>

// The character menu's core (docs/contracts/racemenu.md): the page in front of the RaceSex Menu, the model it
// draws from, and every edit but Presets' and Sculpt's. How each edit is done is the film's own way of doing it,
// as researched from its ActionScript, skee's source and RaceMenu's scripts. Every film and CharGen call runs on
// the UI thread (Film::OnUI); the page's messages come on the game thread and are posted there.
namespace Lodestar::RaceMenu
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void       Close() override;
        };

        Core::Shadow    g_shadow{ RE::RaceSexMenu::MENU_NAME };
        Client          g_client;
        Core::MenuShell g_shell{ "racemenu", g_shadow, g_client, Core::MenuShell::Pad::kActions };

        // Forward declarations for hooks installed before state globals.
        std::atomic_bool g_open{ false };
        std::atomic_bool g_holdStillActive{ false };
        std::atomic<int> g_freezeGraceFrames{ 0 };
        void             EnforceTurnFrame();

        // RaceSexMenu::AdvanceMovie hook: keep the shadowed racesex_menu.swf hidden on every frame before
        // Scaleform renders it (while Sculpt is not active), so the old RaceMenu UI never flashes on open,
        // when closing Console after showracemenu, or while the hibernated Lodestar view wakes up. Also
        // re-asserts Lodestar's root rotation each frame so actor/anim ticks cannot snap back during RMB turn.
        constexpr std::size_t kAdvanceMovie = 0x5;
        void                  AdvanceThunk(RE::RaceSexMenu* a_this, float a_interval, std::uint32_t a_currentTime);
        REL::Relocation<decltype(&AdvanceThunk)> g_advance;
        bool                                     g_advanceHooked = false;

        void AdvanceThunk(RE::RaceSexMenu* a_this, float a_interval, std::uint32_t a_currentTime)
        {
            g_advance(a_this, a_interval, a_currentTime);
            if (a_this && a_this->uiMovie && g_shadow.Hidden() && !g_shadow.HeldShown()) {
                RE::GFxValue visible;
                if (a_this->uiMovie->GetVariable(&visible, "_root._visible") && visible.IsBool() && visible.GetBool()) {
                    a_this->uiMovie->SetVariable("_root._visible", RE::GFxValue{ false });
                }
            }
            if (g_open.load(std::memory_order_relaxed)) {
                EnforceTurnFrame();
            }
        }

        void HookAdvanceMovie()
        {
            if (g_advanceHooked || REL::Module::IsVR()) {
                return;
            }
            REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_RaceSexMenu[0] };
            g_advance = vtable.write_vfunc(kAdvanceMovie, AdvanceThunk);
            g_advanceHooked = true;
            SKSE::log::info("[racemenu] AdvanceMovie hook installed");
        }

        // RaceSexMenu::CanProcess (MenuEventHandler vtable[1] slot 1): drop raw engine mouse/button/thumbstick
        // input while the shadowed vanilla RaceMenu is hidden so dragging Lodestar sliders cannot tilt or turn
        // the character underneath. Sculpt mode sets HeldShown() and keeps native input.
        constexpr std::size_t kCanProcess = 0x1;
        bool                  CanProcessThunk(RE::MenuEventHandler* a_this, RE::InputEvent* a_event);
        REL::Relocation<decltype(&CanProcessThunk)> g_canProcess;
        bool                                        g_canProcessHooked = false;

        bool CanProcessThunk(RE::MenuEventHandler* a_this, RE::InputEvent* a_event)
        {
            if (g_shadow.Hidden() && !g_shadow.HeldShown()) {
                return false;
            }
            return g_canProcess(a_this, a_event);
        }

        void HookInput()
        {
            if (g_canProcessHooked || REL::Module::IsVR()) {
                return;
            }
            REL::Relocation<std::uintptr_t> handlerVtable{ RE::VTABLE_RaceSexMenu[1] };
            g_canProcess = handlerVtable.write_vfunc(kCanProcess, CanProcessThunk);
            g_canProcessHooked = true;
            SKSE::log::info("[racemenu] RaceSexMenu CanProcess hook installed");
        }

        // PlayerCharacter::UpdateAnimation (vtable[0] slot 0x7D): truly freeze the player's animation graph
        // while Hold Still is active so breathing/swaying/OAR idles stop. Only reads atomics (actor update thread).
        constexpr std::size_t kUpdateAnimation = 0x7D;
        void                  UpdateAnimationThunk(RE::Actor* a_this, float a_delta);
        REL::Relocation<decltype(&UpdateAnimationThunk)> g_updateAnimation;
        bool                                             g_updateAnimationHooked = false;

        void UpdateAnimationThunk(RE::Actor* a_this, float a_delta)
        {
            if (g_open.load(std::memory_order_relaxed) && g_holdStillActive.load(std::memory_order_relaxed) &&
                a_this == RE::PlayerCharacter::GetSingleton()) {
                if (g_freezeGraceFrames.load(std::memory_order_relaxed) > 0) {
                    g_freezeGraceFrames.fetch_sub(1, std::memory_order_relaxed);
                } else {
                    a_this->GetActorRuntimeData().boolFlags.reset(RE::Actor::BOOL_FLAGS::kShouldAnimGraphUpdate);
                    return;
                }
            }
            g_updateAnimation(a_this, a_delta);
        }

        void HookUpdateAnimation()
        {
            if (g_updateAnimationHooked || REL::Module::IsVR()) {
                return;
            }
            REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_PlayerCharacter[0] };
            g_updateAnimation = vtable.write_vfunc(kUpdateAnimation, UpdateAnimationThunk);
            g_updateAnimationHooked = true;
            SKSE::log::info("[racemenu] PlayerCharacter UpdateAnimation hook installed");
        }

        // Ahead of MenuControls in BSInputDeviceManager: while Lodestar's RaceMenu page owns UI mode over
        // the hidden vanilla RaceSex Menu, strip UserEvent names from mouse button/wheel events so external
        // camera/zoom handlers cannot fight RMB turn or wheel zoom. Magelight reads raw button IDCodes.
        class MouseGuard final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_events || !g_open.load(std::memory_order_relaxed) || !g_shadow.Hidden() || g_shadow.HeldShown()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                bool asked = false;
                for (auto* event = *a_events; event; event = event->next) {
                    auto* button = event->GetDevice() == RE::INPUT_DEVICE::kMouse ? event->AsButtonEvent() : nullptr;
                    if (!button) {
                        continue;
                    }
                    if (!asked) {
                        asked = true;
                        const auto* api = Core::Host::Api();
                        if (!api || api->GetUIModeOwner() != Core::Host::Id()) {
                            break;
                        }
                    }
                    static const RE::BSFixedString kNoName{ "" };
                    button->SetUserEvent(kNoName);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        MouseGuard g_mouse;

        // ---- State kept between the page's messages. UI thread unless said otherwise. ----

        // The model as last sent, for show (read on other threads: g_lock) and for finding entries again.
        std::mutex   g_lock;
        Core::Json   g_model = Core::Json::object();
        Model::Index g_index;

        std::uint64_t     g_shape = 0;          // the film's lists' shape when the model was last read
        Clock::time_point g_shapeChanged;       // when the shape last changed
        Clock::time_point g_pendingSince;       // when mod sliders were last expected anew (open, race, sex, load)
        bool              g_pending = true;
        std::vector<std::function<void()>> g_afterSettle;  // tasks waiting for the lists to settle

        // The stage as the page has it.
        Core::Json g_stage = Core::Json::object();

        // The player's turn: the rotation when the menu opened, and how far it is turned since, in degrees.
        std::array<float, 9> g_rotation0{};
        bool                 g_rotationRead = false;
        double               g_turned = 0.0;

        // Independent head look state (UI thread). Uses native AIProcess headtracking normally, and direct
        // neck/head bone rotation while Hold Still freezes the animation graph.
        HeadLookRules::HeadLookState g_headLook{};
        bool                         g_headActive = false;
        struct FrozenBones
        {
            const void*                  rootTag = nullptr;
            bool                         hasNeck = false;
            bool                         hasHead = false;
            RE::NiMatrix3                neckBase{};
            RE::NiMatrix3                headBase{};
            HeadLookRules::HeadLookState origin{};
        };
        std::optional<FrozenBones> g_frozenBones;

        void ApplyHeadLook();
        void ApplyFrozenHeadLook();
        void ClearHeadtrackTarget();
        void ResetHeadLookState(bool a_clearTarget = true);

        // The free part of the screen to centre the character in.
        double     g_frameLeft = 0.0;
        double     g_frameRight = 1.0;

        // When each slider or colour last sent its mod event while dragged, for the film's 100 ms rate.
        std::map<std::string, Clock::time_point> g_lastEvent;

        Send Sender()
        {
            return [](const Core::Json& a_message) {
                // MenuShell::Update is the game thread's; the UI task queue runs on the main thread too, between
                // frames, but the shell's lock guards it either way.
                g_shell.Update(a_message);
            };
        }

        // ---- Reading the film ----

        // The film's item list entry for a control or layer, found again: the index is checked against the
        // entry's sliderID, and the list searched when it moved (a rebuild gives mod sliders new places and ids).
        RE::GFxValue EntryOf(const Model::Control& a_control)
        {
            const auto entries = Film::Member(Film::Get(std::string{ Film::kPanels } + ".itemList"), "_entryList");
            RE::GFxValue entry;
            if (entries.IsArray() && entries.GetElement(a_control.entry, &entry) && Film::Number(entry, "sliderID", -2) == a_control.sliderId &&
                Film::Text(entry, "callbackName") == a_control.callback) {
                return entry;
            }
            for (auto& one : Film::Elements(entries)) {
                if (Film::Number(one, "type") == 2 && Film::Number(one, "sliderID", -2) == a_control.sliderId && Film::Text(one, "callbackName") == a_control.callback) {
                    return one;
                }
            }
            return {};
        }

        RE::GFxValue EntryOf(const Model::Layer& a_layer)
        {
            const auto entries = Film::Member(Film::Get(std::string{ Film::kPanels } + ".itemList"), "_entryList");
            RE::GFxValue entry;
            if (entries.IsArray() && entries.GetElement(a_layer.entry, &entry) && Film::Number(entry, "type") == a_layer.type &&
                Film::Number(entry, "tintIndex") == a_layer.tintIndex) {
                return entry;
            }
            for (auto& one : Film::Elements(entries)) {
                if (Film::Number(one, "type") == a_layer.type && Film::Number(one, "tintIndex") == a_layer.tintIndex) {
                    return one;
                }
            }
            return {};
        }

        // The model read anew and sent.
        void SendModel()
        {
            Model::Index index;
            auto         model = Model::Read(index, g_stage, g_pending);
            const auto   available = Film::Get(std::string{ Film::kCharGen } + ".bEnableSculpting");
            const auto   exports = Film::Get(std::string{ Film::kCharGen } + ".bEnableHeadExport");
            model["sculpt"] = { { "available", available.IsBool() ? available.GetBool() : !Film::Get(Film::kCharGen).IsUndefined() },
                { "export", exports.IsBool() && exports.GetBool() } };
            {
                const std::scoped_lock lock{ g_lock };
                static std::uint32_t   serial = 0;
                model["serial"] = ++serial;
                g_model = model;
            }
            g_index = std::move(index);
            SKSE::log::debug("[racemenu] model: {} tabs, {} controls, {} layers, {} races{}", model["tabs"].size(), model["controls"].size(),
                model["layers"].size(), model["races"].size(), g_pending ? ", mod sliders still expected" : "");
            Sender()({ { "model", std::move(model) } });
        }

        // Mod sliders are expected anew: after an open, a race or sex change, a preset load.
        void ExpectSliders()
        {
            g_pending = true;
            g_pendingSince = Clock::now();
        }

        void PinBlink();  // Hold still's, below

        void CenterSoon();

        // Where Lodestar last put the camera this opening, and how far that was from where the game had it: the
        // game's own moves (the opening swing, a zoom, a race) put it somewhere else, and the offset starts again.
        bool              g_placed = false;
        RE::NiPoint3      g_placedAt;
        RE::NiPoint3      g_applied;
        RE::NiPoint3      g_lastSeen;  // the camera at the last look, to tell when it has come to rest
        int               g_looks = 0;
        int               g_stillCount = 0;
        bool              g_centering = false;
        std::uint32_t     g_centerGen = 0;
        Clock::time_point g_centerStart{};

        std::optional<double> g_targetWeight;  // exact integer weight [0, 100] from slider or preset

        constexpr float kMostPan = 120.0f;  // units sideways from where the game has the camera, at most
        constexpr float kStillEpsilon = 0.05f;
        constexpr int   kStillNeeded = 4;
        constexpr int   kMaxLooks = 90;
        constexpr auto  kMinCenterWait = std::chrono::milliseconds(180);

        bool ReadCamera(RE::NiPoint3& a_out);

        void SetCamera(const RE::NiPoint3& a_at)
        {
            auto* movie = Film::Movie();
            if (!movie) {
                return;
            }
            RE::GFxValue where;
            movie->CreateObject(&where);
            where.SetMember("x", RE::GFxValue{ static_cast<double>(a_at.x) });
            where.SetMember("y", RE::GFxValue{ static_cast<double>(a_at.y) });
            // SetRaceSexCameraPos({x?, y?, z?}): each member optional, each a Number.
            const std::array<RE::GFxValue, 1> args{ where };
            Film::CharGen("SetRaceSexCameraPos", args);
        }

        // Every 300 ms while the menu is open: the lists are read for their shape, and the page is sent the
        // model when it changed. The lists have settled when their shape has held 900 ms and mod sliders have
        // had their time (RaceMenu's own 500 ms, then Papyrus), or after 8 s whatever they do.
        void Watch()
        {
            if (!g_open || !Film::Movie()) {
                return;
            }
            const auto now = Clock::now();
            const auto shape = Model::Shape();
            const bool changed = shape != g_shape;
            if (changed) {
                g_shape = shape;
                g_shapeChanged = now;
            }
            const bool held = now - g_shapeChanged >= std::chrono::milliseconds(900);
            const bool settled = g_pending && ((held && now - g_pendingSince >= std::chrono::milliseconds(1500)) || now - g_pendingSince >= std::chrono::seconds(8));
            if (settled) {
                g_pending = false;
            }
            if (changed || settled) {
                SendModel();
            }
            g_shadow.HoldShown(Sculpt::Made());
            PinBlink();
            if (g_frozenBones) {
                if (auto* player = RE::PlayerCharacter::GetSingleton(); player && player->Get3D() != g_frozenBones->rootTag) {
                    ApplyFrozenHeadLook();
                }
            }
            if (!g_centering && g_placed) {
                RE::NiPoint3 camNow;
                if (ReadCamera(camNow) && (camNow - g_placedAt).Length() > 1.0f) {
                    CenterSoon();
                }
            }
            if (!g_pending && !g_afterSettle.empty()) {
                auto tasks = std::move(g_afterSettle);
                g_afterSettle.clear();
                for (auto& task : tasks) {
                    task();
                }
            }
        }

        class WatchTick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                const auto now = Clock::now();
                if (now - _last < std::chrono::milliseconds(300)) {
                    return;
                }
                _last = now;
                Film::OnUI(Watch);
            }

        private:
            Clock::time_point _last;
        };
        WatchTick g_watch;

        // RaceMenu's own events, heard as Papyrus hears them: a rebuild starts the wait for mod sliders again.
        class Events final : public RE::BSTEventSink<SKSE::ModCallbackEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
            {
                if (a_event && g_open) {
                    const std::string_view name = a_event->eventName.c_str();
                    if (name == "RSM_Initialized" || name == "RSM_Reinitialized") {
                        Film::OnUI([] { ExpectSliders(); });
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        Events g_events;

        // ---- The camera ----

        bool ReadCamera(RE::NiPoint3& a_out)
        {
            const auto pos = Film::CharGen("GetRaceSexCameraPos");
            if (!pos.IsObject()) {
                return false;
            }
            a_out = { static_cast<float>(Film::Number(pos, "x")), static_cast<float>(Film::Number(pos, "y")), static_cast<float>(Film::Number(pos, "z")) };
            return true;
        }

        // Moves the camera sideways so the character's eyes stand in the middle of the free part of the screen
        // (Lifecast's way: project the eyes, and a point a step to the screen's right of them; the difference is
        // how much of the screen a unit is). Only once the camera has held still for several consecutive samples
        // after a short minimum delay so ZoomPC glides finish before panning.
        void CenterCharacter(std::uint32_t a_gen)
        {
            if (!g_open || a_gen != g_centerGen) {
                if (a_gen == g_centerGen) {
                    g_centering = false;
                }
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* root = player ? player->Get3D() : nullptr;
            auto* camera = RE::Main::WorldRootCamera();
            if (!root || !camera) {
                g_centering = false;
                return;
            }
            auto* eye = root->GetObjectByName("NPCEyeBone");
            if (!eye) {
                eye = root->GetObjectByName("NPC Head [Head]");
            }
            RE::NiPoint3 now;
            if (!eye || !ReadCamera(now)) {
                g_centering = false;
                return;
            }
            if (g_looks == 0) {
                g_lastSeen = now;
                g_stillCount = 0;
                ++g_looks;
                Film::OnUI([a_gen] { Film::OnUI([a_gen] { Film::OnUI([a_gen] { Film::OnUI([a_gen] { CenterCharacter(a_gen); }); }); }); });
                return;
            }
            const float moved = (now - g_lastSeen).Length();
            g_lastSeen = now;
            const bool pastMinWait = (Clock::now() - g_centerStart) >= kMinCenterWait;
            if (moved > kStillEpsilon || !pastMinWait) {
                g_stillCount = 0;
            } else {
                ++g_stillCount;
            }
            if (g_stillCount < kStillNeeded) {
                if (++g_looks < kMaxLooks) {
                    Film::OnUI([a_gen] { Film::OnUI([a_gen] { Film::OnUI([a_gen] { Film::OnUI([a_gen] { CenterCharacter(a_gen); }); }); }); });
                } else {
                    g_centering = false;
                }
                return;
            }
            g_looks = 0;
            g_stillCount = 0;
            g_centering = false;

            const auto& rot = camera->world.rotate;
            const float fx = rot.entry[0][0];
            const float fy = rot.entry[1][0];
            const float length = std::sqrt(fx * fx + fy * fy);
            if (length < 1e-4f) {
                return;
            }
            const RE::NiPoint3 right{ fy / length, -fx / length, 0.0f };
            const auto         at = eye->world.translate;
            constexpr float    kStep = 10.0f;
            float              x1 = 0, x2 = 0, y = 0, z = 0;
            if (!camera->WorldPtToScreenPt3(at, x1, y, z, 1e-5f) || !camera->WorldPtToScreenPt3(at + right * kStep, x2, y, z, 1e-5f)) {
                return;
            }
            const float perUnit = (x2 - x1) / kStep;
            if (std::abs(perUnit) < 1e-6f) {
                return;
            }
            const float target = static_cast<float>((g_frameLeft + g_frameRight) / 2.0);
            const float pan = (x1 - target) / perUnit;

            // Where the game has the camera: ours less what we added, unless the game has moved it since.
            if (!g_placed || (now - g_placedAt).Length() > 0.5f) {
                g_applied = {};
            }
            const RE::NiPoint3 base = now - g_applied;
            RE::NiPoint3       want = g_applied + right * pan;
            want.z = 0.0f;
            if (const float reach = want.Length(); reach > kMostPan) {
                want = want * (kMostPan / reach);
            }
            if ((want - g_applied).Length() < 0.5f) {
                g_placed = true;
                g_placedAt = now;
                return;
            }
            RE::NiPoint3 next = base + want;
            next.z = now.z;
            SetCamera(next);
            g_placed = true;
            g_placedAt = next;
            g_applied = want;
            SKSE::log::debug("[racemenu] camera at rest moved {:.1f} units sideways from the game's place: the eyes stood at {:.3f} of the screen, "
                             "the free part's middle is {:.3f}", want.Length(), x1, target);
        }

        // Centres once the camera has come to rest where the game puts it (an opening, a zoom, a race).
        void CenterSoon()
        {
            const auto gen = ++g_centerGen;
            g_looks = 0;
            g_stillCount = 0;
            g_centering = true;
            g_centerStart = Clock::now();
            Film::OnUI([gen] { CenterCharacter(gen); });
        }

        // ---- Edits ----

        // The film's GameDelegate.call, the way the film calls it, so a hook another mod put on that path still
        // fires (recipe 0.1 A). Falls back on the menu's delegate.
        void GameCall(const char* a_name, std::initializer_list<RE::GFxValue> a_arguments)
        {
            auto* movie = Film::Movie();
            auto  delegate = Film::Get("_global.gfx.io.GameDelegate");
            if (movie && delegate.IsObject()) {
                RE::GFxValue list;
                movie->CreateArray(&list);
                for (const auto& one : a_arguments) {
                    list.PushBack(one);
                }
                const std::array<RE::GFxValue, 2> args{ RE::GFxValue{ a_name }, list };
                RE::GFxValue                      result;
                if (delegate.Invoke("call", &result, args.data(), args.size())) {
                    return;
                }
            }
            Film::Delegate(a_name, std::span<const RE::GFxValue>{ a_arguments.begin(), a_arguments.size() });
        }

        // The film's RSM_SliderChange: at most one each 100 ms for a row while dragged, and the final value always.
        bool EventDue(const std::string& a_key, bool a_final)
        {
            const auto now = Clock::now();
            auto&      last = g_lastEvent[a_key];
            if (!a_final && now - last < std::chrono::milliseconds(100)) {
                return false;
            }
            last = now;
            return true;
        }

        void RefreshList(bool a_full)
        {
            auto list = Film::Get(std::string{ Film::kPanels } + ".itemList");
            Film::Call(list, a_full ? "InvalidateData" : "requestUpdate");
        }

        // set|<id>|<value>|<final>: a control moved (recipe 3.1).
        void SetControl(const std::string& a_id, double a_value, bool a_final)
        {
            const auto found = g_index.controls.find(a_id);
            if (found == g_index.controls.end()) {
                SKSE::log::warn("[racemenu] set: no control {}", a_id);
                return;
            }
            const auto& control = found->second;
            auto        entry = EntryOf(control);
            if (!entry.IsObject()) {
                SKSE::log::warn("[racemenu] set: the film has no entry for {} ({}) any more", a_id, control.callback);
                return;
            }
            const auto low = Film::Number(entry, "sliderMin");
            const auto high = Film::Number(entry, "sliderMax", 1);
            const auto step = Film::Number(entry, "interval", 0);
            auto       value = a_value;
            if (step > 0) {
                value = low + std::round((value - low) / step) * step;
            }
            value = std::clamp(value, low, high);
            const auto sliderId = Film::Number(entry, "sliderID");

            if (control.callback == "ChangeSex") {
                if (!a_final) {
                    return;
                }
                ResetHeadLookState();
                g_rotationRead = false;
                g_turned = 0.0;
                if (g_holdStillActive.load(std::memory_order_relaxed)) {
                    g_freezeGraceFrames.store(4, std::memory_order_release);
                }
                Sculpt::Release(Sender());
                ExpectSliders();
                g_stage["undressed"] = false;
            }
            if (control.callback == "ChangeWeight") {
                const double exact = PresetRules::WeightFromSlider(value, high);
                value = PresetRules::WeightSliderPosition(exact, low, high);
                g_targetWeight = exact;
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    if (auto* base = player->GetActorBase()) {
                        base->weight = static_cast<float>(exact);
                        base->AddChange(RE::TESNPC::ChangeFlags::kBaseData);
                    }
                }
            }
            GameCall(control.callback.c_str(), { RE::GFxValue{ value }, RE::GFxValue{ sliderId } });
            entry.SetMember("position", RE::GFxValue{ value });
            if (EventDue(a_id, a_final)) {
                Film::ModEvent("RSM_SliderChange", control.callback, static_cast<float>(value));
            }
            if (entry.HasMember("internalCallback")) {
                Film::Call(entry, "internalCallback");
            }
            if (a_final) {
                RefreshList(true);
                if (control.callback == "ChangeUndress") {
                    g_stage["undressed"] = value >= 0.5;
                }
            }
        }

        // Plain EditorID extracted from a skee part name ("Name <font>[EditorID]</font>" -> "EditorID").
        std::string ExtractPartEditorId(std::string_view a_raw)
        {
            std::string plain;
            bool        inTag = false;
            for (const char c : a_raw) {
                if (c == '<') {
                    inTag = true;
                } else if (c == '>') {
                    inTag = false;
                } else if (!inTag) {
                    plain.push_back(c);
                }
            }
            while (!plain.empty() && plain.back() == ' ') {
                plain.pop_back();
            }
            if (const auto open = plain.rfind('['); open != std::string::npos && plain.ends_with(']')) {
                return plain.substr(open + 1, plain.size() - open - 2);
            }
            return {};
        }

        bool ApplyFacePart(RE::BGSHeadPart* a_target)
        {
            if (!a_target) {
                return false;
            }
            const char*       edidPtr = a_target->GetFormEditorID();
            const std::string targetEdid = edidPtr ? std::string{ edidPtr } : std::string{};
            bool              updated = false;
            if (!targetEdid.empty()) {
                const auto entries = Film::Member(Film::Get(std::string{ Film::kPanels } + ".itemList"), "_entryList");
                for (auto& entry : Film::Elements(entries)) {
                    if (static_cast<int>(Film::Number(entry, "type", -1)) != 2) {
                        continue;
                    }
                    const auto callback = Film::Text(entry, "callbackName");
                    const auto extra = Film::Member(entry, "extraData");
                    const auto extraType = extra.IsObject() ? static_cast<int>(Film::Number(extra, "type", -1)) : -1;
                    const auto subType = extra.IsObject() ? static_cast<int>(Film::Number(extra, "subType", -1)) : -1;
                    const bool isPart = callback == "ChangeHeadPart" || extraType == 0 || (extraType == 2 && subType == 2);
                    if (!isPart) {
                        continue;
                    }
                    const auto                        sliderId = Film::Number(entry, "sliderID", -1);
                    const std::array<RE::GFxValue, 1> idArg{ RE::GFxValue{ sliderId } };
                    auto                              data = Film::Call(entry, "GetSliderPartData", idArg);
                    auto                              list = Film::Member(data, "parts");
                    if (!list.IsArray()) {
                        data = Film::CharGen("GetSliderPartData", idArg);
                        list = Film::Member(data, "parts");
                    }
                    if (!list.IsArray()) {
                        continue;
                    }
                    const auto parts = Film::Elements(list);
                    for (std::size_t i = 0; i < parts.size(); ++i) {
                        const auto partEdid = ExtractPartEditorId(Film::Text(parts[i], "name"));
                        if (!PresetRules::Detail::EqualsIgnoreCase(partEdid, targetEdid)) {
                            continue;
                        }
                        const auto   rawIdx = Film::Member(parts[i], "index");
                        const double position = rawIdx.IsNumber()
                                                    ? rawIdx.GetNumber() + (extraType == 2 ? 1.0 : 0.0)
                                                    : static_cast<double>(i) + (extraType == 2 ? 1.0 : 0.0);
                        GameCall(callback.c_str(), { RE::GFxValue{ position }, RE::GFxValue{ sliderId } });
                        entry.SetMember("position", RE::GFxValue{ position });
                        Film::ModEvent("RSM_SliderChange", callback, static_cast<float>(position));
                        if (entry.HasMember("internalCallback")) {
                            Film::Call(entry, "internalCallback");
                        }
                        RefreshList(true);
                        SKSE::log::info("[racemenu] preset face part enforced via slider {} ({}): {} (pos {})", sliderId, callback, targetEdid, position);
                        updated = true;
                        break;
                    }
                    if (updated) {
                        break;
                    }
                }
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                if (auto* base = player->GetActorBase()) {
                    if (base->GetHeadPartByType(RE::BGSHeadPart::HeadPartType::kFace) != a_target) {
                        base->ChangeHeadPart(a_target);
                        base->AddChange(RE::TESNPC::ChangeFlags::kFace);
                        SKSE::log::info("[racemenu] preset face part enforced directly: {} ({:#x})", targetEdid, a_target->GetFormID());
                        updated = true;
                    }
                }
            }
            return updated;
        }

        double CurrentExactWeight()
        {
            if (g_targetWeight) {
                return *g_targetWeight;
            }
            const auto entries = Film::Member(Film::Get(std::string{ Film::kPanels } + ".itemList"), "_entryList");
            for (const auto& entry : Film::Elements(entries)) {
                if (static_cast<int>(Film::Number(entry, "type", -1)) == 2 && Film::Text(entry, "callbackName") == "ChangeWeight") {
                    const double high = Film::Number(entry, "sliderMax", 100.0);
                    return PresetRules::WeightFromSlider(Film::Number(entry, "position", 50.0), high);
                }
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                if (auto* base = player->GetActorBase()) {
                    return PresetRules::NormalizeWeight(base->weight);
                }
            }
            return 50.0;
        }

        void ApplyWeight(double a_weight, bool a_callDelegate)
        {
            const double exact = PresetRules::NormalizeWeight(a_weight);
            g_targetWeight = exact;
            if (a_callDelegate) {
                const auto entries = Film::Member(Film::Get(std::string{ Film::kPanels } + ".itemList"), "_entryList");
                for (auto& entry : Film::Elements(entries)) {
                    if (static_cast<int>(Film::Number(entry, "type", -1)) == 2 && Film::Text(entry, "callbackName") == "ChangeWeight") {
                        const double low = Film::Number(entry, "sliderMin", 0.0);
                        const double high = Film::Number(entry, "sliderMax", 100.0);
                        const double sliderId = Film::Number(entry, "sliderID", 0.0);
                        const double sliderPos = PresetRules::WeightSliderPosition(exact, low, high);
                        GameCall("ChangeWeight", { RE::GFxValue{ sliderPos }, RE::GFxValue{ sliderId } });
                        entry.SetMember("position", RE::GFxValue{ sliderPos });
                        Film::ModEvent("RSM_SliderChange", "ChangeWeight", static_cast<float>(sliderPos));
                        if (entry.HasMember("internalCallback")) {
                            Film::Call(entry, "internalCallback");
                        }
                        break;
                    }
                }
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                if (auto* base = player->GetActorBase()) {
                    base->weight = static_cast<float>(exact);
                    base->AddChange(RE::TESNPC::ChangeFlags::kBaseData);
                }
            }
        }

        // The mask index a war paint or dirt colour goes to: the position of the War Paint (7) or Dirt (4) pick
        // slider (recipe 4.1, G8). -1 when nothing is picked.
        double PickedMask(double a_tintType)
        {
            const double pick = a_tintType == 7 ? 7 : a_tintType == 14 ? 4 : -1;
            if (pick < 0) {
                return 0;
            }
            const auto entries = Film::Member(Film::Get(std::string{ Film::kPanels } + ".itemList"), "_entryList");
            for (const auto& one : Film::Elements(entries)) {
                if (Film::Number(one, "type") == 2 && Film::Number(one, "sliderID", -2) == pick) {
                    return Film::Number(one, "position", -1);
                }
            }
            return -1;
        }

        // The film's tint budget: a tint whose alpha goes from none to some takes one of the 15, and back.
        void CountTint(double a_tintType, std::uint32_t a_from, std::uint32_t a_to)
        {
            if (a_tintType == 128) {
                return;
            }
            const bool was = (a_from >> 24) != 0;
            const bool now = (a_to >> 24) != 0;
            if (was == now) {
                return;
            }
            auto* movie = Film::Movie();
            RE::GFxValue count;
            if (movie && movie->GetVariable(&count, "_global.tintCount") && count.IsNumber()) {
                movie->SetVariable("_global.tintCount", RE::GFxValue{ count.GetNumber() + (now ? 1 : -1) });
                auto panels = Film::Get(Film::kPanels);
                Film::Call(panels, "UpdateTintCount");
            }
        }

        std::string Signed(std::uint32_t a_argb)
        {
            return std::to_string(static_cast<std::int32_t>(a_argb));
        }

        // color|<id>|<#AARRGGBB>|<final>: a tint's own colour or a layer's colour (recipe 4.1). The events are sent
        // here and not through the film's requestUpdate, which drops one of two changes close together (G2, G3).
        void SetColor(const std::string& a_id, std::uint32_t a_argb, bool a_final)
        {
            if (const auto layer = g_index.layers.find(a_id); layer != g_index.layers.end()) {
                auto entry = EntryOf(layer->second);
                if (!entry.IsObject()) {
                    return;
                }
                const auto from = static_cast<std::uint32_t>(static_cast<std::int64_t>(Film::Number(entry, "fillColor")) & 0xFFFFFFFF);
                if (layer->second.type == 3) {
                    CountTint(7, from, a_argb);
                }
                entry.SetMember("fillColor", RE::GFxValue{ static_cast<double>(static_cast<std::int32_t>(a_argb)) });
                if (EventDue("color:" + a_id, a_final)) {
                    const auto tintType = layer->second.tintType;
                    const auto number = static_cast<float>(tintType * 1000 + layer->second.tintIndex);
                    Film::ModEvent(tintType >= 256 ? "RSM_OverlayColorChange" : "RSM_TintColorChange", Signed(a_argb), number);
                }
                if (a_final) {
                    RefreshList(false);
                }
                return;
            }
            const auto found = g_index.controls.find(a_id);
            if (found == g_index.controls.end()) {
                return;
            }
            auto entry = EntryOf(found->second);
            if (!entry.IsObject()) {
                return;
            }
            const auto tintType = Film::Number(entry, "tintType", -1);
            const auto from = static_cast<std::uint32_t>(static_cast<std::int64_t>(Film::Number(entry, "fillColor")) & 0xFFFFFFFF);
            double     index = 0;
            if (tintType == 7 || tintType == 14) {
                index = PickedMask(tintType);
                if (index < 0) {
                    SKSE::log::info("[racemenu] {} colour not sent: no mask is picked", tintType == 7 ? "war paint" : "dirt");
                    return;
                }
            }
            CountTint(tintType, from, a_argb);
            entry.SetMember("fillColor", RE::GFxValue{ static_cast<double>(static_cast<std::int32_t>(a_argb)) });
            if (EventDue("color:" + a_id, a_final)) {
                if (tintType == 128) {
                    Film::ModEvent("RSM_HairColorChange", Signed(a_argb), 0.0f);
                } else if (tintType >= 0) {
                    Film::ModEvent("RSM_TintColorChange", Signed(a_argb), static_cast<float>(tintType * 1000 + index));
                }
            }
            if (a_final) {
                RefreshList(false);
            }
        }

        // glow|<id>|<#RRGGBB>|<strength>|<final>: an overlay's glow, its alpha the emissive multiple times ten.
        void SetGlow(const std::string& a_id, std::uint32_t a_rgb, double a_strength, bool a_final)
        {
            const auto layer = g_index.layers.find(a_id);
            if (layer == g_index.layers.end() || layer->second.tintType < 256) {
                return;
            }
            auto entry = EntryOf(layer->second);
            if (!entry.IsObject()) {
                return;
            }
            const auto alpha = static_cast<std::uint32_t>(std::clamp(std::lround(a_strength * 10.0), 0l, 255l));
            const auto argb = (a_rgb & 0xFFFFFF) | (alpha << 24);
            entry.SetMember("glowColor", RE::GFxValue{ static_cast<double>(static_cast<std::int32_t>(argb)) });
            if (EventDue("glow:" + a_id, a_final)) {
                Film::ModEvent("RSM_OverlayGlowColorChange", Signed(argb), static_cast<float>(layer->second.tintType * 1000 + layer->second.tintIndex));
            }
            if (a_final) {
                RefreshList(false);
            }
        }

        // texture|<id>|<index>: a layer's texture from its catalog (recipe 4.2). An overlay's colour and glow are
        // sent again after, as RaceMenu's script resets them with the texture.
        void SetTexture(const std::string& a_id, int a_index)
        {
            const auto layer = g_index.layers.find(a_id);
            if (layer == g_index.layers.end()) {
                return;
            }
            auto entry = EntryOf(layer->second);
            if (!entry.IsObject()) {
                return;
            }
            const auto& known = layer->second;
            const auto  catalog = Model::Catalog(Model::AreaOf(known.listType));
            const bool  overlay = known.tintType >= 256;
            if (!overlay && a_index < 0) {
                // War paint has no "none" texture: the layer is made clear.
                const auto color = static_cast<std::uint32_t>(static_cast<std::int64_t>(Film::Number(entry, "fillColor")) & 0xFFFFFF);
                SetColor(a_id, color, true);
                return;
            }
            const auto at = overlay && a_index < 0 ? 0 : a_index;  // an overlay's none is the catalog's Default
            if (at < 0 || static_cast<std::size_t>(at) >= catalog.size()) {
                return;
            }
            const auto texture = catalog[at]["texture"].get<std::string>();
            const auto stem = [&] {
                const auto slash = texture.find_last_of("\\/");
                auto       name = slash == std::string::npos ? texture : texture.substr(slash + 1);
                if (const auto bar = name.find('|'); bar != std::string::npos) {
                    name.erase(bar);
                }
                if (const auto dot = name.rfind('.'); dot != std::string::npos) {
                    name.erase(dot);
                }
                return name;
            }();
            entry.SetMember("text", RE::GFxValue{ stem.c_str() });
            entry.SetMember("texture", RE::GFxValue{ texture.substr(0, texture.find('|')).c_str() });
            const auto number = static_cast<float>(known.tintType * 1000 + known.tintIndex);
            if (overlay) {
                Film::ModEvent("RSM_OverlayTextureChange", texture, number);
                const auto color = static_cast<std::uint32_t>(static_cast<std::int64_t>(Film::Number(entry, "fillColor")) & 0xFFFFFFFF);
                const auto glow = static_cast<std::uint32_t>(static_cast<std::int64_t>(Film::Number(entry, "glowColor")) & 0xFFFFFFFF);
                Film::ModEvent("RSM_OverlayColorChange", Signed(color), number);
                Film::ModEvent("RSM_OverlayGlowColorChange", Signed(glow), number);
            } else {
                Film::ModEvent("RSM_TintTextureChange", texture, static_cast<float>(7000 + known.tintIndex));
            }
            RefreshList(false);
        }

        // race|<id>: the film's own race change (recipe 5): the row marked, then ChangeRace.
        void SetRace(double a_raceId)
        {
            auto list = Film::Get(std::string{ Film::kPanels } + ".itemList");
            auto entries = Film::Elements(Film::Member(list, "_entryList"));
            for (const auto& one : entries) {
                if (Film::Number(one, "type") == 1 && Film::Number(one, "raceID", -1) == a_raceId) {
                    for (auto& entry : entries) {
                        if (Film::Number(entry, "type") == 1) {
                            const bool selected = Film::Number(entry, "raceID", -1) == a_raceId;
                            entry.SetMember("equipState", RE::GFxValue{ selected ? 1.0 : 0.0 });
                        }
                    }
                    auto state = Film::Member(list, "listState");
                    if (state.IsObject()) {
                        state.SetMember("activeEntry", one);
                    }
                    Film::Call(list, "requestUpdate");
                    ResetHeadLookState();
                    g_rotationRead = false;
                    g_turned = 0.0;
                    if (g_holdStillActive.load(std::memory_order_relaxed)) {
                        g_freezeGraceFrames.store(4, std::memory_order_release);
                    }
                    Sculpt::Release(Sender());
                    ExpectSliders();
                    g_stage["undressed"] = false;
                    GameCall("ChangeRace", { RE::GFxValue{ a_raceId }, RE::GFxValue{ -1.0 } });
                    auto panels = Film::Get(Film::kPanels);
                    panels.SetMember("bRaceChanging", RE::GFxValue{ true });
                    panels.SetMember("bPlayerZoom", RE::GFxValue{ true });
                    g_stage["zoomed"] = true;
                    SKSE::log::info("[racemenu] race changed to {} ({})", Film::Text(one, "text"), a_raceId);
                    CenterSoon();
                    return;
                }
            }
            SKSE::log::warn("[racemenu] race: no race {} in the film's list", a_raceId);
        }

        // ---- The stage ----

        bool HasUndress()
        {
            for (const auto& [id, control] : g_index.controls) {
                if (control.callback == "ChangeUndress") {
                    return true;
                }
            }
            return false;
        }

        void ApplyTurnRotation()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* root = player ? player->Get3D(false) : nullptr;
            if (!root) {
                return;
            }
            if (!g_rotationRead) {
                for (int r = 0; r < 3; ++r) {
                    for (int c = 0; c < 3; ++c) {
                        g_rotation0[static_cast<std::size_t>(r * 3 + c)] = root->local.rotate.entry[r][c];
                    }
                }
                g_rotationRead = true;
            }
            const auto rotated = HeadLookRules::ApplyYawDegrees(g_rotation0, g_turned);
            for (int r = 0; r < 3; ++r) {
                for (int c = 0; c < 3; ++c) {
                    root->local.rotate.entry[r][c] = rotated[static_cast<std::size_t>(r * 3 + c)];
                }
            }
            RE::NiUpdateData data{};
            root->UpdateWorldData(&data);
        }

        void EnforceTurnFrame()
        {
            if (g_rotationRead && g_turned != 0.0) {
                ApplyTurnRotation();
            }
        }

        void Turn(double a_degrees)
        {
            if (!g_rotationRead) {
                ApplyTurnRotation();
                if (!g_rotationRead) {
                    return;
                }
            }
            g_turned = std::fmod(g_turned + a_degrees, 360.0);
            ApplyTurnRotation();
            if (g_headActive) {
                ApplyHeadLook();
            } else if (g_holdStillActive.load(std::memory_order_relaxed) && g_frozenBones) {
                ApplyFrozenHeadLook();
            }
        }

        void Zoom(bool a_face)
        {
            auto       panels = Film::Get(Film::kPanels);
            const auto now = Film::Member(panels, "bPlayerZoom");
            if (!now.IsBool() || now.GetBool() != a_face) {
                Film::Call(panels, "onZoomClicked");
            }
            g_stage["zoomed"] = a_face;
            CenterSoon();
        }

        void Light(bool a_on)
        {
            auto panels = Film::Get(Film::kPanels);
            panels.SetMember("bShowLight", RE::GFxValue{ a_on });
            Film::ModEvent("RSM_ToggleLight", "", a_on ? 1.0f : 0.0f);
            g_stage["light"] = a_on;
        }

        // Hold still (Lifecast's way, measured in the game): the animation graph stops updating, the character
        // controller is made unpushable and stops recording hits, the AI is off, and the face's blink timer is
        // pinned at its most, or the face goes on blinking. What each was is kept, and letting go puts back only
        // what holding changed. Let go when the switch goes off, at Finish, and when the menu closes.
        struct Held
        {
            bool graphUpdate = false;
            bool notPushable = false;
            bool recordHits = false;
            bool hitFlags = false;
            bool aiEnabled = false;
            bool controller = false;
            float blink = 0.0f;
            bool face = false;
        };
        std::optional<Held> g_held;

        void PinBlink()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (auto* face = g_held && player ? player->GetFaceGenAnimationData() : nullptr) {
                if (!g_held->face) {
                    g_held->blink = face->eyesBlinkingTimer;
                    g_held->face = true;
                }
                face->eyesBlinkingTimer = (std::numeric_limits<float>::max)();
            }
        }

        // ---- Independent head look ----

        RE::NiMatrix3 ToNiMatrix(const HeadLookRules::Mat3& a_m)
        {
            RE::NiMatrix3 out;
            for (int r = 0; r < 3; ++r) {
                for (int c = 0; c < 3; ++c) {
                    out.entry[r][c] = a_m.m[r][c];
                }
            }
            return out;
        }

        void SyncHeadStage()
        {
            const bool prev = g_stage.value("headTurned", false);
            if (prev != g_headActive) {
                g_stage["headTurned"] = g_headActive;
                Sender()({ { "stage", g_stage } });
            }
        }

        void ClearHeadtrackTarget()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* process = player ? player->GetActorRuntimeData().currentProcess : nullptr;
            if (!process) {
                return;
            }
            if (process->middleHigh) {
                process->middleHigh->unk326 = false;
            }
            if (auto* high = process->high) {
                using Type = RE::HighProcessData::HEAD_TRACK_TYPE;
                high->ClearHeadtrackTarget(Type::kDefault, false);
                high->ClearHeadtrackTarget(Type::kAction, false);
                high->ClearHeadtrackTarget(Type::kScript, false);
                high->headTrackTargetOffset = {};
                high->headTrackTargetTimer = 0.0f;
            }
        }

        void CaptureFrozenBones(HeadLookRules::HeadLookState a_origin)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* root = player ? player->Get3D() : nullptr;
            if (!root) {
                g_frozenBones.reset();
                return;
            }
            auto* neck = root->GetObjectByName("NPC Neck [Neck]");
            auto* head = root->GetObjectByName("NPC Head [Head]");
            g_frozenBones = FrozenBones{
                .rootTag = root,
                .hasNeck = neck != nullptr,
                .hasHead = head != nullptr,
                .neckBase = neck ? neck->local.rotate : RE::NiMatrix3{},
                .headBase = head ? head->local.rotate : RE::NiMatrix3{},
                .origin = a_origin,
            };
        }

        void RestoreFrozenBones()
        {
            if (!g_frozenBones) {
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* root = player ? player->Get3D() : nullptr;
            if (root && root == g_frozenBones->rootTag) {
                RE::NiAVObject* neck = g_frozenBones->hasNeck ? root->GetObjectByName("NPC Neck [Neck]") : nullptr;
                RE::NiAVObject* head = g_frozenBones->hasHead ? root->GetObjectByName("NPC Head [Head]") : nullptr;
                if (neck) {
                    neck->local.rotate = g_frozenBones->neckBase;
                }
                if (head) {
                    head->local.rotate = g_frozenBones->headBase;
                }
                RE::NiAVObject* updateRoot = neck ? neck : head;
                if (updateRoot) {
                    RE::NiUpdateData data{};
                    updateRoot->Update(data);
                }
            }
            g_frozenBones.reset();
        }

        void ApplyFrozenHeadLook()
        {
            if (!g_held) {
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* root = player ? player->Get3D() : nullptr;
            if (!root) {
                return;
            }
            if (!g_frozenBones || g_frozenBones->rootTag != root) {
                CaptureFrozenBones(g_frozenBones ? HeadLookRules::HeadLookState{} : g_headLook);
                if (!g_frozenBones) {
                    return;
                }
            }
            auto* neck = g_frozenBones->hasNeck ? root->GetObjectByName("NPC Neck [Neck]") : nullptr;
            auto* head = g_frozenBones->hasHead ? root->GetObjectByName("NPC Head [Head]") : nullptr;
            if (g_headLook.yaw == 0.0f && g_headLook.pitch == 0.0f &&
                g_frozenBones->origin.yaw == 0.0f && g_frozenBones->origin.pitch == 0.0f) {
                if (neck) {
                    neck->local.rotate = g_frozenBones->neckBase;
                }
                if (head) {
                    head->local.rotate = g_frozenBones->headBase;
                }
                if (RE::NiAVObject* updateRoot = neck ? neck : head) {
                    RE::NiUpdateData data{};
                    updateRoot->Update(data);
                }
                return;
            }
            const auto [deltaYaw, deltaPitch] = HeadLookRules::BoneDeltaAngles(g_headLook, g_frozenBones->origin);
            const auto& rootRot = root->world.rotate;
            const auto  rootRotT = rootRot.Transpose();
            const auto  totalWorld = rootRot * ToNiMatrix(HeadLookRules::ActorDeltaMatrix(deltaYaw, deltaPitch)) * rootRotT;

            RE::NiMatrix3 appliedNeckWorld{};
            if (neck && neck->parent) {
                appliedNeckWorld = rootRot *
                                   ToNiMatrix(HeadLookRules::ActorDeltaMatrix(deltaYaw * HeadLookRules::kNeckShare,
                                       deltaPitch * HeadLookRules::kNeckShare)) *
                                   rootRotT;
                const auto& p = neck->parent->world.rotate;
                neck->local.rotate = (p.Transpose() * appliedNeckWorld * p) * g_frozenBones->neckBase;
                RE::NiUpdateData data{};
                neck->Update(data);
            }
            if (head && head->parent) {
                const auto  headWorldStep = totalWorld * appliedNeckWorld.Transpose();
                const auto& p = head->parent->world.rotate;
                head->local.rotate = (p.Transpose() * headWorldStep * p) * g_frozenBones->headBase;
                RE::NiUpdateData data{};
                head->Update(data);
            }
        }

        void ApplyHeadLook()
        {
            if (g_held) {
                ApplyFrozenHeadLook();
                return;
            }
            if (!g_headActive) {
                ClearHeadtrackTarget();
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* root = player ? player->Get3D() : nullptr;
            auto* process = player ? player->GetActorRuntimeData().currentProcess : nullptr;
            if (!root || !process) {
                return;
            }
            auto* eye = root->GetObjectByName("NPCEyeBone");
            if (!eye) {
                eye = root->GetObjectByName("NPC Head [Head]");
            }
            const RE::NiPoint3 eyePos = eye ? eye->world.translate : player->GetPosition();
            const auto         localOff = HeadLookRules::LocalTargetOffset(g_headLook);
            const RE::NiPoint3 worldDir = root->world.rotate * RE::NiPoint3{ localOff.x, localOff.y, localOff.z };
            RE::NiPoint3       target = eyePos + worldDir;
            process->SetHeadtrackTarget(player, target);
        }

        void ResetHeadLookState(bool a_clearTarget)
        {
            g_frozenBones.reset();
            g_headLook = {};
            g_headActive = false;
            if (a_clearTarget) {
                ClearHeadtrackTarget();
            }
            g_stage["headTurned"] = false;
        }

        void LookHead(float a_dx, float a_dy)
        {
            g_headLook = HeadLookRules::Step(g_headLook, a_dx, a_dy);
            g_headActive = true;
            ApplyHeadLook();
            SyncHeadStage();
        }

        void ResetHeadLook()
        {
            g_headLook = {};
            g_headActive = false;
            ApplyHeadLook();
            SyncHeadStage();
            CenterSoon();
        }

        void HoldStill(bool a_on)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            using Bool = RE::Actor::BOOL_FLAGS;
            using Char = RE::CHARACTER_FLAGS;
            auto& flags = player->GetActorRuntimeData().boolFlags;
            auto* controller = player->GetCharController();
            if (a_on && !g_held) {
                Held held;
                held.graphUpdate = flags.all(Bool::kShouldAnimGraphUpdate);
                held.aiEnabled = player->IsAIEnabled();
                if (controller) {
                    held.controller = true;
                    held.notPushable = controller->flags.all(Char::kNotPushable);
                    held.recordHits = controller->flags.all(Char::kRecordHits);
                    held.hitFlags = controller->flags.all(Char::kHitFlags);
                }
                if (auto* face = player->GetFaceGenAnimationData()) {
                    held.face = true;
                    held.blink = face->eyesBlinkingTimer;
                }
                flags.reset(Bool::kShouldAnimGraphUpdate);
                if (controller) {
                    controller->flags.set(Char::kNotPushable);
                    controller->flags.reset(Char::kRecordHits, Char::kHitFlags);
                }
                player->EnableAI(false);
                if (!g_headActive) {
                    ClearHeadtrackTarget();
                }
                g_held = held;
                g_freezeGraceFrames.store(0, std::memory_order_release);
                g_holdStillActive.store(true, std::memory_order_release);
                CaptureFrozenBones(g_headActive ? g_headLook : HeadLookRules::HeadLookState{});
                PinBlink();
                SKSE::log::info("[racemenu] holding still");
            } else if (!a_on && g_held) {
                g_holdStillActive.store(false, std::memory_order_release);
                g_freezeGraceFrames.store(0, std::memory_order_release);
                RestoreFrozenBones();
                const auto held = *g_held;
                g_held.reset();
                if (held.graphUpdate) {
                    flags.set(Bool::kShouldAnimGraphUpdate);
                }
                if (held.controller && controller) {
                    if (!held.notPushable) {
                        controller->flags.reset(Char::kNotPushable);
                    }
                    if (held.recordHits) {
                        controller->flags.set(Char::kRecordHits);
                    }
                    if (held.hitFlags) {
                        controller->flags.set(Char::kHitFlags);
                    }
                }
                player->EnableAI(held.aiEnabled);
                if (auto* face = player->GetFaceGenAnimationData()) {
                    face->eyesBlinkingTimer = held.face ? held.blink : 0.0f;
                }
                ApplyHeadLook();
                SKSE::log::info("[racemenu] no longer holding still");
            }
            g_stage["frozen"] = g_held.has_value();
        }

        void Undress(bool a_off)
        {
            for (const auto& [id, control] : g_index.controls) {
                if (control.callback == "ChangeUndress") {
                    SetControl(id, a_off ? 1.0 : 0.0, true);
                    g_stage["undressed"] = a_off;
                    return;
                }
            }
            SKSE::log::info("[racemenu] undress: RaceMenu Undress is not installed");
        }

        // ---- Finish ----

        // What Lodestar moved on skee's stage, put back before the menu goes: the camera's sideways pan (24.7 units
        // at the finish measured 2026-11-26) and the player's turn. The game takes the view back from where the menu
        // leaves it.
        void PutBack()
        {
            ++g_centerGen;
            g_centering = false;
            RestoreFrozenBones();
            ClearHeadtrackTarget();
            g_headLook = {};
            g_headActive = false;
            RE::NiPoint3 now;
            if (g_placed && ReadCamera(now) && (now - g_placedAt).Length() <= 0.5f) {
                SetCamera(now - g_applied);
            }
            g_placed = false;
            g_applied = {};
            if (g_rotationRead && g_turned != 0.0) {
                g_turned = 0.0;
                ApplyTurnRotation();
            }
        }

        // The player's view was first person when the menu was built (Build). The game takes the player back to
        // first person as the menu closes, but with the body showing around the camera (2026-11-26): first person is
        // entered again from third, as the view key does.
        std::atomic_bool g_firstPerson{ false };

        void ReturnToFirstPerson()
        {
            auto* camera = RE::PlayerCamera::GetSingleton();
            if (!camera) {
                return;
            }
            if (camera->IsInFirstPerson()) {
                camera->ForceThirdPerson();
            }
            camera->ForceFirstPerson();
            SKSE::log::debug("[racemenu] first person entered again");
        }

        void Finish(const std::string& a_name)
        {
            std::string name = a_name;
            while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back()))) {
                name.pop_back();
            }
            while (!name.empty() && std::isspace(static_cast<unsigned char>(name.front()))) {
                name.erase(name.begin());
            }
            if (name.empty() || Presets::Busy()) {
                Sender()({ { "finish", { { "ok", false }, { "why", name.empty() ? "name" : "A preset is still loading or saving: wait for it." } } } });
                return;
            }
            Sculpt::Release();
            g_shadow.HoldShown(false);
            const auto menu = Film::Menu();
            if (!menu) {
                return;
            }
            // Sculpt's release leaves the film shown with its panels back: hidden, so they do not flash as the
            // menu goes.
            if (menu->uiMovie) {
                menu->uiMovie->SetVariable("_root._visible", RE::GFxValue{ false });
            }
            // Lifecast's way, measured: the name set on the menu, then the menu hidden.
            static_cast<RE::RaceSexMenu*>(menu.get())->ChangeName(name.c_str());
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* base = player ? player->GetActorBase() : nullptr;
            if (base && name != (base->GetFullName() ? base->GetFullName() : "")) {
                base->SetFullName(name.c_str());
            }
            const double finalWeight = CurrentExactWeight();
            ApplyWeight(finalWeight, true);
            Light(true);
            HoldStill(false);
            PutBack();
            SKSE::log::info("[racemenu] finished as {} (weight {:.0f})", name, finalWeight);
            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                queue->AddMessage(RE::RaceSexMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
            Core::Frame::After(std::chrono::milliseconds(150), [finalWeight] {
                Film::OnUI([finalWeight] {
                    if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                        if (auto* base = player->GetActorBase()) {
                            const float want = static_cast<float>(finalWeight);
                            if (std::abs(base->weight - want) > 1e-4f) {
                                SKSE::log::info("[racemenu] restoring post-close weight {:.6f} -> {:.0f}", base->weight, finalWeight);
                                base->weight = want;
                                base->AddChange(RE::TESNPC::ChangeFlags::kBaseData);
                            }
                        }
                    }
                });
            });
        }

        // ---- The page's messages, on the UI thread ----

        void HandleMessage(const std::string& a_message);

        // The film is shown on purpose while Sculpt's editor is made: the shell must not hide it again.
        void Handle(const std::string& a_message)
        {
            HandleMessage(a_message);
            g_shadow.HoldShown(Sculpt::Made());
        }

        void HandleMessage(const std::string& a_message)
        {
            const auto parts = Film::Split(a_message);
            const auto verb = parts.empty() ? std::string_view{} : parts[0];
            const auto part = [&](std::size_t a_at) { return a_at < parts.size() ? parts[a_at] : std::string_view{}; };
            const auto flag = [&](std::size_t a_at) { return part(a_at) == "1"; };

            if (Sculpt::OnPage(parts, Sender())) {
                return;
            }
            const Presets::Hooks hooks{ Sender(),
                [] {
                    ResetHeadLookState();
                    g_rotationRead = false;
                    g_turned = 0.0;
                    if (g_holdStillActive.load(std::memory_order_relaxed)) {
                        g_freezeGraceFrames.store(4, std::memory_order_release);
                    }
                    Sculpt::Release(Sender());
                    ExpectSliders();
                    g_stage["undressed"] = false;
                },
                [](std::function<void()> a_task) { g_afterSettle.push_back(std::move(a_task)); },
                [](RE::BGSHeadPart* a_part) {
                    const bool changed = ApplyFacePart(a_part);
                    if (changed && !g_pending) {
                        SendModel();
                    }
                    return changed;
                },
                [](double a_weight) {
                    ApplyWeight(a_weight, true);
                    SendModel();
                } };
            if (Presets::OnPage(parts, hooks)) {
                return;
            }

            if (verb == "set" && parts.size() >= 4) {
                SetControl(std::string{ part(1) }, Film::Number(part(2)), flag(3));
            } else if (verb == "color" && parts.size() >= 4) {
                SetColor(std::string{ part(1) }, Film::Argb(part(2)), flag(3));
            } else if (verb == "glow" && parts.size() >= 5) {
                SetGlow(std::string{ part(1) }, Film::Argb(part(2)), Film::Number(part(3)), flag(4));
            } else if (verb == "texture" && parts.size() >= 3) {
                SetTexture(std::string{ part(1) }, static_cast<int>(Film::Number(part(2), -1)));
            } else if (verb == "race" && parts.size() >= 2) {
                SetRace(Film::Number(part(1), -1));
            } else if (verb == "parts" && parts.size() >= 2) {
                const auto id = std::string{ part(1) };
                if (const auto found = g_index.controls.find(id); found != g_index.controls.end()) {
                    Sender()({ { "parts", { { "id", id }, { "items", Model::Parts(found->second) } } } });
                }
            } else if (verb == "catalog" && parts.size() >= 2) {
                Sender()({ { "catalog", { { "area", part(1) }, { "items", Model::Catalog(part(1)) } } } });
            } else if (verb == "frame" && parts.size() >= 3) {
                g_frameLeft = std::clamp(Film::Number(part(1)), 0.0, 1.0);
                g_frameRight = std::clamp(Film::Number(part(2), 1.0), g_frameLeft, 1.0);
                CenterSoon();
            } else if (verb == "turn" && parts.size() >= 2) {
                Turn(Film::Number(part(1)));
            } else if (verb == "look" && parts.size() >= 2) {
                if (part(1) == "reset") {
                    ResetHeadLook();
                } else if (parts.size() >= 3) {
                    LookHead(static_cast<float>(Film::Number(part(1))), static_cast<float>(Film::Number(part(2))));
                }
            } else if (verb == "zoom") {
                Zoom(flag(1));
            } else if (verb == "light") {
                Light(flag(1));
            } else if (verb == "undress") {
                Undress(flag(1));
            } else if (verb == "freeze") {
                HoldStill(flag(1));
            } else if (verb == "copy") {
                const std::string text{ a_message.size() > 5 ? std::string_view{ a_message }.substr(5) : std::string_view{} };
                const bool        ok = Core::Clipboard::WriteText(text);
                Sender()({ { "copiedColor", ok ? text : std::string{} } });
                return;
            } else if (verb == "pasteColor") {
                Sender()({ { "pastedColor", Core::Clipboard::ReadText() } });
                return;
            } else if (verb == "finish") {
                Finish(std::string{ a_message.size() > 7 ? std::string_view{ a_message }.substr(7) : std::string_view{} });
                return;
            } else {
                SKSE::log::debug("[racemenu] not understood: {}", a_message);
                return;
            }
            if (verb == "zoom" || verb == "light" || verb == "undress" || verb == "freeze") {
                Sender()({ { "stage", g_stage } });
            }
        }

        // ---- The shell ----

        bool Wants(RE::IMenu& a_built)
        {
            // RaceMenu is skee64 with its film. The film's objects are made as its first frame runs, after the
            // menu is built, so only skee is checked here; a film that turns out not to be RaceMenu's is given
            // back to the game once read (Open).
            static const bool skee = GetModuleHandleW(L"skee64.dll") != nullptr;
            (void)a_built;
            return skee && g_shell.Ready();
        }

        RE::IMenu* Build()
        {
            const auto* camera = RE::PlayerCamera::GetSingleton();
            g_firstPerson = camera && camera->IsInFirstPerson();
            return g_shadow.Build();
        }

        // The menu came up: what the plugin keeps is started anew, and the film read a moment later.
        void Open()
        {
            g_open = true;
            g_shape = 0;
            g_rotationRead = false;
            g_turned = 0.0;
            g_headLook = {};
            g_headActive = false;
            g_frozenBones.reset();
            ClearHeadtrackTarget();
            g_placed = false;
            g_applied = {};
            g_targetWeight.reset();
            g_looks = 0;
            g_afterSettle.clear();
            g_lastEvent.clear();
            HoldStill(false);
            g_stage = { { "light", true }, { "zoomed", true }, { "frozen", false }, { "headTurned", false } };
            ExpectSliders();
            // Opened from the console, the console would stay over the page (G12).
            if (auto* ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(RE::Console::MENU_NAME)) {
                if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                    queue->AddMessage(RE::Console::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
                }
            }
            auto* movie = Film::Movie();
            if (!movie || !Film::IsFilm(*movie)) {
                SKSE::log::warn("[racemenu] the RaceSex Menu's movie is missing or not RaceMenu's: the game's own menu is shown");
                g_open = false;
                g_shell.GiveBack();
                return;
            }
            SendModel();
            if (HasUndress() && !g_stage.contains("undressed")) {
                g_stage["undressed"] = false;
                Sender()({ { "stage", g_stage } });
            }
            Core::Frame::Use(g_watch);
        }

        class OpenClose final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event || a_event->menuName != RE::RaceSexMenu::MENU_NAME) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->opening) {
                    if (g_shadow.Hidden()) {
                        g_shadow.HideAgain();
                        // Opened from the console (showracemenu): close the console right away instead of
                        // waiting for Open() several frames later so RaceMenu does not sit aside behind it.
                        if (auto* ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(RE::Console::MENU_NAME)) {
                            if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                                queue->AddMessage(RE::Console::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
                            }
                        }
                    }
                    // A moment on: the film's first frame has run and the engine has given it its lists.
                    SKSE::GetTaskInterface()->AddTask([] { Film::OnUI([] { Film::OnUI(Open); }); });
                } else {
                    g_holdStillActive.store(false, std::memory_order_release);
                    g_freezeGraceFrames.store(0, std::memory_order_release);
                    SKSE::GetTaskInterface()->AddTask([] {
                        Core::Frame::Unuse(g_watch);
                        g_shadow.HoldShown(false);
                        g_open = false;
                        Presets::Reset();
                        // A task on: the game has put its own view back by then.
                        if (g_firstPerson.exchange(false)) {
                            SKSE::GetTaskInterface()->AddTask(ReturnToFirstPerson);
                        }
                        Film::OnUI([] {
                            g_open = false;
                            g_targetWeight.reset();
                            HoldStill(false);
                            Sculpt::Release();
                            const std::scoped_lock lock{ g_lock };
                            g_model = Core::Json::object();
                        });
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        OpenClose g_openClose;

        // What the page draws from as it comes up: the model as last read (this is also asked on the engine's
        // input thread, which may not read the film). Until the film is read the page gets a model that is only
        // pending, and the model follows as an update.
        Core::Json Client::State()
        {
            const std::scoped_lock lock{ g_lock };
            if (g_model.contains("controls")) {
                return g_model;
            }
            return Core::Json::object();
        }

        void Client::OnPage(std::string_view a_message)
        {
            Film::OnUI([message = std::string{ a_message }] { Handle(message); });
        }

        // The page lost the keyboard without finishing (a load screen): the film takes it from here.
        void Client::Close()
        {
            SKSE::log::debug("[racemenu] left without finishing: RaceMenu's own menu shows");
            Core::Frame::Unuse(g_watch);
            g_shadow.HoldShown(false);
            g_open = false;
            g_holdStillActive.store(false, std::memory_order_release);
            g_freezeGraceFrames.store(0, std::memory_order_release);
            g_targetWeight.reset();
            Presets::Reset();
            Film::OnUI([] {
                Sculpt::Release();
                if (Film::Movie() || !g_stage.value("light", true)) {
                    Light(true);
                }
                HoldStill(false);
                PutBack();
            });
            g_shadow.Reveal();
        }

        class RaceMenuSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "racemenu"; }
            Core::Json       Defaults() const override { return Core::Json::object(); }
            Core::Json       Panel() const override { return { { "title", "Character (RaceMenu)" } }; }

            bool Enable(const Core::Json&) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[racemenu] not on VR");
                    return false;
                }
                if (!GetModuleHandleW(L"skee64.dll")) {
                    SKSE::log::info("[racemenu] RaceMenu (skee64.dll) is not loaded: the game's own character menu is left as it is");
                    return false;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                if (!g_shadow.Install(&Build, &Wants)) {
                    g_shell.Stop();
                    return false;
                }
                HookAdvanceMovie();
                HookInput();
                HookUpdateAnimation();
                if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
                    devices->PrependEventSink(&g_mouse);
                }
                if (auto* ui = RE::UI::GetSingleton()) {
                    ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_openClose);
                }
                if (auto* source = SKSE::GetModCallbackEventSource()) {
                    source->AddEventSink(&g_events);
                }
                return true;
            }

            void Disable() override
            {
                g_holdStillActive.store(false, std::memory_order_release);
                g_freezeGraceFrames.store(0, std::memory_order_release);
                if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
                    devices->RemoveEventSink(&g_mouse);
                }
                if (auto* ui = RE::UI::GetSingleton()) {
                    ui->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_openClose);
                }
                if (auto* source = SKSE::GetModCallbackEventSource()) {
                    source->RemoveEventSink(&g_events);
                }
                Core::Frame::Unuse(g_watch);
                g_shadow.HoldShown(false);
                g_open = false;
                Presets::Reset();
                Film::OnUI([] {
                    Sculpt::Release();
                    if (Film::Movie() || !g_stage.value("light", true)) {
                        Light(true);
                    }
                    HoldStill(false);
                    PutBack();
                });
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<RaceMenuSurface>();
    }
}
