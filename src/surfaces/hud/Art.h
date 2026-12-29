#pragma once

#include <algorithm>
#include <cctype>
#include <string_view>

#include "surfaces/hud/ConsumableRules.h"
#include "surfaces/hud/Facts.h"
#include "surfaces/hud/ItemTypeRules.h"

// The painted icon (the page's Art.svelte) for a thing in the world or in an item list, by what kind of thing
// it is: for the activation prompt, the target's bar, inventory/container/barter/gift, and favorites.
// Empty for a kind that has none (falls back to form type on the page).
namespace Lodestar::HudArt
{
    namespace Detail
    {
        [[nodiscard]] inline bool ContainsCI(std::string_view a_haystack, std::string_view a_needle)
        {
            if (a_needle.empty() || a_haystack.size() < a_needle.size()) {
                return false;
            }
            const auto it = std::search(a_haystack.begin(), a_haystack.end(), a_needle.begin(), a_needle.end(),
                [](char a_l, char a_r) {
                    return std::tolower(static_cast<unsigned char>(a_l)) == std::tolower(static_cast<unsigned char>(a_r));
                });
            return it != a_haystack.end();
        }
    }

    [[nodiscard]] inline const char* Of(const RE::TESObjectWEAP& a_weapon)
    {
        using Type = RE::WEAPON_TYPE;
        switch (a_weapon.GetWeaponType()) {
        case Type::kOneHandSword: return "sword";
        case Type::kOneHandDagger: return "dagger";
        case Type::kOneHandAxe: return "war-axe";
        case Type::kOneHandMace: return "mace";
        case Type::kTwoHandSword: return "greatsword";
        // The game files warhammers with the two-handed axes; their keyword tells them apart.
        case Type::kTwoHandAxe: return a_weapon.HasKeywordString("WeapTypeWarhammer") ? "warhammer" : "battleaxe";
        case Type::kBow: return "bow";
        case Type::kStaff: return "staff";
        case Type::kCrossbow: return "crossbow";
        default: return "";
        }
    }

    [[nodiscard]] inline const char* ArmorClassLabel(const RE::TESObjectARMO& a_armor)
    {
        if (a_armor.IsHeavyArmor()) {
            return "Heavy armor";
        }
        if (a_armor.IsLightArmor()) {
            return "Light armor";
        }
        return "Clothing";
    }

    [[nodiscard]] inline ConsumableRules::Kind ConsumableKind(const RE::AlchemyItem& a_item)
    {
        ConsumableRules::KeywordFlags flags;
        for (const auto* keyword : a_item.GetKeywords()) {
            if (keyword && !keyword->formEditorID.empty()) {
                flags.Inspect(std::string_view{ keyword->formEditorID.c_str(), keyword->formEditorID.size() });
            }
        }
        const char*            rawName = a_item.GetName();
        const std::string_view name = rawName ? std::string_view{ rawName } : std::string_view{};
        return ConsumableRules::Classify(a_item.IsPoison(), a_item.IsFood(), flags, name);
    }

    [[nodiscard]] inline const char* ConsumableClassLabel(const RE::AlchemyItem& a_item)
    {
        return ConsumableRules::LabelOf(ConsumableKind(a_item));
    }

    [[nodiscard]] inline ItemTypeRules::BookKind BookKind(const RE::TESObjectBOOK& a_book)
    {
        ItemTypeRules::BookInput input;
        input.teachesSpell = a_book.TeachesSpell();
        input.teachesSkill = a_book.TeachesSkill();
        input.isNoteScroll = a_book.IsNoteScroll();
        input.pickupSoundFormID = a_book.pickupSound ? a_book.pickupSound->GetFormID() : 0;
        if (const char* world = a_book.GetModel(); world && *world) {
            input.worldModel = world;
        }
        if (a_book.inventoryModel) {
            if (const char* inv = a_book.inventoryModel->GetModel(); inv && *inv) {
                input.inventoryModel = inv;
            }
        }
        if (const char* rawName = a_book.GetName(); rawName && *rawName) {
            input.name = rawName;
        }
        for (const auto* keyword : a_book.GetKeywords()) {
            if (keyword && !keyword->formEditorID.empty()) {
                input.keywords.Inspect(std::string_view{ keyword->formEditorID.c_str(), keyword->formEditorID.size() });
            }
        }
        return ItemTypeRules::ClassifyBook(input);
    }

    [[nodiscard]] inline const char* BookClassLabel(const RE::TESObjectBOOK& a_book)
    {
        return ItemTypeRules::BookLabelOf(BookKind(a_book));
    }

    [[nodiscard]] inline ItemTypeRules::MiscKind MiscKind(const RE::TESObjectMISC& a_misc)
    {
        ItemTypeRules::MiscKeywordFlags flags;
        for (const auto* keyword : a_misc.GetKeywords()) {
            if (keyword && !keyword->formEditorID.empty()) {
                flags.Inspect(std::string_view{ keyword->formEditorID.c_str(), keyword->formEditorID.size() });
            }
        }
        const char*            rawName = a_misc.GetName();
        const std::string_view name = rawName ? std::string_view{ rawName } : std::string_view{};
        return ItemTypeRules::ClassifyMisc(a_misc.IsGold(), a_misc.IsLockpick(), flags, name);
    }

