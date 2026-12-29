#include "surfaces/quickloot/Inventory.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>
#include <unordered_set>

#include "surfaces/hud/Art.h"
#include "surfaces/items/Equipped.h"

#ifdef GetObject
#undef GetObject
#endif

// As QuickLoot IE reads them (github.com/MissCorruption/QuickLootIE: MenuVisibilityManager.cpp CanOpen and
// GetContainerObject, Items/Inventory.cpp, Items/ItemStack.cpp IsStealing and GetEnchantmentType).
namespace Lodestar::QuickLoot
{
    namespace
    {
        constexpr RE::FormID kGold = 0x0000000F;
        constexpr RE::FormID kMagicDisallowEnchanting = 0x000C27BD;  // Skyrim.esm

        // An enchantment the player knows, or one that cannot be learned: nothing to learn from it.
        bool Known(const RE::EnchantmentItem* a_enchantment)
        {
            static const auto* disallow = RE::TESForm::LookupByID<RE::BGSKeyword>(kMagicDisallowEnchanting);
            return a_enchantment && ((a_enchantment->formFlags & RE::TESForm::RecordFlags::kKnown) != 0 ||
                                        (disallow && a_enchantment->HasKeyword(disallow)));
        }

        int EnchantedOf(const RE::InventoryEntryData& a_entry)
        {
            const auto* enchantment = a_entry.GetEnchantment();
            if (!enchantment) {
                return 0;
            }
            return Known(enchantment) || Known(enchantment->data.baseEnchantment) ? 2 : 1;
        }

        // What the panel lists: what the container menu would.
        bool Listed(RE::TESBoundObject& a_object)
        {
            if (!a_object.GetPlayable() || a_object.Is(RE::FormType::LeveledItem)) {
                return false;
            }
            if (const auto* weapon = a_object.As<RE::TESObjectWEAP>(); weapon && weapon->IsBound()) {
                return false;
            }
            const char* name = a_object.GetName();
            return name && *name;
        }

        bool ScriptIs(const RE::BSScript::Object& a_script, const char* a_name)
        {
            for (const auto* type = a_script.GetTypeInfo(); type; type = type->GetParent()) {
                if (_stricmp(type->GetName(), a_name) == 0) {
                    return true;
                }
            }
            return false;
        }

        // Severed limbs from Dismembering Framework carry DF_Limb_Keyword and point back to their body through
        // DFLimbRefBaseScript.ReferenceActor.
        RE::NiPointer<RE::TESObjectREFR> DismemberedOwner(RE::TESObjectREFR& a_picked, const RE::TESBoundObject& a_base)
        {
            static const bool loaded = REX::W32::GetModuleHandleW(L"DismemberingFramework.dll") != nullptr;
            if (!loaded) {
                return {};
            }
            const auto* keywords = a_base.As<RE::BGSKeywordForm>();
            if (!keywords || !keywords->HasKeywordString("DF_Limb_Keyword")) {
                return {};
            }
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!policy) {
                return {};
            }
            const RE::VMHandle handle = policy->GetHandleForObject(a_picked.GetFormType(), &a_picked);
            if (!handle || handle == policy->EmptyHandle()) {
                return {};
            }
            RE::VMHandle ownerHandle = 0;
            {
                RE::BSSpinLockGuard lock(vm->attachedScriptsLock);
                const auto          it = vm->attachedScripts.find(handle);
                if (it == vm->attachedScripts.end()) {
                    return {};
                }
                for (const auto& script : it->second) {
                    if (!script || !ScriptIs(*script, "DFLimbRefBaseScript")) {
                        continue;
                    }
                    const auto* variable = script->GetVariable("ReferenceActor");
                    if (!variable) {
                        variable = script->GetProperty("ReferenceActor");
                    }
                    const auto object = variable && variable->IsObject() ? variable->GetObject() : RE::BSTSmartPointer<RE::BSScript::Object>{};
                    if (object && ScriptIs(*object, "ObjectReference")) {
                        ownerHandle = object->GetHandle();
                        break;
                    }
                }
            }
            if (!ownerHandle || ownerHandle == policy->EmptyHandle() ||
                !policy->HandleIsType(RE::FormType::ActorCharacter, ownerHandle) ||
                !policy->IsHandleObjectAvailable(ownerHandle)) {
                return {};
            }
            auto* form = policy->GetObjectForHandle(RE::FormType::ActorCharacter, ownerHandle);
            auto* owner = form ? form->As<RE::TESObjectREFR>() : nullptr;
            return owner && owner != &a_picked && owner->HasContainer() ? RE::NiPointer<RE::TESObjectREFR>{ owner } : RE::NiPointer<RE::TESObjectREFR>{};
        }

