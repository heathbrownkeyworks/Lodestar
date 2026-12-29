#include "surfaces/hud/Prompt.h"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "core/Frame.h"
#include "core/Hud.h"
#include "core/InputMap.h"
#include "core/LoreBox.h"
#include "surfaces/book/Book.h"
#include "surfaces/hud/Aim.h"
#include "surfaces/hud/Art.h"
#include "surfaces/hud/Look.h"
#include "surfaces/hud/Rules.h"
#include "surfaces/hud/Stage.h"
#include "surfaces/hud/StealGuardRules.h"
#include "surfaces/quickloot/QuickLoot.h"

namespace Lodestar::Prompt
{
    namespace
    {
        // How often a window that is up is read again, for what changes while the crosshair stays on it: a
        // lock picked, a plant harvested, someone turned hostile.
        constexpr auto kReadEvery = std::chrono::milliseconds(500);
        constexpr int  kDefaultOpacity = 30;

        int ReadOpacity(const Core::Json& a_settings)
        {
            if (a_settings.is_object()) {
                if (const auto it = a_settings.find("opacity"); it != a_settings.end() && it->is_number()) {
                    return std::clamp(static_cast<int>(std::lround(it->get<double>())), 0, 100);
                }
            }
            return kDefaultOpacity;
        }

        int                                   g_opacity = kDefaultOpacity;
        std::atomic_bool                      g_stealRequiresSneaking{ false };
        bool                                  g_sneaking = false;
        std::uint64_t                         g_serial = ~0ull;  // of g_message
        bool                                  g_pad = false;     // the device g_message was made for
        HudLook::Sighting                     g_sighting;        // what g_message was made for, past the game's pick
        std::chrono::steady_clock::time_point g_readAt;          // when g_message was made
        std::string                           g_message;         // what the page is sent while the HUD shows rollovers; empty for none
        RE::ObjectRefHandle                   g_about;           // what g_message describes
        bool                                  g_lootUp = false;  // quick loot's panel showed g_about's items when g_message was made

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

        bool IsStealableTarget(const RE::TESObjectREFR& a_ref)
        {
            const auto* base = a_ref.GetBaseObject();
            if (!base) {
                return false;
            }
            const auto* actor = a_ref.As<RE::Actor>();
            const bool  isDeadActor = actor && actor->IsDead(false);
            return StealGuardRules::IsStealableFormType(std::to_underlying(base->GetFormType()), isDeadActor);
        }

        bool ReadStealGuard(const Core::Json& a_settings)
        {
            return a_settings.is_object() && a_settings.value("stealRequiresSneaking", false);
        }

        // Hook ActivateHandler::ProcessButton (slot 0x4) to handle Shift+E read-only book opening and the
        // "Stealing requires sneaking" guard.
        using ProcessButtonFn = void (*)(RE::ActivateHandler*, RE::ButtonEvent*, RE::PlayerControlsData*);
        REL::Relocation<ProcessButtonFn> g_origActivate;
        bool                             g_activateHooked = false;
        std::atomic_bool                 g_shiftReadConsumed{ false };

        void ActivateProcessButtonThunk(RE::ActivateHandler* a_this, RE::ButtonEvent* a_event, RE::PlayerControlsData* a_data)
        {
            if (a_event) {
                auto* pick = RE::CrosshairPickData::GetSingleton();
                auto  ref = pick ? pick->GetActiveTarget().get() : RE::NiPointer<RE::TESObjectREFR>{};
                auto* player = RE::PlayerCharacter::GetSingleton();
                if (g_shiftReadConsumed.load(std::memory_order_relaxed)) {
                    if (!a_event->IsPressed()) {
                        g_shiftReadConsumed.store(false, std::memory_order_relaxed);
                    }
                    return;
                }
                if (ref && player && a_event->IsDown() && IsShiftDown()) {
                    auto* base = ref->GetBaseObject();
                    auto* book = base ? base->As<RE::TESObjectBOOK>() : nullptr;
                    if (StealGuardRules::CanReadBookWithoutStealing(book != nullptr, book && book->TeachesSpell())) {
                        g_shiftReadConsumed.store(true, std::memory_order_relaxed);
                        RE::ObjectRefHandle handle = ref->GetHandle();
                        SKSE::GetTaskInterface()->AddTask([handle] {
                            if (const auto live = handle.get()) {
                                if (auto* b = live->GetBaseObject() ? live->GetBaseObject()->As<RE::TESObjectBOOK>() : nullptr) {
                                    Book::OpenReadOnly(b, &live->extraList);
                                }
                            }
                        });
                        return;
                    }
                }
                if (ref && player &&
                    StealGuardRules::ShouldBlockSteal(g_stealRequiresSneaking.load(std::memory_order_relaxed),
                        ref->IsCrimeToActivate(), player->IsSneaking(), IsStealableTarget(*ref))) {
                    return;
                }
            }
            if (g_origActivate.address() != 0) {
                g_origActivate(a_this, a_event, a_data);
            }
        }

