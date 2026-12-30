#include "surfaces/favorites/Favorites.h"

#include <cmath>
#include <unordered_set>

#include "core/InputMap.h"
#include "core/KeyNames.h"
#include "core/LoreBox.h"
#include "core/MenuShell.h"
#include "core/OStim.h"
#include "core/Takeover.h"
#include "surfaces/favorites/CardRules.h"
#include "surfaces/favorites/GroupUse.h"
#include "surfaces/hud/Art.h"
#include "surfaces/inventory/Inventory.h"

#undef PlaySound  // Windows' macro, which would rename the game's function

namespace Lodestar::Favorites
{
    namespace
    {
        RE::IMenu* Build();

        class Client final : public Core::MenuShell::Client
        {
        public:
            Core::Json State() override;
            void       OnPage(std::string_view a_message) override;
            void Close() override;
        };

        Core::Shadow    g_shadow{ RE::FavoritesMenu::MENU_NAME };
        Client          g_client;
        // The pad comes as actions: the page needs a button of its own for the groups.
        Core::MenuShell g_shell{ "favorites", g_shadow, g_client, Core::MenuShell::Pad::kActions };

        // The groups' record in the co-save: for each of the eight groups a count, then that many favorites
        // as a form ID and a name number (ItemKey). Since version 2 each group ends with its options: a number
        // (bit 0 unequip armor, bit 1 unequip hands), then the main hand and the off hand as favorites are
        // written, form 0 for none.
        constexpr std::uint32_t kGroupsRecord = 'FGRP';
        constexpr std::uint32_t kGroupsVersion = 2;

        // The favorite the game is told is selected, while WithSelected has the movie answer for it.
        std::atomic<double>        g_index{ -1.0 };
        std::atomic<std::uint64_t> g_rev{ 0 };  // bumped on Use() so a double-press cannot act on the item that slid in
        std::atomic_bool           g_showTooltip{ true };

        // Favorited MISC items not present in vanilla FavoritesMenu::favorites (synthetic indices >= favorites.size()).
        struct ExtraMisc
        {
            RE::TESBoundObject* form = nullptr;
            RE::ExtraDataList*  extra = nullptr;
        };
        std::vector<ExtraMisc> g_extraMisc;
        std::uint32_t          g_extraMiscBase = 0;

        int MiscHotkeySlot(const RE::ExtraDataList* a_extra)
        {
            if (!a_extra) {
                return -1;
            }
            if (const auto* xhk = a_extra->GetByType<RE::ExtraHotkey>()) {
                const auto slot = static_cast<std::uint8_t>(xhk->hotkey.get());
                return slot < 8 ? static_cast<int>(slot) : -1;
            }
            return -1;
        }

        void ClearAllHotkeySlot(std::size_t a_key)
        {
            if (auto* magic = RE::MagicFavorites::GetSingleton(); magic && a_key < magic->hotkeys.size() && magic->hotkeys[a_key]) {
                magic->hotkeys[a_key] = nullptr;
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                if (auto* changes = player->GetInventoryChanges(); changes && changes->entryList) {
                    for (const auto* entry : *changes->entryList) {
                        if (!entry || !entry->extraLists) {
                            continue;
                        }
                        for (auto* one : *entry->extraLists) {
                            if (!one) {
                                continue;
                            }
                            if (auto* xhk = one->GetByType<RE::ExtraHotkey>();
                                xhk && static_cast<std::uint8_t>(xhk->hotkey.get()) == a_key) {
                                xhk->hotkey = RE::ExtraHotkey::Hotkey::kUnbound;
                            }
                        }
                    }
                }
            }
        }

        RE::IMenu* Build()
        {
            return g_shadow.Build();
        }

        // The keys the page needs besides the menu's own: the game's Favorites key, which closes the menu as
        // it opened it, and the eight hotkeys. Read on the engine's input thread: the control map only.
        Core::Json Client::State()
        {
            Core::Json  state = Core::Json::object();
            const auto* events = RE::UserEvents::GetSingleton();
            if (!events) {
                return state;
            }
            const auto gameplay = RE::UserEvents::INPUT_CONTEXT_ID::kGameplay;
            state["closeKeys"] = Core::InputMap::Keys(gameplay, events->favorites);
            state["hotkeys"] = Core::Json::array();
            for (const RE::BSFixedString* hotkey : { &events->hotkey1, &events->hotkey2, &events->hotkey3, &events->hotkey4,
                     &events->hotkey5, &events->hotkey6, &events->hotkey7, &events->hotkey8 }) {
                state["hotkeys"].push_back(Core::InputMap::Keys(gameplay, *hotkey));
            }
            state["showTooltip"] = g_showTooltip.load(std::memory_order_relaxed);
            return state;
        }

        std::string FormatMagicEffects(const RE::MagicItem& a_magic)
        {
            std::vector<std::string> lines;
            lines.reserve(a_magic.effects.size());
            for (const auto* eff : a_magic.effects) {
                if (!eff || !eff->baseEffect) {
                    continue;
                }
                const auto* base = eff->baseEffect;
                if (base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI)) {
                    continue;
                }
                const char* desc = base->magicItemDescription.c_str();
                if (desc && *desc) {
                    lines.push_back(FavoritesCardRules::FormatEffectDescription(
                        desc, eff->GetMagnitude(), eff->GetDuration(), eff->GetArea()));
                } else if (const char* name = base->GetFullName(); name && *name) {
                    lines.emplace_back(name);
                }
            }
            return FavoritesCardRules::JoinEffects(lines);
        }