        const Versus& CachedVersus(RE::InventoryEntryData& a_on, std::unordered_map<const RE::InventoryEntryData*, Versus>& a_cache)
        {
            if (const auto it = a_cache.find(&a_on); it != a_cache.end()) {
                return it->second;
            }
            Versus      versus;
            const char* onName = a_on.GetDisplayName();
            versus.text = onName && *onName ? onName : a_on.object->GetName();
            if (const char* art = HudArt::ObjectArt(*a_on.object); art && *art) {
                versus.art = art;
            }
            versus.tint = HudArt::Tint(*a_on.object, &a_on);
            versus.stat = std::round((std::max)(0.0f, Items::Equipped::Stat(a_on)));
            if (const float weight = a_on.object->GetWeight(); weight >= 0.0f) {
                versus.weight = static_cast<double>(weight);
            }
            versus.value = a_on.GetValue();
            return a_cache.emplace(&a_on, std::move(versus)).first->second;
        }

        Item BuildItem(RE::TESBoundObject& a_object, std::int32_t a_count, RE::InventoryEntryData& a_entry,
            std::uint32_t a_drop, Indexes& a_indexes, const Items::Equipped& a_equipped,
            std::unordered_map<const RE::InventoryEntryData*, Versus>& a_versusCache, bool a_steal)
        {
            Item item;
            item.form = a_object.GetFormID();
            item.drop = a_drop;
            item.index = a_indexes.Of(item.form, a_drop);
            item.count = static_cast<std::uint32_t>(a_count);
            item.type = static_cast<std::uint32_t>(a_object.GetFormType());
            const char* name = a_entry.GetDisplayName();
            item.text = name && *name ? name : a_object.GetName();
            item.value = a_entry.GetValue();
            if (const float weight = a_object.GetWeight(); weight >= 0.0f) {
                item.weight = static_cast<double>(weight);
            }
            if (const char* art = HudArt::ObjectArt(a_object); art && *art) {
                item.art = art;
            }
            item.stolen = a_steal || HudArt::Stolen(a_entry);
            item.enchanted = EnchantedOf(a_entry);
            item.tint = HudArt::Tint(a_object, &a_entry);
            if (const float stat = Items::Equipped::Stat(a_entry); stat >= 0.0f) {
                item.stat = std::round(stat);
                if (auto* on = a_equipped.For(a_entry, false); on && on->object) {
                    item.versus = CachedVersus(*on, a_versusCache);
                }
            }
            if (const auto* book = a_object.As<RE::TESObjectBOOK>()) {
                item.book = book->IsRead() ? "read" : "unread";
                item.readableBook = !book->TeachesSpell();
            }
            item.quest = a_entry.IsQuestObject();
            item.gold = item.form == kGold;
            return item;
        }
    }

    RE::NiPointer<RE::TESObjectREFR> Lootable(RE::TESObjectREFR& a_picked)
    {
        const auto* base = a_picked.GetBaseObject();
        if (!base) {
            return {};
        }
        // A body some die into, such as a vampire's, leaves an ash pile that holds what it carried.
        if (base->Is(RE::FormType::Activator)) {
            const auto body = a_picked.extraList.GetAshPileRef().get();
            return body && body.get() != &a_picked && body->HasContainer() ? body : RE::NiPointer<RE::TESObjectREFR>{};
        }
        if (a_picked.HasContainer()) {
            return RE::NiPointer<RE::TESObjectREFR>{ &a_picked };
        }
        return DismemberedOwner(a_picked, *base);
    }

    Facts FactsOf(RE::TESObjectREFR& a_target)
    {
        Facts      facts;
        auto*      player = RE::PlayerCharacter::GetSingleton();
        const auto* base = a_target.GetBaseObject();
        if (auto* actor = a_target.As<RE::Actor>()) {
            facts.living = !actor->IsDead();
            facts.body = !facts.living;
            facts.summoned = actor->IsSummoned();
            facts.animal = actor->HasKeywordString("ActorTypeAnimal") || !actor->HasKeywordString("ActorTypeNPC");
            facts.dragon = actor->HasKeywordString("ActorTypeDragon");
        } else {
            facts.container = base && base->Is(RE::FormType::Container);
        }
        facts.locked = a_target.IsLocked();

        // What QuickLoot IE also waits out: the game holding activation back, something held, a follower
        // being commanded, beast form, a paused game, and a camera that is not the player's own.
        const auto* controls = RE::MenuControls::GetSingleton();
        auto*       ui = RE::UI::GetSingleton();
        auto*       camera = RE::PlayerCamera::GetSingleton();
        using Camera = RE::CameraState;
        const auto state = camera && camera->currentState ? camera->currentState->id : Camera::kFirstPerson;
        facts.blocked = a_target.IsActivationBlocked() || !player || player->IsGrabbing() || player->HasActorDoingCommand() ||
                        (controls && controls->InBeastForm()) || (ui && ui->GameIsPaused()) ||
                        (state != Camera::kFirstPerson && state != Camera::kThirdPerson && state != Camera::kMount);
        if (player) {
            facts.combat = player->IsInCombat();
            facts.mounted = player->IsOnMount() || state == Camera::kMount;
        }
        facts.thirdPerson = state == Camera::kThirdPerson;
        return facts;
    }

    bool Stealing(RE::TESObjectREFR& a_container)
    {
        // Never from a body, nor from what nobody owns. RE::TESObjectREFR has no call for whether the player
        // may take a thing of this value, so the game's own word on activating it stands for it: the one
        // that turns the prompt's verb to Steal.
        if (const auto* actor = a_container.As<RE::Actor>(); actor && actor->IsDead(false)) {
            return false;
        }
        return a_container.GetOwner() && a_container.IsCrimeToActivate();
    }

    std::vector<Item> Read(RE::TESObjectREFR& a_container, Indexes& a_indexes, bool a_steal)
    {
        std::vector<Item>                                      items;
        const Items::Equipped                                  equipped;
        std::unordered_map<const RE::InventoryEntryData*, Versus> versusCache;
        for (auto& [object, held] : a_container.GetInventory(Listed)) {
            auto& [count, entry] = held;
            if (!object || count <= 0 || !entry) {
                continue;
            }
            items.push_back(BuildItem(*object, count, *entry, 0, a_indexes, equipped, versusCache, a_steal));
        }
        // Weapons and shields an actor drops on death (such as a skeleton's) live in ExtraDroppedItemList rather
        // than ExtraContainerChanges, and the game's container menu lists them alongside the body's inventory.
        if (auto* drops = a_container.extraList.GetByType<RE::ExtraDroppedItemList>()) {
            for (const auto& dropHandle : drops->droppedItemList) {
                const auto ref = dropHandle.get();
                if (!ref || ref->IsDeleted() || ref->IsDisabled()) {
                    continue;
                }
                auto* object = ref->GetBaseObject();
                if (!object || !Listed(*object)) {
                    continue;
                }
                const std::int32_t count = ref->extraList.GetCount();
                if (count <= 0) {
                    continue;
                }
                RE::InventoryEntryData entry(object, count);
                entry.AddExtraList(&ref->extraList);
                items.push_back(BuildItem(*object, count, entry, dropHandle.native_handle(), a_indexes, equipped, versusCache, a_steal));
            }
        }
        return items;
    }

    namespace
    {
        bool CanTakeFrom(RE::TESObjectREFR& a_container)
        {
            if (a_container.IsDeleted() || a_container.IsDisabled()) {
                return false;
            }
            // Never from someone alive: a body raised since the last read keeps what it wears.
            if (const auto* living = a_container.As<RE::Actor>(); living && !living->IsDead()) {
                return false;
            }
            return true;
        }

        void TakeDroppedRef(RE::PlayerCharacter& a_player, RE::TESObjectREFR& a_container, std::uint32_t a_dropHandle)
        {
            if (a_dropHandle == 0 || !CanTakeFrom(a_container)) {
                return;
            }
            auto* drops = a_container.extraList.GetByType<RE::ExtraDroppedItemList>();
            if (!drops) {
                return;
            }
            bool listed = false;
            for (const auto& handle : drops->droppedItemList) {
                if (handle.native_handle() == a_dropHandle) {
                    listed = true;
                    break;
                }
            }
            if (!listed) {
                return;
            }
            const auto ref = RE::TESObjectREFR::LookupByHandle(a_dropHandle);
            if (!ref || ref->IsDeleted() || ref->IsDisabled()) {
                return;
            }
            auto* object = ref->GetBaseObject();
            if (!object) {
                return;
            }
            const std::int32_t count = (std::max)(1, ref->extraList.GetCount());
            a_player.PlayPickUpSound(object, true, false);
            a_player.PickUpObject(ref.get(), count);
            SKSE::log::debug("[quickloot] picked up dropped {} ({}) of {:08X}", object->GetName(), count, a_container.GetFormID());
        }
    }

    void TakeObject(RE::TESObjectREFR& a_container, RE::TESBoundObject& a_object, bool a_steal)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !CanTakeFrom(a_container)) {
            return;
        }
        const RE::FormID form = a_object.GetFormID();
        const auto       queryLive = [&]() -> std::pair<std::int32_t, std::unique_ptr<RE::InventoryEntryData>> {
            auto       inventory = a_container.GetInventory([form](RE::TESBoundObject& a_held) { return a_held.GetFormID() == form; });
            const auto found = inventory.find(&a_object);
            if (found == inventory.end() || found->second.first <= 0 || !found->second.second) {
                return { 0, nullptr };
            }
            return { found->second.first, std::move(found->second.second) };
        };

        auto [initialCount, initialEntry] = queryLive();
        if (initialCount <= 0 || !initialEntry) {
            return;
        }
        const std::int32_t value = initialEntry->GetValue();
        RE::TESForm*       owner = a_container.GetOwner();
        auto*              actor = a_container.As<RE::Actor>();

        using Acquire = RE::AQUIRE_TYPE;
        const Acquire how = a_steal ? Acquire::kSteal : actor && actor->IsDead(false) ? Acquire::kDeadBody : Acquire::kContainer;
        player->AddPlayerAddItemEvent(&a_object, owner, &a_container, how);
        player->PlayPickUpSound(&a_object, true, false);

        // Each stack with its own ExtraDataList (enchantment, temper, charge) is removed one live lookup at a
        // time so RemoveItem() cannot free or merge an ExtraDataList* still held across iterations.
        const auto   reason = a_steal ? RE::ITEM_REMOVE_REASON::kSteal : RE::ITEM_REMOVE_REASON::kStoreInContainer;
        std::int32_t left = initialCount;
        std::int32_t prevCount = (std::numeric_limits<std::int32_t>::max)();
        bool         first = true;
        while (left > 0) {
            if (!CanTakeFrom(a_container)) {
                break;
            }
            std::int32_t       liveCount = 0;
            RE::ExtraDataList* list = nullptr;
            std::int32_t       some = 0;
            {
                std::unique_ptr<RE::InventoryEntryData> liveEntry;
                if (first) {
                    first = false;
                    liveCount = initialCount;
                    liveEntry = std::move(initialEntry);
                } else {
                    std::tie(liveCount, liveEntry) = queryLive();
                }
                if (liveCount <= 0 || !liveEntry || liveCount >= prevCount) {
                    break;
                }
                prevCount = liveCount;
                left = (std::min)(left, liveCount);
                if (liveEntry->extraLists) {
                    for (auto* candidate : *liveEntry->extraLists) {
                        if (candidate) {
                            list = candidate;
                            some = (std::min)(left, (std::max)(1, static_cast<std::int32_t>(candidate->GetCount())));
                            break;
                        }
                    }
                }
            }
            if (list && some > 0) {
                a_container.RemoveItem(&a_object, some, reason, list, player);
                left -= some;
            } else {
                a_container.RemoveItem(&a_object, left, reason, nullptr, player);
                break;
            }
        }
        a_object.HandleRemoveItemFromContainer(&a_container);
        if (actor && a_object.IsAmmo()) {
            actor->ClearExtraArrows();
        }
        if (a_steal) {
            const auto safeVal = static_cast<std::int64_t>((std::max)(0, value));
            const auto totalVal = static_cast<std::int32_t>((std::min)(safeVal * static_cast<std::int64_t>(initialCount),
                static_cast<std::int64_t>((std::numeric_limits<std::int32_t>::max)())));
            player->StealAlarm(&a_container, &a_object, initialCount, totalVal, owner, true);
        }
        SKSE::log::debug("[quickloot] took {} ({}) from {:08X}{}", a_object.GetName(), initialCount, a_container.GetFormID(),
            a_steal ? ", stolen" : "");
    }

    void TakeDropped(RE::TESObjectREFR& a_container, std::uint32_t a_dropHandle)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !CanTakeFrom(a_container)) {
            return;
        }
        TakeDroppedRef(*player, a_container, a_dropHandle);
    }

    void TakeAllObjects(RE::TESObjectREFR& a_container, const std::vector<Item>& a_items, bool a_steal)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !CanTakeFrom(a_container) || a_items.empty()) {
            return;
        }
        std::vector<RE::FormID>        forms;
        std::unordered_set<RE::FormID> seen;
        std::vector<std::uint32_t>     dropped;
        forms.reserve(a_items.size());
        seen.reserve(a_items.size());
        for (const Item& item : a_items) {
            if (item.drop != 0) {
                dropped.push_back(item.drop);
            } else if (seen.insert(item.form).second) {
                forms.push_back(item.form);
            }
        }
        for (const RE::FormID form : forms) {
            if (!CanTakeFrom(a_container)) {
                return;
            }
            if (auto* object = RE::TESForm::LookupByID<RE::TESBoundObject>(form)) {
                TakeObject(a_container, *object, a_steal);
            }
        }
        for (const std::uint32_t handle : dropped) {
            if (!CanTakeFrom(a_container)) {
                return;
            }
            TakeDroppedRef(*player, a_container, handle);
        }
    }

    std::pair<double, double> Carry()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* values = player ? player->AsActorValueOwner() : nullptr;
        if (!values) {
            return { 0.0, 0.0 };
        }
        return { values->GetActorValue(RE::ActorValue::kInventoryWeight), values->GetActorValue(RE::ActorValue::kCarryWeight) };
    }
}