    [[nodiscard]] inline const char* MiscClassLabel(const RE::TESObjectMISC& a_misc)
    {
        return ItemTypeRules::MiscLabelOf(MiscKind(a_misc));
    }

    // Per-armor-type and per-slot icon key: Heavy (forged steel), Light (stitched leather), Clothing (fabric),
    // with shared jewelry/shields across all armor types.
    [[nodiscard]] inline const char* ArmorArt(const RE::TESObjectARMO& a_armor)
    {
        using Slot = RE::BIPED_MODEL::BipedObjectSlot;

        if (a_armor.IsShield() || a_armor.HasPartOf(Slot::kShield)) {
            return "shield";
        }
        if (a_armor.HasPartOf(Slot::kRing)) {
            return "ring";
        }
        if (a_armor.HasPartOf(Slot::kAmulet)) {
            return "amulet";
        }

        const bool hasBody = a_armor.HasPartOf(Slot::kBody);
        const bool hasHead = a_armor.HasPartOf(Slot::kHead) || a_armor.HasPartOf(Slot::kHair) || a_armor.HasPartOf(Slot::kLongHair);
        if (!hasBody && !hasHead && a_armor.HasPartOf(Slot::kCirclet)) {
            return "circlet";
        }

        const bool hasHands = a_armor.HasPartOf(Slot::kHands) || a_armor.HasPartOf(Slot::kForearms);
        const bool hasFeet = a_armor.HasPartOf(Slot::kFeet) || a_armor.HasPartOf(Slot::kCalves);
        bool       hasShoulders = a_armor.HasPartOf(Slot::kModShoulder);
        if (!hasBody && !hasShoulders) {
            const char*            rawName = a_armor.GetName();
            const std::string_view name = rawName ? std::string_view{ rawName } : std::string_view{};
            hasShoulders = Detail::ContainsCI(name, "pauldron") || Detail::ContainsCI(name, "shoulder") ||
                           Detail::ContainsCI(name, "spaulder") || Detail::ContainsCI(name, "mantle") ||
                           Detail::ContainsCI(name, "epaulet");
        }

        if (a_armor.IsHeavyArmor()) {
            if (hasBody) return "armor-heavy-body";
            if (hasHead) return "armor-heavy-head";
            if (hasHands) return "armor-heavy-hands";
            if (hasFeet) return "armor-heavy-feet";
            if (hasShoulders) return "armor-heavy-shoulders";
            return "armor-heavy-misc";
        }
        if (a_armor.IsLightArmor()) {
            if (hasBody) return "armor-light-body";
            if (hasHead) return "armor-light-head";
            if (hasHands) return "armor-light-hands";
            if (hasFeet) return "armor-light-feet";
            if (hasShoulders) return "armor-light-shoulders";
            return "armor-light-misc";
        }
        if (hasBody) return "armor-clothing-body";
        if (hasHead) return "armor-clothing-head";
        if (hasHands) return "armor-clothing-hands";
        if (hasFeet) return "armor-clothing-feet";
        if (hasShoulders) return "armor-clothing-shoulders";
        return "armor-clothing-misc";
    }

    // Specific painted icon for any inventory/favorite bound object, or empty when the page's form-type icon is enough.
    [[nodiscard]] inline const char* ObjectArt(const RE::TESForm& a_form)
    {
        switch (a_form.GetFormType()) {
        case RE::FormType::Weapon: {
            const auto* weapon = a_form.As<RE::TESObjectWEAP>();
            return weapon ? Of(*weapon) : "";
        }
        case RE::FormType::Armor: {
            const auto* armor = a_form.As<RE::TESObjectARMO>();
            return armor ? ArmorArt(*armor) : "";
        }
        case RE::FormType::Ammo: return "arrow";
        case RE::FormType::Light: return "torch";
        case RE::FormType::SoulGem: return "soul-gem";
        case RE::FormType::AlchemyItem: {
            const auto* potion = a_form.As<RE::AlchemyItem>();
            return potion ? ConsumableRules::ArtOf(ConsumableKind(*potion)) : "potion-health";
        }
        case RE::FormType::Book: {
            const auto* book = a_form.As<RE::TESObjectBOOK>();
            return book ? ItemTypeRules::BookArtOf(BookKind(*book)) : "";
        }
        case RE::FormType::Misc: {
            const auto* misc = a_form.As<RE::TESObjectMISC>();
            return misc ? ItemTypeRules::MiscArtOf(MiscKind(*misc)) : (a_form.IsGold() ? "gold" : a_form.IsLockpick() ? "lockpick" : "");
        }
        default: return "";
        }
    }

