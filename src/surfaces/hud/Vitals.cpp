#include "surfaces/hud/Vitals.h"

#include <chrono>

#include "core/Frame.h"
#include "core/Hud.h"
#include "core/HudVeil.h"
#include "core/Stillness.h"
#include "core/TrueHud.h"
#include "surfaces/hud/Art.h"
#include "surfaces/hud/Rules.h"
#include "surfaces/hud/Stage.h"
#include "surfaces/portraits/Portraits.h"

namespace Lodestar::Vitals
{
    namespace
    {
        using HudRules::Bar;
        using HudRules::Piece;

        // The game's own bars and its arrow count. Their timelines run on under the veil.
        Core::HudVeil g_veil{ "vitals",
            { "Health", "Magica", "Stamina", "LeftChargeMeterAnim", "RightChargeMeterAnim", "ArrowInfoInstance" } };

        std::string g_charges;          // the charges as last written to the log
        std::string g_style = "frost";  // "frost" (Frost Aperture) or "chalkline" (Chalkline)

        // Plain snapshot compared each frame before building or serialising JSON.
        struct Snapshot
        {
            bool          hasHealth = false;
            int           healthVal = 0, healthMax = 0;
            Core::TrueHudRules::BarVisual healthVis;
            bool          hasMagicka = false;
            int           magickaVal = 0, magickaMax = 0;
            Core::TrueHudRules::BarVisual magickaVis;
            bool          hasStamina = false;
            int           staminaVal = 0, staminaMax = 0;
            Core::TrueHudRules::BarVisual staminaVis;
            bool          hasSpecial = false;
            int           specialVal = 0, specialMax = 0;
            Core::TrueHudRules::BarVisual specialVis;
            bool          hasLeft = false;
            int           leftVal = 0, leftMax = 0;
            std::string_view leftArt;
            bool          hasRight = false;
            int           rightVal = 0, rightMax = 0;
            std::string_view rightArt;
            bool          hasAmmo = false;
            std::string   ammoName;
            int           ammoCount = 0;
            std::string   raceId;
            std::uint16_t level = 0;
            int           xp = 0;
            std::string   style;
            std::string   name;
            std::string   file;
            bool          still = false;

            bool operator==(const Snapshot&) const = default;
        };

        void ApplyStyle(const Core::Json& a_settings)
        {
            const std::string raw = a_settings.is_object() && a_settings.contains("style") && a_settings["style"].is_string() ?
                                        a_settings["style"].get<std::string>() :
                                        std::string{};
            g_style = HudRules::PlayerStyle(raw);
        }

        Snapshot g_last;
        bool     g_hasLast = false;

        constexpr auto                        kAmmoRefresh = std::chrono::milliseconds(200);
        RE::FormID                            g_ammoForm = 0;
        int                                   g_ammoCount = 0;
        std::chrono::steady_clock::time_point g_ammoAt;

        std::uint64_t                         g_portraitGen = 0;
        bool                                  g_hasPortrait = false;
        Portraits::Portrait                   g_portrait;

        Core::Json Sent(const Bar& a_bar)
        {
            return { { "value", a_bar.value }, { "max", a_bar.max } };
        }

        void AppendVisual(Core::Json& a_obj, const Core::TrueHudRules::BarVisual& a_vis)
        {
            if (a_vis.bar) {
                a_obj["color"] = Core::TrueHudRules::HexColor(*a_vis.bar);
            }
            if (a_vis.phantom) {
                a_obj["trail"] = Core::TrueHudRules::HexColor(*a_vis.phantom);
            }
            if (a_vis.background) {
                a_obj["bg"] = Core::TrueHudRules::HexColor(*a_vis.background);
            }
            if (a_vis.flash) {
                a_obj["flashColor"] = Core::TrueHudRules::HexColor(*a_vis.flash);
            }
            if (a_vis.flashSeq > 0) {
                a_obj["flash"] = a_vis.flashSeq;
                if (a_vis.flashLong) {
                    a_obj["flashLong"] = true;
                }
            }
        }