        Core::Json CardFor(std::uint32_t a_index)
        {
            Core::Json card = Core::Json::object();
            auto*      player = RE::PlayerCharacter::GetSingleton();

            RE::TESForm*             form = nullptr;
            RE::InventoryEntryData*  entry = nullptr;
            const RE::ExtraDataList* extra = nullptr;

            if (Inventory::AllowFavoriteMisc() && a_index >= g_extraMiscBase && a_index - g_extraMiscBase < g_extraMisc.size()) {
                const auto& misc = g_extraMisc[a_index - g_extraMiscBase];
                form = misc.form;
                extra = misc.extra;
            } else if (const auto menu = RE::UI::GetSingleton()->GetMenu<RE::FavoritesMenu>()) {
                const auto& favorites = menu->GetRuntimeData().favorites;
                if (a_index < favorites.size()) {
                    form = favorites[a_index].item;
                    entry = favorites[a_index].entryData;
                    if (entry && entry->extraLists && !entry->extraLists->empty()) {
                        extra = entry->extraLists->front();
                    }
                }
            }
            if (!form) {
                return card;
            }

            if (entry) {
                card["weight"] = entry->GetWeight();
                card["value"] = entry->GetValue();
            } else if (const auto* weightForm = form->As<RE::TESWeightForm>()) {
                card["weight"] = weightForm->weight;
            }
            if (!card.contains("value") && form->Is(RE::FormType::Scroll, RE::FormType::Weapon, RE::FormType::Armor,
                                               RE::FormType::AlchemyItem, RE::FormType::Ingredient, RE::FormType::Ammo,
                                               RE::FormType::Light, RE::FormType::Book, RE::FormType::Misc)) {
                card["value"] = form->GetGoldValue();
            }
            if (std::string lore = LoreBox::ForForm(form, extra); !lore.empty()) {
                card["lore"] = std::move(lore);
            }

            if (const auto* spell = form->As<RE::SpellItem>()) {
                const auto spellType = spell->GetSpellType();
                if (spellType == RE::MagicSystem::SpellType::kSpell) {
                    card["type"] = 7;
                    card["spellCost"] = player ? std::lround(spell->CalculateMagickaCost(player)) : 0;
                } else {
                    const auto cost = player ? std::lround(spell->CalculateMagickaCost(player)) : 0;
                    if (cost > 0) {
                        card["spellCost"] = cost;
                    }
                }
                if (const auto* costliest = spell->GetCostliestEffectItem(); costliest && costliest->baseEffect) {
                    const auto* base = costliest->baseEffect;
                    const auto  school = FavoritesCardRules::MagicSchoolName(std::to_underlying(base->GetMagickSkill()));
                    if (!school.empty()) {
                        card["magicSchoolName"] = std::string{ school };
                    }
                    if (base->GetMinimumSkillLevel() > 0 || spellType == RE::MagicSystem::SpellType::kSpell) {
                        card["castLevel"] = base->GetMinimumSkillLevel();
                    }
                }
                if (spell->GetCastingType() != RE::MagicSystem::CastingType::kConcentration) {
                    const float ct = spell->GetChargeTime();
                    if (std::isfinite(ct) && ct > 0.0f) {
                        card["castTime"] = ct;
                    }
                }
                if (auto effects = FormatMagicEffects(*spell); !effects.empty()) {
                    card["effects"] = std::move(effects);
                }
            } else if (const auto* scroll = form->As<RE::ScrollItem>()) {
                if (const auto* costliest = scroll->GetCostliestEffectItem(); costliest && costliest->baseEffect) {
                    const auto* base = costliest->baseEffect;
                    const auto  school = FavoritesCardRules::MagicSchoolName(std::to_underlying(base->GetMagickSkill()));
                    if (!school.empty()) {
                        card["magicSchoolName"] = std::string{ school };
                    }
                    if (base->GetMinimumSkillLevel() > 0) {
                        card["castLevel"] = base->GetMinimumSkillLevel();
                    }
                }
                if (auto effects = FormatMagicEffects(*scroll); !effects.empty()) {
                    card["effects"] = std::move(effects);
                }
            } else if (const auto* shout = form->As<RE::TESShout>()) {
                std::array<float, 3> recoveries{};
                for (std::uint32_t i = 0; i < 3; ++i) {
                    const auto& var = shout->variations[i];
                    recoveries[i] = var.recoveryTime;
                    if (!var.word) {
                        continue;
                    }
                    const char* dragon = var.word->GetFullName();
                    const char* meaning = var.word->translation.c_str();
                    card[std::format("dragonWord{}", i)] = dragon ? dragon : "";
                    card[std::format("word{}", i)] = meaning ? meaning : "";
                    card[std::format("unlocked{}", i)] = (var.word->formFlags & RE::TESForm::RecordFlags::kKnown) != 0;
                }
                if (auto waits = FavoritesCardRules::FormatShoutCooldowns(recoveries); !waits.empty()) {
                    card["spellCost"] = std::move(waits);
                }
                RE::BSString desc;
                const_cast<RE::TESShout*>(shout)->GetDescription(desc, nullptr);
                if (!desc.empty()) {
                    card["description"] = desc.c_str();
                }
            } else if (const auto* weapon = form->As<RE::TESObjectWEAP>()) {
                card["type"] = 2;
                const float dmg = (player && entry) ? player->GetDamage(entry) : static_cast<float>(weapon->GetAttackDamage());
                card["damage"] = std::lround(dmg);
                if (const auto skill = FavoritesCardRules::CombatSkillName(std::to_underlying(weapon->weaponData.skill.get())); !skill.empty()) {
                    card["skillText"] = std::string{ skill };
                }
                const RE::EnchantmentItem* ench = entry ? entry->GetEnchantment() : nullptr;
                if (!ench) {
                    ench = weapon->formEnchanting;
                }
                if (ench) {
                    if (auto effects = FormatMagicEffects(*ench); !effects.empty()) {
                        card["effects"] = std::move(effects);
                    }
                }
                if (entry) {
                    if (const auto charge = entry->GetEnchantmentCharge(); charge && *charge >= 0.0) {
                        card["charge"] = *charge;
                    }
                }
            } else if (const auto* armor = form->As<RE::TESObjectARMO>()) {
                card["type"] = 1;
                const float rating = (player && entry) ? player->GetArmorValue(entry) : const_cast<RE::TESObjectARMO*>(armor)->GetArmorRating();
                card["armor"] = std::lround(rating);
                card["skillText"] = armor->IsHeavyArmor() ? "Heavy Armor" : armor->IsLightArmor() ? "Light Armor" : "Clothing";
                const RE::EnchantmentItem* ench = entry ? entry->GetEnchantment() : nullptr;
                if (!ench) {
                    ench = armor->formEnchanting;
                }
                if (ench) {
                    if (auto effects = FormatMagicEffects(*ench); !effects.empty()) {
                        card["effects"] = std::move(effects);
                    }
                }
            } else if (const auto* ammo = form->As<RE::TESAmmo>()) {
                card["damage"] = std::lround(ammo->GetRuntimeData().data.damage);
            } else if (const auto* alchemy = form->As<RE::AlchemyItem>()) {
                if (auto effects = FormatMagicEffects(*alchemy); !effects.empty()) {
                    card["effects"] = std::move(effects);
                }
            } else if (const auto* ingr = form->As<RE::IngredientItem>()) {
                for (std::uint32_t i = 0; i < 4 && i < ingr->effects.size(); ++i) {
                    const auto* eff = ingr->effects[i];
                    const bool  known = (ingr->gamedata.knownEffectFlags & (1u << i)) != 0;
                    const char* name = (known && eff && eff->baseEffect) ? eff->baseEffect->GetFullName() : "";
                    card[std::format("itemEffect{}", i)] = name ? name : "";
                }
            } else if (const auto* book = form->As<RE::TESObjectBOOK>()) {
                if (book->IsRead()) {
                    card["read"] = true;
                }
                if (book->TeachesSkill()) {
                    if (const auto* info = RE::ActorValueList::GetActorValueInfo(book->GetSkill())) {
                        if (const char* full = info->GetFullName(); full && *full) {
                            card["teachesSkill"] = full;
                        }
                    }
                }
            }
            return card;
        }