    // The colour an item's name is drawn in, as other games mark their magic items: "enchanted" (blue) for a
    // weapon or a piece of armor with an enchantment, "consumable" (green) for a potion or a poison, a scroll,
    // or a book that teaches a skill or a spell. Empty for the rest. a_entry is the item as it is held, for an
    // enchantment of its own (one the player put on it); null where there is none to read.
    [[nodiscard]] inline const char* Tint(const RE::TESForm& a_form, const RE::InventoryEntryData* a_entry)
    {
        switch (a_form.GetFormType()) {
        case RE::FormType::Weapon: {
            const auto* weapon = a_form.As<RE::TESObjectWEAP>();
            return (weapon && weapon->formEnchanting) || (a_entry && a_entry->IsEnchanted()) ? "enchanted" : "";
        }
        case RE::FormType::Armor: {
            const auto* armor = a_form.As<RE::TESObjectARMO>();
            return (armor && armor->formEnchanting) || (a_entry && a_entry->IsEnchanted()) ? "enchanted" : "";
        }
        case RE::FormType::AlchemyItem: {
            const auto* potion = a_form.As<RE::AlchemyItem>();
            return potion && !potion->IsFood() ? "consumable" : "";
        }
        case RE::FormType::Scroll: return "consumable";
        case RE::FormType::Book: {
            const auto* book = a_form.As<RE::TESObjectBOOK>();
            return book && (book->TeachesSkill() || book->TeachesSpell()) ? "consumable" : "";
        }
        default: return "";
        }
    }

    // The item belongs to someone other than the player: taken without paying, which the game's own card calls
    // stolen. Its owner is on the item itself; a container's owner is not asked (quick loot adds that).
    [[nodiscard]] inline bool Stolen(RE::InventoryEntryData& a_entry)
    {
        auto*        player = RE::PlayerCharacter::GetSingleton();
        RE::TESForm* owner = a_entry.GetOwner();
        return owner && player && !a_entry.IsOwnedBy(player, owner, true);
    }

    [[nodiscard]] inline const char* Of(RE::Actor& a_actor)
    {
        if (a_actor.IsDead()) {
            return "corpse";
        }
        if (a_actor.IsPlayerTeammate()) {
            return "follower";
        }
        if (a_actor.IsHorse()) {
            return "horse";
        }
        if (a_actor.IsChild()) {
            return "child";
        }
        if (a_actor.IsGuard()) {
            return "guard";
        }
        return a_actor.HasKeywordString("ActorTypeNPC") ? "person" : "";
    }

    [[nodiscard]] inline const char* Of(RE::TESObjectREFR& a_reference)
    {
        if (auto* actor = a_reference.As<RE::Actor>()) {
            return Of(*actor);
        }
        const auto* base = a_reference.GetBaseObject();
        if (!base) {
            return "";
        }
        switch (base->GetFormType()) {
        case RE::FormType::Weapon: {
            const auto* weapon = base->As<RE::TESObjectWEAP>();
            return weapon ? Of(*weapon) : "";
        }
        case RE::FormType::Armor: {
            const auto* armor = base->As<RE::TESObjectARMO>();
            return armor ? ArmorArt(*armor) : "armor-heavy-body";
        }
        case RE::FormType::Ammo: return "arrow";
        case RE::FormType::Book: {
            const auto* book = base->As<RE::TESObjectBOOK>();
            return book ? ItemTypeRules::BookArtOf(BookKind(*book)) : "cat-books";
        }
        case RE::FormType::Note: return "note";
        case RE::FormType::Scroll: return "cat-scrolls";
        case RE::FormType::Ingredient:
        case RE::FormType::Tree: return "cat-ingredients";
        case RE::FormType::Flora: {
            if (const auto* flora = base->As<RE::TESFlora>()) {
                const auto* produce = flora->produceItem;
                const char* name = base->GetName();
                const char* editorId = base->GetFormEditorID();
                const char* produceEditorId = produce ? produce->GetFormEditorID() : nullptr;
                if (HudFacts::IsCoinPurseFlora(
                        produce && produce->IsGold(),
                        name ? name : "",
                        editorId ? editorId : "",
                        produceEditorId ? produceEditorId : "")) {
                    return "gold";
                }
            }
            return "cat-ingredients";
        }
        case RE::FormType::AlchemyItem: {
            const auto* potion = base->As<RE::AlchemyItem>();
            return potion ? ConsumableRules::ArtOf(ConsumableKind(*potion)) : "potion-health";
        }
        case RE::FormType::KeyMaster: return "cat-keys";
        case RE::FormType::SoulGem: return "soul-gem";
        case RE::FormType::Light: return "torch";
        case RE::FormType::Misc: {
            const auto* misc = base->As<RE::TESObjectMISC>();
            if (misc) {
                const char* art = ItemTypeRules::MiscArtOf(MiscKind(*misc));
                return art && *art ? art : "clutter";
            }
            return base->IsGold() ? "gold" : base->IsLockpick() ? "lockpick" : "clutter";
        }
        case RE::FormType::Container: return "chest";
        case RE::FormType::Door: return "map-door";
        default: return "";
        }
    }
}