        // One of the player's three attributes: what is left of it, of the most it can be now. The most is
        // the value with its lasting changes and its passing ones (a potion of fortify health).
        Bar Attribute(RE::PlayerCharacter& a_player, RE::ActorValue a_value)
        {
            const auto* values = a_player.AsActorValueOwner();
            return values ? HudRules::Rounded(values->GetActorValue(a_value), a_player.GetActorValueMax(a_value)) : Bar{};
        }

        // The most charge the weapon in a hand holds: an enchantment the player put on it says so itself,
        // one the weapon was made with says so on the weapon. 0 for a weapon with no enchantment.
        float FullCharge(const RE::InventoryEntryData& a_entry, const RE::TESObjectWEAP& a_weapon, bool a_left)
        {
            const auto wornType = a_left ? RE::ExtraDataType::kWornLeft : RE::ExtraDataType::kWorn;
            if (a_entry.extraLists) {
                for (const auto* extra : *a_entry.extraLists) {
                    if (!extra || !extra->HasType(wornType)) {
                        continue;
                    }
                    const auto* own = extra->GetByType<RE::ExtraEnchantment>();
                    if (own && own->enchantment && own->charge) {
                        return static_cast<float>(own->charge);
                    }
                    break;
                }
            }
            return a_weapon.formEnchanting ? static_cast<float>(a_weapon.amountofEnchantment) : 0.0f;
        }

        // The charge left in the enchanted weapon in one hand, or no bar when that hand holds none, and the
        // icon of the weapon's kind. Belief, not seen running: the game keeps the charge left of what each
        // hand holds in the actor values RightItemCharge and LeftItemCharge, in the units of the
        // enchantment's capacity.
        struct Held
        {
            Bar         bar;
            const char* art = "";
        };

        Held Charge(RE::PlayerCharacter& a_player, bool a_left)
        {
            const auto* entry = a_player.GetEquippedEntryData(a_left);
            const auto* weapon = entry && entry->object ? entry->object->As<RE::TESObjectWEAP>() : nullptr;
            const auto* values = a_player.AsActorValueOwner();
            // A weapon of two hands is the right hand's.
            if (!weapon || !values || (a_left && entry == a_player.GetEquippedEntryData(false))) {
                return {};
            }
            const float full = FullCharge(*entry, *weapon, a_left);
            if (full <= 0.0f) {
                return {};
            }
            return { HudRules::Rounded(values->GetActorValue(a_left ? RE::ActorValue::kLeftItemCharge : RE::ActorValue::kRightItemCharge),
                         full),
                HudArt::Of(*weapon) };
        }

        // Game thread, once a frame.
        void Update()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !HudStage::InPlay()) {
                g_hasLast = false;
                g_ammoForm = 0;
                g_ammoAt = {};
                HudStage::Set(HudStage::Part::kVitals, {});
                return;
            }
            const std::string mode = Core::Hud::Mode();
            Snapshot          snap;

