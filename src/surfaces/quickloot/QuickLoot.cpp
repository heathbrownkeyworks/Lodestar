#include "surfaces/quickloot/QuickLoot.h"

#include <atomic>

#include "core/Frame.h"
#include "core/Hud.h"
#include "core/HudView.h"
#include "core/InputMap.h"
#include "core/KeyNames.h"
#include "surfaces/book/Book.h"
#include "surfaces/hud/Prompt.h"
#include "surfaces/hud/Rules.h"
#include "surfaces/hud/Stage.h"
#include "surfaces/quickloot/Input.h"
#include "surfaces/quickloot/Inventory.h"

namespace Lodestar::QuickLoot
{
    namespace
    {
        // How often the panel that is up reads its target again, for what changes while the crosshair stays on
        // it: a follower takes something, a script adds something, the player's carry weight. Player actions set
        // g_force for an immediate reread.
        constexpr auto kReadEvery = std::chrono::milliseconds(1000);

        Core::HudView g_view{ "quickloot", { .fullscreen = true, .clickThrough = true } };
        bool          g_listening = false;

        // Game thread.
        Core::Json                            g_settings = Core::Json::object();
        RE::ObjectRefHandle                   g_picked;  // what the crosshair is on
        RE::ObjectRefHandle                   g_handle;  // what is looted through it: itself, or an ash pile's body
        std::uint64_t                         g_id = 0;  // counts the targets
        Indexes                               g_indexes;
        std::vector<Item>                     g_items;  // what the panel lists now
        bool                                  g_pad = false;
        bool                                  g_sneaking = false;
        bool                                  g_force = true;  // read and send at the next frame
        std::chrono::steady_clock::time_point g_readAt;
        bool                                  g_shown = false;
        bool                                  g_itemsUp = false;  // shown, with items
        std::string                           g_message;          // what the page has

        // The index the page selected last, from the page's thread. -1 for none.
        std::atomic<std::int64_t> g_selected{ -1 };

        void OnSelect(MAGELIGHT_API::ViewId, const char* a_argument, void*)
        {
            const std::string_view text = a_argument ? a_argument : "";
            if (!text.starts_with("select|")) {
                return;
            }
            std::int64_t index = -1;
            const auto   number = text.substr(7);
            if (std::from_chars(number.data(), number.data() + number.size(), index).ec != std::errc{}) {
                index = -1;
            }
            g_selected = index;
        }

        // Hides the panel and gives the game its keys back.
        void Hide()
        {
            Input::Unblock();
            if (g_shown) {
                g_view.Hide();
            }
            g_shown = false;
            g_itemsUp = false;
            g_message.clear();
            g_items.clear();
        }

        std::vector<std::string> Words(const Core::Json& a_words)
        {
            std::vector<std::string> words;
            for (const auto& word : a_words) {
                if (word.is_string()) {
                    words.push_back(word.get<std::string>());
                }
            }
            return words;
        }

        std::string Word(const char* a_key)
        {
            const auto& value = g_settings.contains(a_key) ? g_settings[a_key] : Core::Json{};
            return value.is_string() ? value.get<std::string>() : SettingDefaults()[a_key].get<std::string>();
        }