        void EnsureActivateHook()
        {
            if (g_activateHooked || REL::Module::IsVR()) {
                return;
            }
            REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_ActivateHandler[0] };
            g_origActivate = vtable.write_vfunc(0x4, ActivateProcessButtonThunk);
            g_activateHooked = true;
            SKSE::log::info("[prompt] ActivateHandler ProcessButton hook installed");
        }

        // The pad's control with this code in the game's control map, as a key cap is labelled.
        const char* PadLabel(std::uint32_t a_code)
        {
            using Key = RE::BSWin32GamepadDevice::Key;
            switch (a_code) {
            case Key::kA: return "A";
            case Key::kB: return "B";
            case Key::kX: return "X";
            case Key::kY: return "Y";
            case Key::kLeftShoulder: return "LB";
            case Key::kRightShoulder: return "RB";
            case Key::kLeftTrigger: return "LT";
            case Key::kRightTrigger: return "RT";
            default: return nullptr;
            }
        }

        // The pad's control for the game's Activate, as the game's controls have it. Empty when it is one
        // a key cap has no label for.
        Core::Json PadActivate()
        {
            Core::Json  labels = Core::Json::array();
            const auto* events = RE::UserEvents::GetSingleton();
            const auto* controls = RE::ControlMap::GetSingleton();
            const auto* context = controls ? controls->controlMap[RE::UserEvents::INPUT_CONTEXT_ID::kGameplay] : nullptr;
            if (!events || !context) {
                return labels;
            }
            for (const auto& mapping : context->deviceMappings[RE::INPUT_DEVICE::kGamepad]) {
                if (mapping.eventID == events->activate) {
                    if (const char* label = PadLabel(mapping.inputKey)) {
                        labels.push_back(label);
                    }
                }
            }
            return labels;
        }

        // The thing's icon: its kind's, or for a station or a bed, what it is for.
        std::string ArtOf(RE::TESObjectREFR& a_reference, const HudFacts::Seen& a_seen)
        {
            std::string art = HudArt::Of(a_reference);
            if (art.empty() && a_seen.kind == HudFacts::Kind::kStation) {
                art = HudFacts::BenchFact(a_seen.bench).art;
            } else if (art.empty() && a_seen.kind == HudFacts::Kind::kBed) {
                art = "sleep";
            }
            return art;
        }

        // The window's lines for the thing, as the page is sent them.
        Core::Json Facts(const HudFacts::Seen& a_seen)
        {
            Core::Json facts = Core::Json::array();
            for (const HudFacts::Fact& fact : HudFacts::Lines(a_seen)) {
                facts.push_back({ { "art", fact.art }, { "text", fact.text }, { "tone", fact.tone } });
            }
            return facts;
        }