            // The three bars are always drawn where the HUD's mode shows them, full or not.
            const bool trueHudActive = Core::TrueHud::Active();
            const auto playerHandle = player->GetHandle();
            const Bar  health = Attribute(*player, RE::ActorValue::kHealth);
            if (health.max > 0 && HudRules::Shows(Piece::kHealth, mode)) {
                snap.hasHealth = true;
                snap.healthVal = health.value;
                snap.healthMax = health.max;
                if (trueHudActive) {
                    snap.healthVis = Core::TrueHud::QueryBarVisual(playerHandle, RE::ActorValue::kHealth);
                }
            }
            const Bar magicka = Attribute(*player, RE::ActorValue::kMagicka);
            if (magicka.max > 0 && HudRules::Shows(Piece::kMagicka, mode)) {
                snap.hasMagicka = true;
                snap.magickaVal = magicka.value;
                snap.magickaMax = magicka.max;
                if (trueHudActive) {
                    snap.magickaVis = Core::TrueHud::QueryBarVisual(playerHandle, RE::ActorValue::kMagicka);
                }
            }
            const Bar stamina = Attribute(*player, RE::ActorValue::kStamina);
            if (stamina.max > 0 && HudRules::Shows(Piece::kStamina, mode)) {
                snap.hasStamina = true;
                snap.staminaVal = stamina.value;
                snap.staminaMax = stamina.max;
                if (trueHudActive) {
                    snap.staminaVis = Core::TrueHud::QueryBarVisual(playerHandle, RE::ActorValue::kStamina);
                }
            }
            if (trueHudActive && HudRules::Shows(Piece::kHealth, mode)) {
                const auto special = Core::TrueHud::QuerySpecial(*player, true, player->IsInCombat());
                if (special.visible) {
                    snap.hasSpecial = true;
                    snap.specialVal = special.value;
                    snap.specialMax = special.max;
                    snap.specialVis = special.visual;
                }
            }

            // A weapon's charge and the arrows show only while the weapon is out, as the game's do.
            const auto* state = player->AsActorState();
            if (state && state->IsWeaponDrawn()) {
                const auto [left, leftArt] = Charge(*player, true);
                const auto [right, rightArt] = Charge(*player, false);
                if (left.max > 0 && HudRules::Shows(Piece::kLeftCharge, mode)) {
                    snap.hasLeft = true;
                    snap.leftVal = left.value;
                    snap.leftMax = left.max;
                    snap.leftArt = leftArt;
                }
                if (right.max > 0 && HudRules::Shows(Piece::kRightCharge, mode)) {
                    snap.hasRight = true;
                    snap.rightVal = right.value;
                    snap.rightMax = right.max;
                    snap.rightArt = rightArt;
                }
                if (spdlog::should_log(spdlog::level::debug) && (left.max > 0 || right.max > 0)) {
                    if (std::string charges = std::format("left {} of {}, right {} of {}", left.value, left.max, right.value, right.max);
                        charges != g_charges) {
                        SKSE::log::debug("[vitals] charge: {}", charges);
                        g_charges = std::move(charges);
                    }
                }

                const auto* held = player->GetEquippedObject(false);
                const auto* weapon = held ? held->As<RE::TESObjectWEAP>() : nullptr;
                auto*       ammo = weapon && (weapon->IsBow() || weapon->IsCrossbow()) ? player->GetCurrentAmmo() : nullptr;
                if (ammo && HudRules::Shows(Piece::kArrows, mode)) {
                    const auto       now = std::chrono::steady_clock::now();
                    const RE::FormID ammoId = ammo->GetFormID();
                    if (ammoId != g_ammoForm || g_ammoAt == std::chrono::steady_clock::time_point{} || now - g_ammoAt >= kAmmoRefresh) {
                        g_ammoForm = ammoId;
                        g_ammoCount = (std::max)(player->GetItemCount(ammo), 0);
                        g_ammoAt = now;
                    }
                    const char* name = ammo->GetFullName();
                    snap.hasAmmo = true;
                    snap.ammoName = name ? name : "";
                    snap.ammoCount = g_ammoCount;
                } else {
                    g_ammoForm = 0;
                    g_ammoAt = {};
                }
            } else {
                g_ammoForm = 0;
                g_ammoAt = {};
            }

