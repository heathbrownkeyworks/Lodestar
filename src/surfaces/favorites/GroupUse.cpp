#include "surfaces/favorites/GroupUse.h"

#include <unordered_set>

// Windows has a macro of this name, which would rename the default object manager's GetObject below.
#undef GetObject

namespace Lodestar::Favorites
{
    namespace
    {
        // A group's favorite as the player has it now.
        struct Found
        {
            RE::TESForm*       form{ nullptr };
            RE::ExtraDataList* instance{ nullptr };  // an item's own data in the pack
        };

        bool IsMagic(const RE::TESForm& a_form)
        {
            return a_form.Is(RE::FormType::Spell) || a_form.Is(RE::FormType::Shout);
        }

        // Empty when the player no longer has it as a favorite.
        Found Find(RE::PlayerCharacter& a_player, ItemKey a_key)
        {
            auto* form = RE::TESForm::LookupByID(a_key.form);
            if (!form) {
                return {};
            }
            if (IsMagic(*form)) {
                const auto* magic = RE::MagicFavorites::GetSingleton();
                if (!magic || std::ranges::find(magic->spells, form) == magic->spells.end()) {
                    return {};
                }
                auto* spell = form->As<RE::SpellItem>();
                return spell && !a_player.HasSpell(spell) ? Found{} : Found{ form, nullptr };
            }

            const auto* object = form->As<RE::TESBoundObject>();
            const auto* pack = a_player.GetInventoryChanges();
            if (!object || !pack || !pack->entryList) {
                return {};
            }
            RE::ExtraDataList* fallback = nullptr;
            std::size_t        fallbackCount = 0;
            for (const auto* entry : *pack->entryList) {
                if (!entry || entry->object != object || !entry->extraLists) {
                    continue;
                }
                for (auto* instance : *entry->extraLists) {
                    // A favorite item is one whose own data has a hotkey entry, bound to a key or not.
                    if (!instance || !instance->HasType<RE::ExtraHotkey>()) {
                        continue;
                    }
                    if (KeyOf(*form, instance) == a_key) {
                        return { form, instance };
                    }
                    fallback = instance;
                    ++fallbackCount;
                }
            }
            // Tempering changes an item's display name (e.g. "(Fine)"), which changes NameHash. If there is a
            // single favorited instance of the same base form, rebind the group key so it is not dropped.
            if (fallbackCount == 1 && fallback) {
                const ItemKey updated = KeyOf(*form, fallback);
                PlayerGroups().Rebind(a_key, updated);
                return { form, fallback };
            }
            return {};
        }

        // The data of the one of these the player wears or holds: in the left hand, or anywhere else.
        RE::ExtraDataList* Worn(RE::PlayerCharacter& a_player, const RE::TESBoundObject& a_object, bool a_left)
        {
            const auto* pack = a_player.GetInventoryChanges();
            if (!pack || !pack->entryList) {
                return nullptr;
            }
            const bool handSlotted = a_object.Is(RE::FormType::Weapon) || a_object.Is(RE::FormType::Scroll);
            for (const auto* entry : *pack->entryList) {
                if (!entry || entry->object != &a_object || !entry->extraLists) {
                    continue;
                }
                for (auto* instance : *entry->extraLists) {
                    // Only a weapon or scroll is marked as the left hand's. A shield or a torch is simply worn.
                    if (instance && (a_left && handSlotted ? instance->HasType<RE::ExtraWornLeft>() :
                                                             instance->HasType<RE::ExtraWorn>())) {
                        return instance;
                    }
                }
            }
            return nullptr;
        }

        const RE::BGSEquipSlot* Slot(RE::DEFAULT_OBJECT a_slot)
        {
            const auto* objects = RE::BGSDefaultObjectManager::GetSingleton();
            return objects ? objects->GetObject<RE::BGSEquipSlot>(a_slot) : nullptr;
        }

        bool IsOneHanded(const RE::TESObjectWEAP& a_weapon)
        {
            return a_weapon.IsHandToHandMelee() || a_weapon.IsOneHandedSword() || a_weapon.IsOneHandedDagger() ||
                   a_weapon.IsOneHandedAxe() || a_weapon.IsOneHandedMace() || a_weapon.IsStaff();
        }
    }

    ItemKey KeyOf(RE::TESForm& a_form, RE::ExtraDataList* a_instance)
    {
        if (IsMagic(a_form)) {
            return { a_form.GetFormID(), 0 };
        }
        auto*       object = a_form.As<RE::TESBoundObject>();
        const char* name = a_instance && object ? a_instance->GetDisplayName(object) : nullptr;
        if (!name || !*name) {
            name = a_form.GetName();
        }
        return { a_form.GetFormID(), NameHash(name ? name : "") };
    }