        // What the page is sent for the rollover the game has up, with what the window says of the thing.
        Core::Json Rollover(const HudAim::Told& a_told, bool a_pad, RE::ObjectRefHandle& a_about)
        {
            const HudRules::PromptText text = HudRules::SplitPrompt(a_told.words, a_told.nameOnly);
            if (text.name.empty()) {
                return nullptr;
            }

            // What the game's message was about. Without one, what the crosshair picks now: the same thing
            // unless the game called its movie for another reason.
            RE::NiPointer<RE::TESObjectREFR> reference = a_told.reference.get();
            if (!reference) {
                if (const auto* pick = RE::CrosshairPickData::GetSingleton()) {
                    reference = pick->GetActiveTarget().get();
                }
            }

            const auto* base = reference ? reference->GetBaseObject() : nullptr;
            Core::Json  stats = Core::Json::array();
            // The number the game shows under a label of its own (a weapon's damage, an armour's rating) is
            // drawn with that kind's icon, and under the game's label when the kind has no icon.
            if (a_told.fieldValue) {
                const char* art = base && base->Is(RE::FormType::Weapon, RE::FormType::Ammo) ? "damage" : base && base->Is(RE::FormType::Armor) ? "armor-rating" : "";
                const std::string figure = HudRules::Figure(*a_told.fieldValue, 0);
                stats.push_back({ { "art", art }, { "text", *art || a_told.fieldLabel.empty() ? figure : a_told.fieldLabel + " " + figure } });
            }
            if (a_told.weight) {
                stats.push_back({ { "art", "weight" }, { "text", HudRules::Figure(*a_told.weight, 1) } });
            }
            if (a_told.cost) {
                stats.push_back({ { "art", "value" }, { "text", HudRules::Figure(*a_told.cost, 0) } });
            }

            const auto*          events = RE::UserEvents::GetSingleton();
            const HudFacts::Seen seen = reference ? HudLook::Read(*reference) : HudFacts::Seen{};
            a_about = reference ? reference->GetHandle() : RE::ObjectRefHandle{};
            // Beside quick loot's panel, Activate takes the selected item: the panel names that key.
            const auto* player = RE::PlayerCharacter::GetSingleton();
            const bool  isCrime = (reference && reference->IsCrimeToActivate()) || text.tinted;
            const bool  stealBlocked = reference && player &&
                                      StealGuardRules::ShouldBlockSteal(g_stealRequiresSneaking.load(std::memory_order_relaxed),
                                          reference->IsCrimeToActivate(), player->IsSneaking(), IsStealableTarget(*reference));
            const bool key = a_told.button && !QuickLoot::ShowsItemsFor(a_about) && !stealBlocked;
            const Core::Json activateKeys = events ? Core::InputMap::Keys(RE::UserEvents::INPUT_CONTEXT_ID::kGameplay, events->activate) : Core::Json::array();
            Core::Json prompt{ { "verb", stealBlocked ? std::string{ "Sneak to steal" } : text.verb },
                { "name", text.name },
                { "note", text.note },
                { "art", reference ? ArtOf(*reference, seen) : std::string{} },
                // The game knows whether activating it is a crime, and is believed to colour the deed when
                // it is one: either says so.
                { "crime", isCrime },
                { "stats", std::move(stats) },
                // The lock's level, the owner, who someone is: what the game's own text does not say.
                { "facts", Facts(seen) },
                { "keys", key ? activateKeys : Core::Json::array() },
                { "pad", key ? PadActivate() : Core::Json::array() },
                { "device", a_pad ? "pad" : "keys" },
                { "opacity", g_opacity } };
            if (reference && !a_pad && reference->IsCrimeToActivate() && !QuickLoot::ShowsItemsFor(a_about)) {
                if (const auto* book = base ? base->As<RE::TESObjectBOOK>() : nullptr;
                    StealGuardRules::CanReadBookWithoutStealing(book != nullptr, book && book->TeachesSpell())) {
                    Core::Json readKeys = Core::Json::array({ "ShiftLeft" });
                    if (activateKeys.is_array() && !activateKeys.empty()) {
                        readKeys.push_back(activateKeys[0]);
                    } else {
                        readKeys.push_back("KeyE");
                    }
                    prompt["secondary"] = { { "keys", std::move(readKeys) }, { "label", "Read" } };
                }
            }
            if (reference && LoreBox::ShowOnWorldPrompt()) {
                if (std::string lore = LoreBox::ForForm(reference->GetBaseObject(), &reference->extraList); !lore.empty()) {
                    prompt["lore"] = std::move(lore);
                }
            }
            return prompt;
        }

        // The window for a thing past the game's pick and within twice its reach: what it is, with no deed and
        // no key, named and numbered from the thing itself.
        Core::Json Afar(const HudLook::Sighting& a_sighting, bool a_pad, RE::ObjectRefHandle& a_about)
        {
            const auto reference = a_sighting.reference.get();
            if (!reference) {
                return nullptr;
            }
            const HudFacts::Seen seen = HudLook::Read(*reference);
            if (seen.kind == HudFacts::Kind::kNone) {
                return nullptr;
            }
            // A pile of more than one is counted, as the game's rollover counts it ("Iron Arrow (12)").
            const auto count = reference->extraList.GetCount();
            a_about = a_sighting.reference;
            Core::Json prompt{ { "verb", "" },
                { "name", seen.name },
                { "note", count > 1 ? std::to_string(count) : std::string{} },
                { "art", ArtOf(*reference, seen) },
                { "crime", seen.crime },
                { "stats", HudLook::Numbers(*reference) },
                { "facts", Facts(seen) },
                { "keys", Core::Json::array() },
                { "pad", Core::Json::array() },
                { "device", a_pad ? "pad" : "keys" },
                { "opacity", g_opacity } };
            if (LoreBox::ShowOnWorldPrompt()) {
                if (std::string lore = LoreBox::ForForm(reference->GetBaseObject(), &reference->extraList); !lore.empty()) {
                    prompt["lore"] = std::move(lore);
                }
            }
            return prompt;
        }