        double Number(const RE::GFxValue& a_entry, const char* a_name, double a_else)
        {
            RE::GFxValue value;
            return a_entry.GetMember(a_name, &value) && value.IsNumber() ? value.GetNumber() : a_else;
        }

        // What a group knows one of the menu's favorites by. An item's own data is the one in its entry that
        // makes it a favorite, as GroupUse finds it again in the pack.
        ItemKey MenuKey(const RE::FavoritesMenu::Entry& a_favorite)
        {
            RE::ExtraDataList* instance = nullptr;
            if (a_favorite.entryData && a_favorite.entryData->extraLists) {
                for (auto* one : *a_favorite.entryData->extraLists) {
                    if (one && one->HasType<RE::ExtraHotkey>()) {
                        instance = one;
                        break;
                    }
                    instance = instance ? instance : one;
                }
            }
            return KeyOf(*a_favorite.item, instance);
        }

        // The tab a favorite is listed under. Anything else is under All only.
        const char* Kind(const RE::TESForm& a_form)
        {
            switch (a_form.GetFormType()) {
            case RE::FormType::Weapon:
            case RE::FormType::Armor:
            case RE::FormType::Ammo:
            case RE::FormType::Light:
                return "gear";
            case RE::FormType::AlchemyItem:
            case RE::FormType::Ingredient:
                return "aid";
            case RE::FormType::Spell:
            case RE::FormType::Scroll:
            case RE::FormType::Shout:
                return "magic";
            default:
                return "";
            }
        }

        bool IsMagicFavoriteForm(const RE::TESForm& a_form)
        {
            return a_form.Is(RE::FormType::Spell) || a_form.Is(RE::FormType::Shout);
        }

        // The live hotkey slot (0 to 7) currently bound to a favorite, or -1 if unbound.
        int CurrentHotkeyOf(const RE::FavoritesMenu::Entry& a_favorite)
        {
            if (!a_favorite.item) {
                return -1;
            }
            if (IsMagicFavoriteForm(*a_favorite.item)) {
                const auto* magic = RE::MagicFavorites::GetSingleton();
                if (!magic) {
                    return -1;
                }
                const std::size_t count = std::min<std::size_t>(magic->hotkeys.size(), 8);
                for (std::size_t i = 0; i < count; ++i) {
                    if (magic->hotkeys[i] == a_favorite.item) {
                        return static_cast<int>(i);
                    }
                }
                return -1;
            }
            if (a_favorite.entryData && a_favorite.entryData->extraLists) {
                for (auto* one : *a_favorite.entryData->extraLists) {
                    if (!one) {
                        continue;
                    }
                    if (const auto* xhk = one->GetByType<RE::ExtraHotkey>()) {
                        const auto slot = static_cast<std::uint8_t>(xhk->hotkey.get());
                        return slot < 8 ? static_cast<int>(slot) : -1;
                    }
                }
            }
            return -1;
        }

        // Direct hotkey toggle fallback when FavoritesMenu::ProcessButton does not apply the synthetic press.
        bool ToggleHotkeyDirect(RE::FavoritesMenu& a_menu, std::uint32_t a_index, std::size_t a_key)
        {
            if (a_key >= 8) {
                return false;
            }
            auto& data = a_menu.GetRuntimeData();
            if (a_index >= data.favorites.size() || !data.favorites[a_index].item) {
                return false;
            }
            const auto& fav = data.favorites[a_index];
            const int   before = CurrentHotkeyOf(fav);

            auto* magic = RE::MagicFavorites::GetSingleton();
            if (magic && a_key < magic->hotkeys.size() && magic->hotkeys[a_key]) {
                magic->hotkeys[a_key] = nullptr;
            }

            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                if (auto* changes = player->GetInventoryChanges(); changes && changes->entryList) {
                    for (const auto* entry : *changes->entryList) {
                        if (!entry || !entry->extraLists) {
                            continue;
                        }
                        for (auto* one : *entry->extraLists) {
                            if (!one) {
                                continue;
                            }
                            if (auto* xhk = one->GetByType<RE::ExtraHotkey>();
                                xhk && static_cast<std::uint8_t>(xhk->hotkey.get()) == a_key) {
                                xhk->hotkey = RE::ExtraHotkey::Hotkey::kUnbound;
                            }
                        }
                    }
                }
            }

            if (before != static_cast<int>(a_key)) {
                if (IsMagicFavoriteForm(*fav.item)) {
                    if (!magic || a_key >= magic->hotkeys.size()) {
                        return false;
                    }
                    magic->hotkeys[a_key] = fav.item;
                } else {
                    RE::ExtraHotkey* target = nullptr;
                    if (fav.entryData && fav.entryData->extraLists) {
                        for (auto* one : *fav.entryData->extraLists) {
                            if (!one) {
                                continue;
                            }
                            if (auto* xhk = one->GetByType<RE::ExtraHotkey>()) {
                                target = xhk;
                                break;
                            }
                        }
                    }
                    if (!target) {
                        return false;
                    }
                    target->hotkey = static_cast<RE::ExtraHotkey::Hotkey>(a_key);
                }
            }

