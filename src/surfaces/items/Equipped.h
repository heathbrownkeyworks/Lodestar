#pragma once

#include <array>
#include <cstdint>
#include <utility>

#include "core/Settings.h"
#include "surfaces/hud/Art.h"

// What the player has equipped where an item would go, for the Currently Equipped comparison of the item menus
// and quick loot: the weapon in hand for a weapon, and for armor what is worn in the first of its slots.
namespace Lodestar::Items
{
    class Equipped
    {
    public:
        // Reads the actor's hands and every armor slot once (defaults to the player), so that each item of a
        // long list is only looked up: a container can hold hundreds.
        explicit Equipped(RE::Actor* a_actor = RE::PlayerCharacter::GetSingleton())
        {
            if (!a_actor) {
                return;
            }
            for (const bool left : { false, true }) {
                auto* held = a_actor->GetEquippedEntryData(left);
                if (held && held->object && held->object->IsWeapon()) {
                    _weapon = held;
                    break;
                }
            }
            auto* changes = a_actor->GetInventoryChanges();
            if (!changes || !changes->entryList) {
                return;
            }
            for (auto* entry : *changes->entryList) {
                const auto* armor = entry && entry->object ? entry->object->As<RE::TESObjectARMO>() : nullptr;
                if (!armor || !entry->IsWorn()) {
                    continue;
                }
                const std::uint32_t mask = armor->GetSlotMask().underlying();
                for (std::uint32_t bit = 0; bit < _slots.size(); ++bit) {
                    if ((mask & (1u << bit)) && !_slots[bit]) {
                        _slots[bit] = entry;
                    }
                }
            }
        }

        // What a_viewed would take the place of: for a weapon the weapon in the right hand (else the left), for
        // armor what is worn in the first of its slots that has something. Null for anything else, when that
        // place is empty, and for what the player wears or holds already (a_mine: it is the player's).
        [[nodiscard]] RE::InventoryEntryData* For(const RE::InventoryEntryData& a_viewed, bool a_mine) const
        {
            const auto* object = a_viewed.object;
            if (!object || (a_mine && a_viewed.IsWorn())) {
                return nullptr;
            }
            if (object->IsWeapon()) {
                return _weapon;
            }
            if (const auto* armor = object->As<RE::TESObjectARMO>()) {
                const std::uint32_t mask = armor->GetSlotMask().underlying();
                for (std::uint32_t bit = 0; bit < _slots.size(); ++bit) {
                    if ((mask & (1u << bit)) && _slots[bit]) {
                        return _slots[bit];
                    }
                }
            }
            return nullptr;
        }

        // The figure a weapon or armor is weighed by for a_actor: the player's damage/armor rating (with skill,
        // perks and tempering) for the player, and base attack damage / armor rating for other actors (NPCs do
        // not expose PlayerCharacter::GetDamage / GetArmorValue). Below 0 for anything else.
        [[nodiscard]] static float Stat(RE::Actor& a_actor, RE::InventoryEntryData& a_entry)
        {
            auto* object = a_entry.object;
            if (!object) {
                return -1.0f;
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton(); &a_actor == player) {
                if (object->IsWeapon()) {
                    return player->GetDamage(&a_entry);
                }
                if (object->IsArmor()) {
                    return player->GetArmorValue(&a_entry);
                }
                return -1.0f;
            }
            if (const auto* weapon = object->As<RE::TESObjectWEAP>()) {
                return static_cast<float>(weapon->GetAttackDamage());
            }
            if (auto* armor = object->As<RE::TESObjectARMO>()) {
                return armor->GetArmorRating();
            }
            return -1.0f;
        }

        // The figure a weapon or armor is weighed by, as the player would have it.
        [[nodiscard]] static float Stat(RE::InventoryEntryData& a_entry)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            return player ? Stat(*player, a_entry) : -1.0f;
        }

    private:
        RE::InventoryEntryData*                _weapon = nullptr;
        std::array<RE::InventoryEntryData*, 32> _slots{};
    };

    // The Currently Equipped comparison's fields for a_on, the thing the player has equipped (Equipped::For), as
    // docs/contracts/items-shared.md's `equipped` has them: its name, form type, base value, weight, stolen, icon
    // and colour as its row would have them, and a_card, the game's card already filled for it by the caller.
    [[nodiscard]] inline Core::Json EquippedRow(RE::InventoryEntryData& a_on, Core::Json a_card)
    {
        const char* name = a_on.GetDisplayName();
        Core::Json  compared{
            { "text", name && *name ? name : a_on.object->GetName() },
            { "type", std::to_underlying(a_on.object->GetFormType()) },
            { "value", a_on.GetValue() },
            { "weight", a_on.object->GetWeight() },
            { "stolen", HudArt::Stolen(a_on) },
            { "card", std::move(a_card) },
        };
        if (const char* art = HudArt::ObjectArt(*a_on.object); art && *art) {
            compared["art"] = art;
        }
        if (const char* tint = HudArt::Tint(*a_on.object, &a_on); *tint) {
            compared["tint"] = tint;
        }
        return compared;
    }
}