            const bool any = snap.hasHealth || snap.hasMagicka || snap.hasStamina || snap.hasSpecial || snap.hasLeft || snap.hasRight || snap.hasAmmo;
            if (any) {
                const auto* race = player->GetRace();
                const char* id = race ? race->GetFormEditorID() : nullptr;
                snap.raceId = id ? id : "";
                snap.level = player->GetLevel();
                const auto* skills = player->GetInfoRuntimeData().skills;
                const auto* skillData = skills ? skills->data : nullptr;
                snap.xp = skillData ? HudRules::XpPercent(skillData->xp, skillData->levelThreshold) : 0;
                snap.style = g_style;
                const auto gen = Portraits::Generation();
                if (!g_hasPortrait || gen != g_portraitGen) {
                    g_portrait = Portraits::PlayerPortrait();
                    g_portraitGen = gen;
                    g_hasPortrait = true;
                }
                snap.name = g_portrait.name;
                snap.file = g_portrait.file;
                snap.still = Stillness::Still();
            }

            if (g_hasLast && snap == g_last) {
                return;
            }
            g_last = snap;
            g_hasLast = true;

            if (!any) {
                HudStage::Set(HudStage::Part::kVitals, {});
                return;
            }

            Core::Json message = Core::Json::object();
            if (snap.hasHealth) {
                message["health"] = Sent({ snap.healthVal, snap.healthMax });
                AppendVisual(message["health"], snap.healthVis);
            }
            if (snap.hasMagicka) {
                message["magicka"] = Sent({ snap.magickaVal, snap.magickaMax });
                AppendVisual(message["magicka"], snap.magickaVis);
            }
            if (snap.hasStamina) {
                message["stamina"] = Sent({ snap.staminaVal, snap.staminaMax });
                AppendVisual(message["stamina"], snap.staminaVis);
            }
            if (snap.hasSpecial) {
                message["special"] = Sent({ snap.specialVal, snap.specialMax });
                AppendVisual(message["special"], snap.specialVis);
            }
            if (snap.hasLeft) {
                message["left"] = Sent({ snap.leftVal, snap.leftMax });
                message["left"]["art"] = snap.leftArt;
            }
            if (snap.hasRight) {
                message["right"] = Sent({ snap.rightVal, snap.rightMax });
                message["right"]["art"] = snap.rightArt;
            }
            if (snap.hasAmmo) {
                message["ammo"] = { { "name", snap.ammoName }, { "count", snap.ammoCount } };
            }
            message["raceId"] = snap.raceId;
            message["level"] = snap.level;
            message["xp"] = snap.xp;
            message["style"] = snap.style;
            message["name"] = snap.name;
            message["file"] = snap.file;
            if (snap.still) {
                message["still"] = true;
            }

            HudStage::Set(HudStage::Part::kVitals, message.dump(-1, ' ', false, Core::Json::error_handler_t::replace));
        }

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        Clock g_clock;

        class VitalsSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "vitals"; }
            Core::Json       Defaults() const override { return { { "style", "frost" } }; }
            Core::Json       Panel() const override
            {
                return { { "title", "Health, magicka and stamina" },
                    { "fields", Core::Json::array({ Core::Json{ { "key", "style" }, { "label", "Player frame" },
                                    { "choices", Core::Json::array({ Core::Json{ { "value", "frost" }, { "label", "Frost Aperture" } },
                                                     Core::Json{ { "value", "chalkline" }, { "label", "Chalkline" } } }) } } }) } };
            }

            // Without the veil the game's bars would be drawn under the page's, so then the game keeps them.
            bool Enable(const Core::Json& a_settings) override
            {
                ApplyStyle(a_settings);
                if (!HudStage::Join(HudStage::Part::kVitals)) {
                    return false;
                }
                if (!g_veil.Install()) {
                    HudStage::Leave(HudStage::Part::kVitals);
                    return false;
                }
                Stillness::Use();
                Core::Frame::Use(g_clock);
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_clock);
                Stillness::Unuse();
                g_hasLast = false;
                g_ammoForm = 0;
                g_ammoAt = {};
                g_veil.Remove();
                HudStage::Leave(HudStage::Part::kVitals);
            }

            void Configure(const Core::Json& a_settings) override { ApplyStyle(a_settings); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<VitalsSurface>();
    }
}