        // Reads the target and sends the page what it shows. Game thread.
        void Send(RE::TESObjectREFR& a_target)
        {
            Facts facts = FactsOf(a_target);
            facts.empty = false;
            if (!Shows(facts, g_settings)) {
                Hide();
                return;
            }
            const bool steal = Stealing(a_target);
            const auto* player = RE::PlayerCharacter::GetSingleton();
            const bool stealBlocked = steal && Prompt::StealRequiresSneaking() && (!player || !player->IsSneaking());
            g_indexes.Begin(g_id);
            std::vector<Item> items = Read(a_target, g_indexes, steal);
            facts.empty = items.empty();
            if (!Shows(facts, g_settings)) {
                Hide();
                return;
            }

            State state;
            state.id = g_id;
            const char* name = a_target.GetDisplayFullName();
            state.title = name ? name : "";
            state.steal = steal;
            state.stealBlocked = stealBlocked;
            state.items = std::move(items);
            std::tie(state.carryNow, state.carryMost) = Carry();
            state.pad = g_pad;
            const auto* events = RE::UserEvents::GetSingleton();
            state.take = events ? Words(Core::InputMap::Keys(RE::UserEvents::INPUT_CONTEXT_ID::kGameplay, events->activate)) : std::vector<std::string>{};
            state.takeAll = { Word("keyTakeAll") };
            state.search = { Word("keySearch") };
            state.settings = g_settings;

            std::string message = Message(state);
            if (!g_shown || message != g_message) {
                if (!g_view.Show("quickloot", message)) {
                    // The page has yet to mount: try again next frame.
                    g_force = true;
                    return;
                }
                SKSE::log::debug("[quickloot] {} ({}): {} items", state.title, g_id, state.items.size());
                g_message = std::move(message);
                g_shown = true;
            }
            g_items = std::move(state.items);
            g_itemsUp = !g_items.empty();
            // The keys are taken only while there is something to take: on an empty panel Activate opens the
            // container as it would without quick loot.
            if (g_itemsUp) {
                const auto* controls = RE::ControlMap::GetSingleton();
                Input::Block(controls ? controls->GetMappedKey("Activate", RE::INPUT_DEVICE::kKeyboard) : 0,
                    Core::KeyCode(Word("keyTakeAll")), Core::KeyCode(Word("keySearch")));
            } else {
                Input::Unblock();
            }
        }

        // Takes every one of the listed item a_form, and reads the target again at the next frame.
        void TakeForm(RE::TESObjectREFR& a_target, std::uint32_t a_form, bool a_steal)
        {
            if (auto* object = RE::TESForm::LookupByID<RE::TESBoundObject>(a_form)) {
                TakeObject(a_target, *object, a_steal);
            }
            g_force = true;
        }

        // Game thread, once a frame.
        void Update()
        {
            // As the prompt has it, but on horseback too when "mounted" lets it: the game hides its rollover
            // there, and quick loot takes without it.
            const std::string mode = Core::Hud::Mode();
            const bool        horse = mode == "HorseMode" || mode == "WarHorseMode";
            const bool        inPlay = HudStage::InPlay() && (HudRules::Shows(HudRules::Piece::kRollover, mode) ||
                                                             (horse && g_settings.value("mounted", false)));
            RE::NiPointer<RE::TESObjectREFR> target;
            g_picked = {};
            if (inPlay) {
                if (const auto* pick = RE::CrosshairPickData::GetSingleton()) {
                    if (const auto picked = pick->GetActiveTarget().get()) {
                        target = Lootable(*picked);
                        g_picked = picked->GetHandle();
                    }
                }
            }
            const RE::ObjectRefHandle handle = target ? target->GetHandle() : RE::ObjectRefHandle{};
            if (handle != g_handle) {
                g_handle = handle;
                g_force = true;
                if (handle) {
                    ++g_id;
                    g_selected = -1;
                }
            }
            if (!target) {
                Hide();
                return;
            }

            auto*      devices = RE::BSInputDeviceManager::GetSingleton();
            const bool pad = devices && devices->IsGamepadEnabled();
            const auto* player = RE::PlayerCharacter::GetSingleton();
            const bool sneaking = player && player->IsSneaking();
            const auto now = std::chrono::steady_clock::now();
            if (g_force || pad != g_pad || sneaking != g_sneaking || now - g_readAt >= kReadEvery) {
                g_force = false;
                g_pad = pad;
                g_sneaking = sneaking;
                g_readAt = now;
                Send(*target);
            }
        }

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        Clock g_clock;

        class QuickLootSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "quickloot"; }
            Core::Json       Defaults() const override { return SettingDefaults(); }
            Core::Json       Panel() const override { return { { "title", "FastLoot" }, { "fields", SettingFields() } }; }

