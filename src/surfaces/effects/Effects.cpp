#include "surfaces/effects/Effects.h"

#include <algorithm>
#include <cmath>

#include "core/Hud.h"
#include "core/HudView.h"
#include "surfaces/effects/Survival.h"

namespace Lodestar::Effects
{
    namespace
    {
        // How often the player's effects are read. The page is sent the list only when it has changed, so
        // it gets one message a second while a time is running and none while the game is paused.
        constexpr auto kEvery = std::chrono::seconds(1);

        // Effects drawn at once: the survival rows first, then the soonest to end. Six keep the column clear of the quest tracker,
        // which stands 400 down under it.
        constexpr std::size_t   kMost = 6;
        constexpr std::uint32_t kSetMode = 23;  // HUD_MESSAGE_TYPE: the HUD enters or leaves a mode

        // The whole screen, so the page can put the list where it likes. Shown only while it has an effect.
        Core::HudView g_view{ "effects", { .fullscreen = true, .clickThrough = true } };

        // An effect is drawn once it has this many seconds left or fewer. 0 draws it for its whole time.
        std::atomic<float> g_showBelow{ 180.0f };

        // Survival needs and diseases are drawn (Survival.h), the setting "survival".
        std::atomic_bool g_survival{ true };

        std::atomic_bool g_due{ false };  // read again at the next frame, without waiting out the second
        std::string      g_sent;  // what the page has now. Game thread.

        struct Row
        {
            std::uint32_t id;
            std::string   name;
            float         left;
            float         total;
            bool          harm;
            // What the page picks the effect's icon by, each the game's own number and -1 for none: what cast
            // it (the spell type of its spell, potion or poison), its archetype, the actor value that resists
            // it, the actor value it works on, and the skill it belongs to.
            int from;
            int arch;
            int resist;
            int av;
            int school;
            // A survival row (Survival::Row): no time, its need, how bad, its bar, warming. need is set only then.
            std::optional<Survival::Need> need;
            int                           stage = 0;
            std::optional<float>          part;
            bool                          warming = false;
        };

        // The HUD modes in which the game draws its own meters and compass: the list is up with them, and
        // down in a menu, in dialogue, on the map. Unknown (no hook on the HUD) counts as up.
        bool ModeShows(const std::string& a_mode)
        {
            constexpr std::string_view kShown[] = { "", "All", "StealthMode", "Favor", "Swimming", "HorseMode", "WarHorseMode" };
            return std::ranges::find(kShown, std::string_view{ a_mode }) != std::end(kShown);
        }

        int WholeSeconds(float a_seconds)
        {
            if (!std::isfinite(a_seconds)) {
                return 0;
            }
            return static_cast<int>(std::ceil(std::clamp(a_seconds, 0.0f, 1.0e9f)));
        }