            RE::PlaySound("UIMenuOK");
            return true;
        }

        // If tempering renamed a favorited item since it was put in a group, its FormID still matches a single
        // unmatched favorite in the menu: rebind the group key so badges and hands stay attached.
        void ReconcileGroups(const RE::BSTArray<RE::FavoritesMenu::Entry>& a_favorites)
        {
            std::vector<ItemKey> live;
            live.reserve(a_favorites.size());
            for (const auto& fav : a_favorites) {
                if (fav.item) {
                    live.push_back(MenuKey(fav));
                }
            }
            for (std::size_t g = 0; g < Groups::kGroups; ++g) {
                for (const ItemKey& key : PlayerGroups().Items(g)) {
                    if (key.name == 0 || std::ranges::find(live, key) != live.end()) {
                        continue;
                    }
                    ItemKey     candidate{};
                    std::size_t matches = 0;
                    for (const ItemKey& present : live) {
                        if (present.form == key.form && PlayerGroups().Of(present).empty()) {
                            candidate = present;
                            ++matches;
                        }
                    }
                    if (matches == 1) {
                        PlayerGroups().Rebind(key, candidate);
                    }
                }
            }
        }

        // The favorites as the game gave them to its own movie: the entries of the movie's ItemList, which
        // every Favorites movie has because the game fills it. For each, the fields the vanilla movie draws
        // from:
        //   index       the game's number for it, which is what Use takes
        //   text        its name
        //   equipState  0 not in use, 1 worn or in use, 2 left hand, 3 right hand, 4 both hands
        //   hotkey      0 to 7 for the keys 1 to 8, or -1
        // Read from the movie rather than the inventory, so the page shows what the game's own menu would,
        // other mods' changes to it included. To those the game's own list of the favorites adds, by index:
        //   kind        "gear", "aid" or "magic", or "" for anything else
        //   groups      the groups it is in, 0 to 7
        Core::Json Rows()
        {
            Core::Json rows = Core::Json::array();
            const auto menu = RE::UI::GetSingleton()->GetMenu<RE::FavoritesMenu>();
            if (!menu) {
                return rows;
            }
            const auto&  data = menu->GetRuntimeData();
            ReconcileGroups(data.favorites);
            RE::GFxValue list;
            RE::GFxValue entries;
            if (!data.root.IsObject() || !data.root.GetMember("ItemList", &list) || !list.IsObject() ||
                !list.GetMember("entryList", &entries) || !entries.IsArray()) {
                SKSE::log::warn("[favorites] the game's movie has no ItemList.entryList to read");
                return rows;
            }

            std::string         marked;  // for the log: the favorites in use or on a hotkey
            const std::uint32_t count = entries.GetArraySize();
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::GFxValue entry;
                RE::GFxValue text;
                if (!entries.GetElement(i, &entry) || !entry.IsObject()) {
                    continue;
                }
                entry.GetMember("text", &text);
                const char*  name = text.IsString() ? text.GetString() : "";
                const double state = Number(entry, "equipState", 0);
                const double hotkey = Number(entry, "hotkey", -1);
                const auto   index = static_cast<std::uint32_t>(Number(entry, "index", i));
                Core::Json   row{
                    { "index", index },
                    { "text", name },
                    { "equipState", state },
                    { "hotkey", hotkey },
                    { "kind", "" },
                    { "groups", Core::Json::array() },
                };
                if (index < data.favorites.size() && data.favorites[index].item) {
                    const auto& item = *data.favorites[index].item;
                    row["hotkey"] = static_cast<double>(CurrentHotkeyOf(data.favorites[index]));
                    row["kind"] = Kind(item);
                    row["type"] = std::to_underlying(item.GetFormType());
                    row["groups"] = PlayerGroups().Of(MenuKey(data.favorites[index]));
                    if (const char* art = HudArt::ObjectArt(item); art && *art) {
                        row["art"] = art;
                    }
                    if (const auto* potion = item.As<RE::AlchemyItem>()) {
                        row["consumableClass"] = HudArt::ConsumableClassLabel(*potion);
                    }
                    if (const char* tint = HudArt::Tint(item, data.favorites[index].entryData); *tint) {
                        row["tint"] = tint;
                    }
                    row["stolen"] = data.favorites[index].entryData && HudArt::Stolen(*data.favorites[index].entryData);
                    if (data.favorites[index].entryData && data.favorites[index].entryData->IsQuestObject()) {
                        row["quest"] = true;
                    }
                    if (const auto* book = item.As<RE::TESObjectBOOK>()) {
                        row["bookClass"] = HudArt::BookClassLabel(*book);
                        if (book->IsRead()) {
                            row["read"] = true;
                        }
                    }
                    if (const auto* misc = item.As<RE::TESObjectMISC>()) {
                        if (const auto kind = HudArt::MiscKind(*misc); kind != ItemTypeRules::MiscKind::kMisc) {
                            row["miscClass"] = ItemTypeRules::MiscLabelOf(kind);
                        }
                    }
                }
                rows.push_back(std::move(row));
                if (state != 0 || hotkey >= 0) {
                    marked += std::format(" [{} {}: state {}, hotkey {}]", Number(entry, "index", i), name, state, hotkey);
                }
            }
            g_extraMisc.clear();
            g_extraMiscBase = static_cast<std::uint32_t>(data.favorites.size());
            if (Inventory::AllowFavoriteMisc()) {
                std::unordered_set<RE::FormID> listedForms;
                for (const auto& fav : data.favorites) {
                    if (fav.item) {
                        listedForms.insert(fav.item->GetFormID());
                    }
                }
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    if (auto* changes = player->GetInventoryChanges(); changes && changes->entryList) {
                        for (auto* entry : *changes->entryList) {
                            if (!entry || !entry->object || !entry->object->Is(RE::FormType::Misc) || !entry->extraLists ||
                                entry->countDelta <= 0 || listedForms.contains(entry->object->GetFormID())) {
                                continue;
                            }
                            RE::ExtraDataList* favExtra = nullptr;
                            for (auto* one : *entry->extraLists) {
                                if (one && one->HasType<RE::ExtraHotkey>()) {
                                    favExtra = one;
                                    break;
                                }
                            }
                            if (!favExtra) {
                                continue;
                            }
                            const auto index = g_extraMiscBase + static_cast<std::uint32_t>(g_extraMisc.size());
                            g_extraMisc.push_back({ entry->object, favExtra });
                            Core::Json row{
                                { "index", index },
                                { "text", entry->GetDisplayName() ? entry->GetDisplayName() : entry->object->GetName() },
                                { "equipState", 0 },
                                { "hotkey", static_cast<double>(MiscHotkeySlot(favExtra)) },
                                { "kind", "" },
                                { "type", std::to_underlying(entry->object->GetFormType()) },
                                { "groups", PlayerGroups().Of(KeyOf(*entry->object, favExtra)) },
                                { "stolen", HudArt::Stolen(*entry) },
                            };
                            if (const char* art = HudArt::ObjectArt(*entry->object); art && *art) {
                                row["art"] = art;
                            }
                            if (const auto* misc = entry->object->As<RE::TESObjectMISC>()) {
                                if (const auto kind = HudArt::MiscKind(*misc); kind != ItemTypeRules::MiscKind::kMisc) {
                                    row["miscClass"] = ItemTypeRules::MiscLabelOf(kind);
                                }
                            }
                            if (entry->IsQuestObject()) {
                                row["quest"] = true;
                            }
                            rows.push_back(std::move(row));
                        }
                    }
                }
            }
            SKSE::log::debug("[favorites] {} rows in the movie, {} favorites in the game (+{} misc); in use or on a hotkey:{}", rows.size(),
                data.favorites.size(), g_extraMisc.size(), marked.empty() ? " none" : marked);
            return rows;
        }

        // How each of the eight groups is used, for the rows under its tab:
        //   unequipArmor, unequipHands   the two options
        //   main, off                    the index of the favorite that is the group's main and off hand, or -1
        Core::Json Sets()
        {
            Core::Json sets = Core::Json::array();
            const auto menu = RE::UI::GetSingleton()->GetMenu<RE::FavoritesMenu>();
            if (!menu) {
                return sets;
            }
            const auto& favorites = menu->GetRuntimeData().favorites;
            const auto  indexOf = [&](ItemKey a_hand) {
                for (std::uint32_t i = 0; a_hand.form && i < favorites.size(); ++i) {
                    if (favorites[i].item && MenuKey(favorites[i]) == a_hand) {
                        return static_cast<int>(i);
                    }
                }
                return -1;
            };
            for (std::size_t group = 0; group < Groups::kGroups; ++group) {
                const GroupOptions options = PlayerGroups().Options(group);
                sets.push_back({
                    { "unequipArmor", options.unequipArmor },
                    { "unequipHands", options.unequipHands },
                    { "main", indexOf(options.mainHand) },
                    { "off", indexOf(options.offHand) },
                });
            }
            return sets;
        }

        // All the page lists: { "favorites": Rows, "sets": Sets, "rev": revision }.
        Core::Json List()
        {
            return { { "favorites", Rows() }, { "sets", Sets() }, { "rev", g_rev.load() } };
        }

        // Answers the game when it reads the movie's selectedIndex during Use.
        class IndexHandler : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override { a_params.retVal->SetNumber(g_index); }
        };

        // The game acts on "the selected favorite", which it reads from the movie's selectedIndex. So for the
        // length of a_act the open menu's movie is given a selectedIndex of its own that answers with a_index,
        // whatever its hidden list has selected. That property is every Favorites movie's, since the game
        // reads it. False, with a_act not run, when the menu is not open or the movie would not take the
        // property: better nothing done than the wrong favorite.
        template <class Act>
        bool WithSelected(double a_index, Act&& a_act)
        {
            const auto menu = RE::UI::GetSingleton()->GetMenu<RE::FavoritesMenu>();
            auto*      movie = menu ? menu->uiMovie.get() : nullptr;
            if (!movie) {
                return false;
            }
            RE::GFxValue& root = menu->GetRuntimeData().root;

            static const RE::GPtr<IndexHandler> handler = RE::make_gptr<IndexHandler>();
            RE::GFxValue                        getter;
            movie->CreateFunction(&getter, handler.get());
            g_index = a_index;

            const RE::GFxValue property[]{ RE::GFxValue{ "selectedIndex" }, getter, RE::GFxValue{ nullptr } };
            RE::GFxValue       seen;
            const bool         held = root.Invoke("addProperty", nullptr, property, std::size(property)) &&
                                      root.GetMember("selectedIndex", &seen) && seen.IsNumber() && seen.GetNumber() == a_index;
            if (held) {
                a_act(*menu);
            } else {
                SKSE::log::warn("[favorites] the movie would not answer with favorite {}: nothing was done", a_index);
            }
            // With its own property gone, the movie answers from its list again.
            root.DeleteMember("selectedIndex");
            return held;
        }

        // Uses a favorite as the game's own menu does when the player picks one: equips it, or takes it off if
        // it is on. The game's handler, ItemSelect, takes no argument.
        void Use(double a_index)
        {
            ++g_rev;
            if (a_index >= 0.0) {
                const auto index = static_cast<std::uint32_t>(a_index);
                if (Inventory::AllowFavoriteMisc() && index >= g_extraMiscBase && index - g_extraMiscBase < g_extraMisc.size()) {
                    const auto& misc = g_extraMisc[index - g_extraMiscBase];
                    auto*       player = RE::PlayerCharacter::GetSingleton();
                    auto*       equip = RE::ActorEquipManager::GetSingleton();
                    if (player && equip && misc.form) {
                        equip->EquipObject(player, misc.form, misc.extra, 1, nullptr, false, false, true, false);
                        RE::PlaySound("UIMenuOK");
                    }
                    return;
                }
                if (const auto menu = RE::UI::GetSingleton()->GetMenu<RE::FavoritesMenu>()) {
                    const auto& favorites = menu->GetRuntimeData().favorites;
                    if (index < favorites.size() && favorites[index].item && favorites[index].item->Is(RE::FormType::Misc)) {
                        auto* player = RE::PlayerCharacter::GetSingleton();
                        auto* equip = RE::ActorEquipManager::GetSingleton();
                        auto* bound = favorites[index].item->As<RE::TESBoundObject>();
                        if (player && equip && bound) {
                            RE::ExtraDataList* extra = (favorites[index].entryData && favorites[index].entryData->extraLists &&
                                                           !favorites[index].entryData->extraLists->empty())
                                                           ? favorites[index].entryData->extraLists->front()
                                                           : nullptr;
                            equip->EquipObject(player, bound, extra, 1, nullptr, false, false, true, false);
                            RE::PlaySound("UIMenuOK");
                        }
                        return;
                    }
                }
            }
            WithSelected(a_index, [](RE::FavoritesMenu&) { g_shadow.Call("ItemSelect"); });
        }

        // Puts a favorite on one of the eight hotkeys (a_key 0 to 7), or takes it off the one it is on, as the
        // game's menu does when the player presses that key over it. The game does this in the menu's own key
        // handler and nowhere a plugin can call, so the handler is given the key press it waits for.
        void Hotkey(double a_index, std::size_t a_key)
        {
            const auto* events = RE::UserEvents::GetSingleton();
            if (!events) {
                return;
            }
            const RE::BSFixedString* names[]{ &events->hotkey1, &events->hotkey2, &events->hotkey3, &events->hotkey4,
                &events->hotkey5, &events->hotkey6, &events->hotkey7, &events->hotkey8 };
            if (a_key >= std::size(names)) {
                return;
            }
            const auto menu = RE::UI::GetSingleton()->GetMenu<RE::FavoritesMenu>();
            if (!menu) {
                return;
            }
            const auto index = static_cast<std::uint32_t>(a_index);
            if (Inventory::AllowFavoriteMisc() && index >= g_extraMiscBase && index - g_extraMiscBase < g_extraMisc.size()) {
                const auto& misc = g_extraMisc[index - g_extraMiscBase];
                if (misc.extra) {
                    const int before = MiscHotkeySlot(misc.extra);
                    ClearAllHotkeySlot(a_key);
                    if (before != static_cast<int>(a_key)) {
                        if (auto* xhk = misc.extra->GetByType<RE::ExtraHotkey>()) {
                            xhk->hotkey = static_cast<RE::ExtraHotkey::Hotkey>(a_key);
                        }
                    }
                    RE::PlaySound("UIMenuOK");
                }
                g_shell.Update(List());
                return;
            }
            const auto& favorites = menu->GetRuntimeData().favorites;
            if (index >= favorites.size() || !favorites[index].item) {
                return;
            }
            const int beforeSlot = CurrentHotkeyOf(favorites[index]);
            const int expectedSlot = (beforeSlot == static_cast<int>(a_key)) ? -1 : static_cast<int>(a_key);

            std::uint32_t code = static_cast<std::uint32_t>(0x02 + a_key);
            if (const auto* controls = RE::ControlMap::GetSingleton()) {
                const auto mapped = controls->GetMappedKey(*names[a_key], RE::INPUT_DEVICE::kKeyboard,
                    RE::UserEvents::INPUT_CONTEXT_ID::kGameplay);
                if (mapped != RE::ControlMap::kInvalid) {
                    code = mapped;
                }
            }

            WithSelected(a_index, [&](RE::FavoritesMenu& a_menu) {
                // The menu is also an input handler, 0x30 bytes in (0x40 on VR, where this surface is off).
                auto& keys = REL::RelocateMember<RE::MenuEventHandler>(&a_menu, 0x30, 0x40);
                // A press and its release, as a tap on the key gives.
                for (const auto [value, held] : { std::pair{ 1.0f, 0.0f }, std::pair{ 0.0f, 0.1f } }) {
                    auto* press = RE::ButtonEvent::Create(RE::INPUT_DEVICE::kKeyboard, *names[a_key], code, value, held);
                    if (!press) {
                        continue;
                    }
                    if (keys.CanProcess(press)) {
                        keys.ProcessButton(press);
                    }
                    press->SetUserEvent(RE::BSFixedString{});
                    RE::free(press);
                }
            });

            const auto& afterFavorites = menu->GetRuntimeData().favorites;
            const int   afterSlot = (index < afterFavorites.size() && afterFavorites[index].item) ?
                                        CurrentHotkeyOf(afterFavorites[index]) :
                                        expectedSlot;
            if (afterSlot != expectedSlot) {
                SKSE::log::debug("[favorites] synthetic hotkey {} (code {:#x}) for favorite {} left slot {} (expected {}): using direct toggle",
                    a_key + 1, code, index, afterSlot, expectedSlot);
                ToggleHotkeyDirect(*menu, index, a_key);
            }
            g_shell.Update(List());
        }

        // Puts a favorite in a group (0 to 7), or takes it out when it is in, and tells the page the list
        // again, with "full" when the group could take no more.
        void Group(std::uint32_t a_index, std::size_t a_group)
        {
            const auto menu = RE::UI::GetSingleton()->GetMenu<RE::FavoritesMenu>();
            if (!menu) {
                return;
            }
            const auto& favorites = menu->GetRuntimeData().favorites;
            if (a_index >= favorites.size() || !favorites[a_index].item) {
                return;
            }
            const auto change = PlayerGroups().Toggle(a_group, MenuKey(favorites[a_index]));
            SKSE::log::debug("[favorites] favorite {} and group {}: {}", a_index, a_group + 1,
                change == Groups::Change::kAdded ? "added" : change == Groups::Change::kRemoved ? "removed" :
                change == Groups::Change::kFull  ? "the group is full" : "no such group");

            Core::Json update = List();
            if (change == Groups::Change::kFull) {
                update["full"] = a_group;
            }
            g_shell.Update(update);
        }

        // Changes how a group is used and tells the page the list again. a_what: 0 turns "unequip armor" on
        // or off, 1 "unequip hands", and 2 makes what the player holds now the group's main and off hand, as
        // far as those are favorites of the group; a hand holding anything else leaves that hand to the order
        // the favorites were added in.
        void SetGroup(std::size_t a_group, std::uint32_t a_what)
        {
            GroupOptions options = PlayerGroups().Options(a_group);
            if (a_what == 0) {
                options.unequipArmor = !options.unequipArmor;
            } else if (a_what == 1) {
                options.unequipHands = !options.unequipHands;
            } else if (a_what == 2) {
                options.mainHand = HeldKey(false);
                options.offHand = HeldKey(true);
                // A two-handed weapon is in both: it is the main hand.
                if (options.offHand == options.mainHand) {
                    options.offHand = {};
                }
            } else {
                return;
            }
            PlayerGroups().SetOptions(a_group, options);
            g_shell.Update(List());
        }

        // The keys that use a group during play: a scan code for each group, or 0. Written on the game thread
        // when the settings change, read wherever the game hands out its input.
        std::array<std::atomic<std::uint32_t>, Groups::kGroups> g_groupKeys{};

        void SetGroupKeys(const Core::Json& a_settings)
        {
            for (std::size_t group = 0; group < g_groupKeys.size(); ++group) {
                const std::string   setting = std::format("groupKey{}", group + 1);
                const std::string   name = a_settings.value(setting, std::string{});
                const std::uint32_t key = Core::KeyCode(name);
                if (!name.empty() && !key) {
                    SKSE::log::warn("[favorites] \"{}\" names no key Lodestar knows (\"{}\"): group {} has no key", setting, name,
                        group + 1);
                }
                g_groupKeys[group] = key;
            }
        }

        void ApplySettings(const Core::Json& a_settings)
        {
            SetGroupKeys(a_settings);
            const bool show = a_settings.is_object() ? a_settings.value("showTooltip", true) : true;
            const bool changed = g_showTooltip.exchange(show, std::memory_order_relaxed) != show;
            if (changed) {
                if (auto* ui = RE::UI::GetSingleton(); ui && ui->IsMenuOpen(RE::FavoritesMenu::MENU_NAME)) {
                    g_shell.Update({ { "showTooltip", show } });
                }
            }
        }

        // The player is playing: nothing is paused, no menu or page has the keys, nothing is being typed.
        bool InGameplay()
        {
            auto*       ui = RE::UI::GetSingleton();
            const auto* controls = RE::ControlMap::GetSingleton();
            const auto* host = Core::Host::Api();
            if (!ui || !controls || ui->GameIsPaused() || Core::OStim::IsSceneRunning() || (host && host->IsUIModeActive())) {
                return false;
            }
            const auto& data = controls->GetRuntimeData();
            return data.textEntryCount == 0 && !data.contextPriorityStack.empty() &&
                   std::ranges::all_of(data.contextPriorityStack,
                       [](auto a_context) { return a_context == RE::UserEvents::INPUT_CONTEXT_ID::kGameplay; });
        }

        // Hears every key while the surface is on, and does nothing for all but the group keys.
        class GroupKeys final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                for (const auto* event = a_events ? *a_events : nullptr; event; event = event->next) {
                    const auto* button = event->AsButtonEvent();
                    if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown()) {
                        continue;
                    }
                    const auto code = button->GetIDCode();
                    if (code == 0) {
                        continue;
                    }
                    for (std::size_t group = 0; group < g_groupKeys.size(); ++group) {
                        if (g_groupKeys[group] == code && InGameplay()) {
                            SKSE::GetTaskInterface()->AddTask([group] { UseGroup(group); });
                        }
                    }
                    if (Inventory::AllowFavoriteMisc() && InGameplay()) {
                        const auto* events = RE::UserEvents::GetSingleton();
                        const auto* controls = RE::ControlMap::GetSingleton();
                        if (events && controls) {
                            const RE::BSFixedString* hotkeys[]{ &events->hotkey1, &events->hotkey2, &events->hotkey3, &events->hotkey4,
                                &events->hotkey5, &events->hotkey6, &events->hotkey7, &events->hotkey8 };
                            for (std::size_t slot = 0; slot < std::size(hotkeys); ++slot) {
                                const auto mapped = controls->GetMappedKey(*hotkeys[slot], RE::INPUT_DEVICE::kKeyboard,
                                    RE::UserEvents::INPUT_CONTEXT_ID::kGameplay);
                                if (mapped == code) {
                                    SKSE::GetTaskInterface()->AddTask([slot] {
                                        auto* player = RE::PlayerCharacter::GetSingleton();
                                        auto* equip = RE::ActorEquipManager::GetSingleton();
                                        auto* changes = player ? player->GetInventoryChanges() : nullptr;
                                        if (!player || !equip || !changes || !changes->entryList) {
                                            return;
                                        }
                                        for (auto* entry : *changes->entryList) {
                                            if (!entry || !entry->object || !entry->object->Is(RE::FormType::Misc) ||
                                                !entry->extraLists || entry->countDelta <= 0) {
                                                continue;
                                            }
                                            for (auto* one : *entry->extraLists) {
                                                if (MiscHotkeySlot(one) == static_cast<int>(slot)) {
                                                    equip->EquipObject(player, entry->object, one, 1, nullptr, false, false, true, false);
                                                    return;
                                                }
                                            }
                                        }
                                    });
                                    break;
                                }
                            }
                        }
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        GroupKeys g_groupKeysSink;

        // The page sends "favorites" for the list, when it comes up and after each change, "use|<index>",
        // "hotkey|<index>|<key 0 to 7>", "group|<index>|<group 0 to 7>", "usegroup|<group 0 to 7>" and
        // "groupset|<group 0 to 7>|<what, as SetGroup takes it>".
        void Client::OnPage(std::string_view a_message)
        {
            const auto number = [](std::string_view a_text, std::uint32_t& a_number) {
                const auto [ptr, ec] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), a_number);
                return ec == std::errc{} && ptr == a_text.data() + a_text.size();
            };
            if (const auto at = a_message.rfind('@'); at != std::string_view::npos) {
                std::uint64_t rev = 0;
                const auto    part = a_message.substr(at + 1);
                const auto [ptr, ec] = std::from_chars(part.data(), part.data() + part.size(), rev);
                if (ec != std::errc{} || ptr != part.data() + part.size() || rev != g_rev.load()) {
                    SKSE::log::debug("[favorites] ignored stale page action: {}", a_message);
                    return;
                }
                a_message = a_message.substr(0, at);
            }
            std::uint32_t index = 0;
            std::uint32_t key = 0;

            if (a_message == "favorites") {
                g_shell.Update(List());
            } else if (a_message.starts_with("card|")) {
                if (number(a_message.substr(5), index)) {
                    g_shell.Update({ { "card", CardFor(index) }, { "cardOf", index } });
                }
            } else if (a_message.starts_with("use|")) {
                if (number(a_message.substr(4), index)) {
                    Use(index);
                }
            } else if (a_message.starts_with("hotkey|")) {
                const std::string_view rest = a_message.substr(7);
                const auto             bar = rest.find('|');
                if (bar != rest.npos && number(rest.substr(0, bar), index) && number(rest.substr(bar + 1), key)) {
                    Hotkey(index, key);
                }
            } else if (a_message.starts_with("usegroup|")) {
                if (number(a_message.substr(9), index)) {
                    UseGroup(index);
                }
            } else if (a_message.starts_with("groupset|")) {
                const std::string_view rest = a_message.substr(9);
                const auto             bar = rest.find('|');
                if (bar != rest.npos && number(rest.substr(0, bar), index) && number(rest.substr(bar + 1), key)) {
                    SetGroup(index, key);
                }
            } else if (a_message.starts_with("group|")) {
                const std::string_view rest = a_message.substr(6);
                const auto             bar = rest.find('|');
                if (bar != rest.npos && number(rest.substr(0, bar), index) && number(rest.substr(bar + 1), key)) {
                    Group(index, key);
                }
            }
        }

        void Client::Close()
        {
            RE::UIMessageQueue::GetSingleton()->AddMessage(RE::FavoritesMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
        }

        class FavoritesSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "favorites"; }
            // The keys that use a group during play.
            Core::Json Defaults() const override
            {
                return {
                    { "showTooltip", true },
                    { "groupKey1", "F1" }, { "groupKey2", "F2" }, { "groupKey3", "F3" }, { "groupKey4", "F4" },
                    { "groupKey5", "" },   { "groupKey6", "" },   { "groupKey7", "" },   { "groupKey8", "" },
                };
            }
            Core::Json Panel() const override
            {
                return {
                    { "title", "Favorites menu" },
                    { "fields", Core::Json::array({
                        { { "key", "showTooltip" }, { "label", "Show item & spell tooltip" } },
                    }) },
                };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                if (REL::Module::IsVR()) {
                    SKSE::log::info("[favorites] not on VR: its menus are laid out differently and are not covered yet");
                    return false;
                }
                if (!g_shell.Start()) {
                    return false;
                }
                // Until the page has mounted, the game's own menu opens.
                if (!g_shadow.Install(&Build, [](RE::IMenu&) { return g_shell.Ready(); })) {
                    g_shell.Stop();
                    return false;
                }
                ApplySettings(a_settings);
                RE::BSInputDeviceManager::GetSingleton()->AddEventSink(&g_groupKeysSink);
                return true;
            }

            // Switched off with the menu open: the page goes and the game's own menu comes into view.
            void Disable() override
            {
                RE::BSInputDeviceManager::GetSingleton()->RemoveEventSink(&g_groupKeysSink);
                g_shell.Stop();
                g_shadow.Remove();
            }

            void Configure(const Core::Json& a_settings) override { ApplySettings(a_settings); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<FavoritesSurface>();
    }

    void Save(SKSE::SerializationInterface* a_save)
    {
        if (!a_save->OpenRecord(kGroupsRecord, kGroupsVersion)) {
            SKSE::log::warn("[favorites] the co-save would not take the groups: this save is without them");
            return;
        }
        bool written = true;
        for (std::size_t group = 0; group < Groups::kGroups; ++group) {
            const auto items = PlayerGroups().Items(group);
            written = a_save->WriteRecordData(static_cast<std::uint32_t>(items.size())) && written;
            for (const ItemKey& item : items) {
                written = a_save->WriteRecordData(item.form) && a_save->WriteRecordData(item.name) && written;
            }
            const GroupOptions  options = PlayerGroups().Options(group);
            const std::uint32_t flags = (options.unequipArmor ? 1u : 0u) | (options.unequipHands ? 2u : 0u);
            written = a_save->WriteRecordData(flags) && written;
            for (const ItemKey& hand : { options.mainHand, options.offHand }) {
                written = a_save->WriteRecordData(hand.form) && a_save->WriteRecordData(hand.name) && written;
            }
        }
        if (!written) {
            SKSE::log::warn("[favorites] the groups were not written whole to the co-save");
        }
    }

    bool Load(SKSE::SerializationInterface* a_save, std::uint32_t a_type, std::uint32_t a_version)
    {
        if (a_type != kGroupsRecord) {
            return false;
        }
        if (a_version != 1 && a_version != kGroupsVersion) {
            SKSE::log::warn("[favorites] this save's groups are of version {}, which this Lodestar cannot read: they start empty",
                a_version);
            return true;
        }
        std::size_t kept = 0;
        std::size_t gone = 0;  // of a plugin no longer in the load order
        for (std::size_t group = 0; group < Groups::kGroups; ++group) {
            std::uint32_t count = 0;
            if (a_save->ReadRecordData(count) != sizeof(count) || count > Groups::kMost) {
                SKSE::log::warn("[favorites] this save's groups end early: group {} and those after it start empty", group + 1);
                return true;
            }
            std::vector<ItemKey> items;
            for (std::uint32_t i = 0; i < count; ++i) {
                ItemKey saved;
                if (a_save->ReadRecordData(saved.form) != sizeof(saved.form) ||
                    a_save->ReadRecordData(saved.name) != sizeof(saved.name)) {
                    SKSE::log::warn("[favorites] this save's groups end early: group {} and those after it start empty", group + 1);
                    return true;
                }
                RE::FormID form = 0;
                if (a_save->ResolveFormID(saved.form, form)) {
                    items.push_back({ form, saved.name });
                } else {
                    ++gone;
                }
            }
            PlayerGroups().Set(group, items);
            kept += items.size();
            if (a_version < 2) {
                continue;
            }

            std::uint32_t flags = 0;
            ItemKey       hands[2];
            bool          whole = a_save->ReadRecordData(flags) == sizeof(flags);
            for (ItemKey& hand : hands) {
                whole = whole && a_save->ReadRecordData(hand.form) == sizeof(hand.form) &&
                        a_save->ReadRecordData(hand.name) == sizeof(hand.name);
                // A hand of a plugin that is gone is no hand, as its favorite is in no group.
                if (whole && hand.form && !a_save->ResolveFormID(hand.form, hand.form)) {
                    hand = {};
                }
            }
            if (!whole) {
                SKSE::log::warn("[favorites] this save's groups end early: the options of group {} and those after it are as new",
                    group + 1);
                return true;
            }
            PlayerGroups().SetOptions(group, { (flags & 1) != 0, (flags & 2) != 0, hands[0], hands[1] });
        }
        SKSE::log::info("[favorites] groups loaded with the save: {} favorites in them, {} left out with their plugin", kept, gone);
        return true;
    }

    void Revert()
    {
        PlayerGroups().Clear();
    }
}