        // What the page is sent: the game's rollover when it has one up, and otherwise the window for what the
        // crosshair is on further off. a_about is what it describes. Game thread.
        Core::Json Compose(const HudAim::Told& a_told, const HudLook::Sighting& a_sighting, bool a_pad, RE::ObjectRefHandle& a_about)
        {
            a_about = {};
            if (a_told.text) {
                if (Core::Json rollover = Rollover(a_told, a_pad, a_about); !rollover.is_null()) {
                    return rollover;
                }
            }
            return Afar(a_sighting, a_pad, a_about);
        }

        // Game thread, once a frame.
        void Update()
        {
            auto* devices = RE::BSInputDeviceManager::GetSingleton();
            // The game shows the pad's controls while a pad is in use, and the keyboard's otherwise.
            const bool pad = devices && devices->IsGamepadEnabled();
            const bool shows = HudStage::InPlay() && HudRules::Shows(HudRules::Piece::kRollover, Core::Hud::Mode());
            // The ray is cast only while a window could be drawn.
            const HudLook::Sighting sighting = shows ? HudLook::Now() : HudLook::Sighting{};
            const auto              now = std::chrono::steady_clock::now();
            const bool              lootUp = QuickLoot::ShowsItemsFor(g_about);
            const auto*             player = RE::PlayerCharacter::GetSingleton();
            const bool              sneaking = player && player->IsSneaking();
            if (const auto serial = HudAim::Serial(); serial != g_serial || pad != g_pad || sneaking != g_sneaking ||
                                                      sighting.reference != g_sighting.reference || lootUp != g_lootUp ||
                                                      (!g_message.empty() && now - g_readAt >= kReadEvery)) {
                g_serial = serial;
                g_pad = pad;
                g_sneaking = sneaking;
                g_sighting = sighting;
                g_readAt = now;
                RE::ObjectRefHandle about;
                const Core::Json    prompt = Compose(HudAim::Read(), sighting, pad, about);
                g_about = about;
                g_lootUp = QuickLoot::ShowsItemsFor(about);
                std::string         message = prompt.is_null() ? std::string{} : prompt.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
                HudLook::Describe(about);
                if (message != g_message) {
                    SKSE::log::debug("[prompt] {}", message.empty() ? "nothing" : message);
                    g_message = std::move(message);
                }
            }
            const bool shown = !g_message.empty() && shows;
            HudStage::Set(HudStage::Part::kPrompt, shown ? std::string_view{ g_message } : std::string_view{});
        }

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        Clock g_clock;

        class PromptSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "prompt"; }
            Core::Json       Defaults() const override { return { { "opacity", kDefaultOpacity }, { "stealRequiresSneaking", false } }; }
            Core::Json       Panel() const override
            {
                using Core::Json;
                const Json opacity{ { "key", "opacity" }, { "label", "Window opacity" }, { "min", 0 }, { "max", 100 }, { "step", 5 }, { "unit", "%" } };
                const Json stealGuard{ { "key", "stealRequiresSneaking" }, { "label", "Stealing requires sneaking" } };
                return { { "title", "Activation prompt" }, { "fields", Json::array({ opacity, stealGuard }) } };
            }

            // Without the tap nothing says what the crosshair is on, so then the game keeps its rollover.
            bool Enable(const Core::Json& a_settings) override
            {
                if (!HudStage::Join(HudStage::Part::kPrompt)) {
                    return false;
                }
                if (!HudAim::Use(HudAim::User::kPrompt)) {
                    HudStage::Leave(HudStage::Part::kPrompt);
                    return false;
                }
                g_opacity = ReadOpacity(a_settings);
                g_stealRequiresSneaking.store(ReadStealGuard(a_settings), std::memory_order_relaxed);
                EnsureActivateHook();
                g_serial = ~0ull;
                HudLook::ReadReach();
                HudLook::Forget();
                Core::Frame::Use(g_clock);
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_clock);
                g_stealRequiresSneaking.store(false, std::memory_order_relaxed);
                HudLook::Describe({});
                HudAim::Unuse(HudAim::User::kPrompt);
                HudStage::Leave(HudStage::Part::kPrompt);
            }

            void Configure(const Core::Json& a_settings) override
            {
                const int  next = ReadOpacity(a_settings);
                const bool nextGuard = ReadStealGuard(a_settings);
                if (next != g_opacity || nextGuard != g_stealRequiresSneaking.load(std::memory_order_relaxed)) {
                    g_opacity = next;
                    g_stealRequiresSneaking.store(nextGuard, std::memory_order_relaxed);
                    g_serial = ~0ull;
                }
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<PromptSurface>();
    }

    bool StealRequiresSneaking()
    {
        return g_stealRequiresSneaking.load(std::memory_order_relaxed);
    }
}