        std::vector<Row> Read()
        {
            std::vector<Row> rows;
            auto*            player = RE::PlayerCharacter::GetSingleton();
            auto*            effects = player ? player->AsMagicTarget()->GetActiveEffectList() : nullptr;
            if (!effects) {
                return rows;
            }
            const float below = g_showBelow;
            for (const auto* effect : *effects) {
                const auto* base = effect ? effect->GetBaseObject() : nullptr;
                if (!base || effect->duration <= 0.0f ||
                    effect->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled) ||
                    base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI)) {
                    continue;
                }
                const float left = effect->duration - effect->elapsedSeconds;
                if (!std::isfinite(left) || left <= 0.0f || (below > 0.0f && left > below)) {
                    continue;
                }
                const char* name = base->GetFullName();
                if ((!name || !*name) && effect->spell) {
                    name = effect->spell->GetFullName();
                }
                if (name && *name) {
                    rows.push_back({ effect->usUniqueID, name, left, effect->duration, base->IsDetrimental(),
                        effect->spell ? static_cast<int>(effect->spell->GetSpellType()) : -1,
                        static_cast<int>(base->data.archetype),
                        static_cast<int>(base->data.resistVariable),
                        static_cast<int>(base->data.primaryAV),
                        static_cast<int>(base->data.associatedSkill) });
                }
            }
            if (g_survival) {
                for (auto& lasting : Survival::Read()) {
                    Row row{ lasting.id, std::move(lasting.name), 0, 0, true, -1, -1, -1, -1, -1 };
                    row.need = lasting.need;
                    row.stage = lasting.stage;
                    row.part = lasting.part;
                    row.warming = lasting.warming;
                    rows.push_back(std::move(row));
                }
            }
            const auto place = [](const Row& a_row) {
                return Survival::Place{ a_row.need.has_value(), a_row.need.value_or(Survival::Need::kHunger), a_row.stage, a_row.left };
            };
            std::ranges::stable_sort(rows, [&](const Row& a_one, const Row& a_other) { return Survival::Sooner(place(a_one), place(a_other)); });
            if (rows.size() > kMost) {
                rows.resize(kMost);
            }
            return rows;
        }

        // Game thread.
        void Update()
        {
            if (!Core::Hud::Visible() || !ModeShows(Core::Hud::Mode())) {
                if (!g_sent.empty()) {
                    g_sent.clear();
                    g_view.Hide();
                }
                return;
            }
            if (!g_view.Ready()) {
                g_view.Wake();
                return;
            }
            const auto rows = Read();
            if (rows.empty()) {
                if (!g_sent.empty()) {
                    g_sent.clear();
                    g_view.Hide();
                }
                return;
            }
            Core::Json list = Core::Json::array();
            for (const Row& row : rows) {
                if (row.need) {
                    // A survival row: no time; part -1 for no bar, in hundredths so a small change sends nothing.
                    Core::Json lasting{ { "id", row.id }, { "name", row.name }, { "need", Survival::NameOf(*row.need) },
                        { "stage", row.stage }, { "part", row.part ? std::round(*row.part * 100.0f) / 100.0f : -1.0f } };
                    if (row.warming) {
                        lasting["warming"] = true;
                    }
                    list.push_back(std::move(lasting));
                    continue;
                }
                list.push_back({ { "id", row.id },
                    { "name", row.name },
                    { "left", WholeSeconds(row.left) },
                    { "total", WholeSeconds(row.total) },
                    { "harm", row.harm },
                    { "from", row.from },
                    { "arch", row.arch },
                    { "resist", row.resist },
                    { "av", row.av },
                    { "school", row.school } });
            }
            std::string message = list.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
            // A page that is not up yet is tried again at the next read.
            if (message != g_sent && g_view.Show("effects", message)) {
                if (g_sent.empty()) {
                    SKSE::log::debug("[effects] up: {}", message);
                }
                g_sent = std::move(message);
            }
        }

        // The game polls its input once a frame, on the game thread, and tells its sinks even when no key
        // moved: the surface's clock. All but one call a second, or one after a HUD mode change, only reads
        // the time.
        class Clock final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const*, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                const auto now = std::chrono::steady_clock::now();
                if (g_due.exchange(false) || now - _read >= kEvery) {
                    _read = now;
                    Update();
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            std::chrono::steady_clock::time_point _read;
        };

        // Keeps Core's hook on the HUD in, so the HUD's mode is known, and has the list follow a mode change
        // at once: it must not sit over a menu for the rest of a second.
        class ModeEar final : public Core::Hud::Tap
        {
        public:
            bool OnHudMessage(RE::HUDMenu&, RE::UIMessage& a_message) override
            {
                if (const auto* data = Core::Hud::AsHudData(a_message); data && data->type.underlying() == kSetMode) {
                    g_due = true;
                }
                return false;
            }
        };

        Clock   g_clock;
        ModeEar g_modeEar;
        bool    g_hearing = false;

        void SetShowBelow(const Core::Json& a_settings)
        {
            g_showBelow = std::clamp(a_settings.value("showBelow", 180.0f), 0.0f, 3600.0f);
            const auto survival = a_settings.find("survival");
            g_survival = survival == a_settings.end() || !survival->is_boolean() || survival->get<bool>();
            g_due = true;
        }

        class EffectsSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "effects"; }
            Core::Json       Defaults() const override { return { { "showBelow", 180 }, { "survival", true } }; }

            Core::Json Panel() const override
            {
                return { { "title", "Active effects" },
                    { "fields", Core::Json::array({ { { "key", "showBelow" }, { "label", "Show once this little is left (0: always)" },
                                                        { "min", 0 }, { "max", 3600 }, { "step", 10 }, { "unit", "s" } },
                                    { { "key", "survival" }, { "label", "Survival needs and diseases" } } }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                g_view.OnReadyDo([] {
                    g_sent.clear();
                    g_due = true;
                });
                if (!g_view.Create()) {
                    return false;
                }
                SetShowBelow(a_settings);
                // Without the hook (VR) the list cannot follow the HUD's modes, and stays up through them.
                g_hearing = Core::Hud::Use(g_modeEar);
                RE::BSInputDeviceManager::GetSingleton()->AddEventSink(&g_clock);
                return true;
            }

            void Disable() override
            {
                RE::BSInputDeviceManager::GetSingleton()->RemoveEventSink(&g_clock);
                if (g_hearing) {
                    Core::Hud::Unuse(g_modeEar);
                    g_hearing = false;
                }
                g_sent.clear();
                g_view.Hide();
            }

            void Configure(const Core::Json& a_settings) override { SetShowBelow(a_settings); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<EffectsSurface>();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
            Survival::Reset();
            g_sent.clear();
            g_view.Hide();
            g_due = true;
        }
    }
}