    ItemKey HeldKey(bool a_left)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* held = player ? player->GetEquippedObject(a_left) : nullptr;
        if (!held) {
            return {};
        }
        const auto* object = held->As<RE::TESBoundObject>();
        return KeyOf(*held, object ? Worn(*player, *object, a_left) : nullptr);
    }

    void UseGroup(std::size_t a_group)
    {
        auto*       player = RE::PlayerCharacter::GetSingleton();
        auto*       equip = RE::ActorEquipManager::GetSingleton();
        const auto* menuControls = RE::MenuControls::GetSingleton();
        // Without the pack nothing could be found, and every favorite would be taken for gone.
        // Never equip gear in beast form (werewolf / Vampire Lord), while mounted, in a kill-move, or dead.
        if (!player || !equip || !player->GetInventoryChanges() || player->IsDead() || player->IsInKillMove() ||
            player->IsOnMount() || (menuControls && menuControls->InBeastForm())) {
            return;
        }
        const GroupOptions options = PlayerGroups().Options(a_group);
        const bool         hasOff = options.offHand.form != 0;
        const bool         hasMain = options.mainHand.form != 0 && !(options.mainHand == options.offHand);

        // The off hand first, so the left hand is its own before anything else asks for a hand.
        std::vector<ItemKey> order;
        if (hasOff) {
            order.push_back(options.offHand);
        }
        if (hasMain) {
            order.push_back(options.mainHand);
        }
        for (const ItemKey& key : PlayerGroups().Items(a_group)) {
            if (!(hasOff && key == options.offHand) && !(hasMain && key == options.mainHand)) {
                order.push_back(key);
            }
        }

        std::size_t                           gone = 0;
        std::vector<std::pair<ItemKey, Found>> favorites;
        for (const ItemKey& key : order) {
            if (const Found found = Find(*player, key); found.form) {
                favorites.emplace_back(key, found);
            } else {
                PlayerGroups().Toggle(a_group, key);
                ++gone;
            }
        }
        if (favorites.empty()) {
            SKSE::log::debug("[favorites] group {} has nothing to use, and {} that are favorites no more were taken out",
                a_group + 1, gone);
            return;
        }
        const auto* rightHand = Slot(RE::DEFAULT_OBJECT::kRightHandEquip);
        const auto* leftHand = Slot(RE::DEFAULT_OBJECT::kLeftHandEquip);
        const auto* voice = Slot(RE::DEFAULT_OBJECT::kVoiceEquip);

        // What the group has taken so far. The equipping itself is queued, so the player cannot be asked.
        bool          right = false;
        bool          left = false;
        bool          spoken = false;
        std::uint32_t worn = 0;  // the body's places, as armor names them
        std::size_t   used = 0;

        // The first one makes its sound, the rest are silent.
        const auto take = [&](const Found& a_found, const RE::BGSEquipSlot* a_slot) {
            equip->EquipObject(player, a_found.form->As<RE::TESBoundObject>(), a_found.instance, 1, a_slot, true, false, used == 0);
            ++used;
        };
        // The right hand, or the left when the right is taken or the left is asked for. Null when both are.
        const auto hand = [&](bool a_leftFirst) -> const RE::BGSEquipSlot* {
            if (!right && !(a_leftFirst && !left)) {
                right = true;
                return rightHand;
            }
            if (!left) {
                left = true;
                return leftHand;
            }
            return nullptr;
        };

        if (options.unequipHands) {
            RE::TESForm* unequippedRight = nullptr;
            for (const bool leftSide : { false, true }) {
                auto* held = player->GetEquippedObject(leftSide);
                if (!held || (leftSide && held == unequippedRight)) {
                    continue;
                }
                // ScrollItem inherits from SpellItem in RTTI; gate on FormType::Spell so scrolls fall through to UnequipObject.
                if (held->Is(RE::FormType::Spell)) {
                    if (auto* spell = held->As<RE::SpellItem>()) {
                        player->DeselectSpell(spell);
                    }
                } else if (auto* object = held->As<RE::TESBoundObject>()) {
                    const auto* weapon = object->As<RE::TESObjectWEAP>();
                    const bool  twoHanded = weapon && !IsOneHanded(*weapon);
                    const bool  isScroll = object->Is(RE::FormType::Scroll);
                    if (!leftSide && twoHanded) {
                        unequippedRight = held;
                    }
                    const auto* slot = ((weapon && !twoHanded) || isScroll) ? (leftSide ? leftHand : rightHand) : nullptr;
                    equip->UnequipObject(player, object, Worn(*player, *object, leftSide), 1, slot, true, false, false);
                }
            }
        }

        std::vector<Found> poisons;
        for (const auto& [key, found] : favorites) {
            const bool offHand = hasOff && key == options.offHand;

            switch (found.form->GetFormType()) {
            case RE::FormType::Weapon:
                if (IsOneHanded(*found.form->As<RE::TESObjectWEAP>())) {
                    if (const auto* slot = hand(offHand)) {
                        take(found, slot);
                    }
                } else if (!right && !left) {
                    right = left = true;
                    take(found, nullptr);
                }
                break;
            case RE::FormType::Armor: {
                const auto* armor = found.form->As<RE::TESObjectARMO>();
                if (armor->IsShield()) {
                    if (!left) {
                        left = true;
                        take(found, nullptr);
                    }
                } else if (const auto places = armor->GetSlotMask().underlying(); !(worn & places)) {
                    worn |= places;
                    take(found, nullptr);
                }
                break;
            }
            case RE::FormType::Light:
                if (!left) {
                    left = true;
                    take(found, nullptr);
                }
                break;
            case RE::FormType::Scroll:
                if (const auto* slot = hand(offHand)) {
                    take(found, slot);
                }
                break;
            case RE::FormType::AlchemyItem:
                if (found.form->As<RE::AlchemyItem>()->IsPoison()) {
                    poisons.push_back(found);
                } else {
                    take(found, nullptr);
                }
                break;
            case RE::FormType::Ammo:
            case RE::FormType::Ingredient:
                take(found, nullptr);
                break;
            case RE::FormType::Spell: {
                auto*                   spell = found.form->As<RE::SpellItem>();
                const auto*             own = spell->GetEquipSlot();
                const RE::BGSEquipSlot* slot = nullptr;
                if (own == voice) {
                    if (!spoken) {
                        spoken = true;
                        slot = voice;
                    }
                } else if (spell->IsTwoHanded()) {
                    if (!right && !left) {
                        right = left = true;
                        slot = own;
                    }
                } else if (own == leftHand) {
                    if (!left) {
                        left = true;
                        slot = leftHand;
                    }
                } else if (own == rightHand) {
                    if (!right) {
                        right = true;
                        slot = rightHand;
                    }
                } else {
                    slot = hand(offHand);
                }
                if (slot) {
                    equip->EquipSpell(player, spell, slot);
                    ++used;
                }
                break;
            }
            case RE::FormType::Shout:
                if (!spoken) {
                    spoken = true;
                    equip->EquipShout(player, found.form->As<RE::TESShout>());
                    ++used;
                }
                break;
            default:
                break;
            }
        }
        for (const Found& poison : poisons) {
            take(poison, nullptr);
        }

        std::size_t off = 0;
        if (options.unequipArmor) {
            // Listed first, then taken off: the pack is not walked while it is told to change.
            std::unordered_set<const RE::TESForm*> groupForms;
            groupForms.reserve(favorites.size());
            for (const auto& favorite : favorites) {
                if (favorite.second.form) {
                    groupForms.insert(favorite.second.form);
                }
            }
            std::vector<Found> others;
            if (auto* changes = player->GetInventoryChanges(); changes && changes->entryList) {
                for (const auto* entry : *changes->entryList) {
                    const auto* armor = entry && entry->object ? entry->object->As<RE::TESObjectARMO>() : nullptr;
                    if (!armor || armor->IsShield() || !armor->GetPlayable() ||
                        (armor->GetSlotMask().underlying() & worn) || groupForms.contains(entry->object) || !entry->extraLists) {
                        continue;
                    }
                    for (auto* instance : *entry->extraLists) {
                        if (instance && instance->HasType<RE::ExtraWorn>()) {
                            others.push_back({ entry->object, instance });
                            break;
                        }
                    }
                }
            }
            for (const Found& other : others) {
                equip->UnequipObject(player, other.form->As<RE::TESBoundObject>(), other.instance, 1, nullptr, true, false, false);
            }
            off = others.size();
        }
        SKSE::log::debug(
            "[favorites] group {} used: {} of its favorites, {} other pieces of armor came off, and {} that are favorites no more "
            "were taken out",
            a_group + 1, used, off, gone);
    }
}