            bool Enable(const Core::Json& a_settings) override
            {
                if (!g_view.Create() || !Input::Start()) {
                    return false;
                }
                if (!g_listening) {
                    g_view.Listen("lootselect", OnSelect);
                    g_listening = true;
                }
                g_settings = a_settings;
                g_handle = {};
                g_force = true;
                Core::Frame::Use(g_clock);
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_clock);
                Hide();
                Input::Stop();
                g_handle = {};
            }

            void Configure(const Core::Json& a_settings) override
            {
                g_settings = a_settings;
                g_force = true;
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<QuickLootSurface>();
    }

    void Take()
    {
        const auto target = g_handle.get();
        const auto selected = g_selected.load();
        if (!g_itemsUp || !target || selected < 0) {
            return;
        }
        if (target->IsDeleted() || target->IsDisabled()) {
            Hide();
            return;
        }
        Facts facts = FactsOf(*target);
        facts.empty = false;
        if (!Shows(facts, g_settings)) {
            Hide();
            return;
        }
        const bool  steal = Stealing(*target);
        const auto* player = RE::PlayerCharacter::GetSingleton();
        if (steal && Prompt::StealRequiresSneaking() && (!player || !player->IsSneaking())) {
            return;
        }
        if (const Item* item = ItemAt(g_items, static_cast<std::uint32_t>(selected))) {
            if (item->drop != 0) {
                TakeDropped(*target, item->drop);
                g_force = true;
            } else {
                TakeForm(*target, item->form, steal);
            }
        } else {
            SKSE::log::debug("[quickloot] Take: item {} is no longer listed: nothing taken", selected);
        }
    }

    void TakeAll()
    {
        const auto target = g_handle.get();
        if (!g_itemsUp || !target) {
            return;
        }
        if (target->IsDeleted() || target->IsDisabled()) {
            Hide();
            return;
        }
        Facts facts = FactsOf(*target);
        facts.empty = false;
        if (!Shows(facts, g_settings)) {
            Hide();
            return;
        }
        const bool  steal = Stealing(*target);
        const auto* player = RE::PlayerCharacter::GetSingleton();
        if (steal && Prompt::StealRequiresSneaking() && (!player || !player->IsSneaking())) {
            return;
        }
        TakeAllObjects(*target, g_items, steal);
        g_force = true;
    }

    void Search()
    {
        const auto target = g_handle.get();
        const auto* player = RE::PlayerCharacter::GetSingleton();
        if (target && Stealing(*target) && Prompt::StealRequiresSneaking() && (!player || !player->IsSneaking())) {
            return;
        }
        const auto* pick = RE::CrosshairPickData::GetSingleton();
        if (!g_itemsUp || !pick || pick->GetActiveTarget() != g_picked) {
            // The crosshair has moved on since the press: what it is on now is not what the panel showed.
            return;
        }
        Hide();
        if (auto* me = RE::PlayerCharacter::GetSingleton()) {
            me->ActivatePickRef();
        }
    }

    void ReadSelectedBook()
    {
        const auto target = g_handle.get();
        const auto selected = g_selected.load();
        if (!g_itemsUp || !target || selected < 0) {
            return;
        }
        const Item* item = ItemAt(g_items, static_cast<std::uint32_t>(selected));
        if (!item || !item->readableBook) {
            Take();
            return;
        }
        if (auto* book = RE::TESForm::LookupByID<RE::TESObjectBOOK>(item->form)) {
            Hide();
            Book::OpenReadOnly(book);
        }
    }

    void Reread()
    {
        g_force = true;
    }

    void Move(bool a_up)
    {
        if (g_itemsUp) {
            g_view.Send("lootkey", a_up ? "up" : "down");
        }
    }

    bool ShowsItemsFor(RE::ObjectRefHandle a_reference)
    {
        return g_itemsUp && a_reference && (a_reference == g_handle || a_reference == g_picked);
    }
}
