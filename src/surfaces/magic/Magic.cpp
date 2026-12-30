#include "surfaces/magic/Magic.h"

#include <cmath>

#include "surfaces/items/ItemMenu.h"
#include "surfaces/magic/Rules.h"

// Windows names macros after these game functions.
#undef SetForm
#undef PlaySound

namespace Lodestar::Magic
{
    namespace
    {
        std::string CardString(const Core::Json& a_card, const char* a_key)
        {
            if (const auto it = a_card.find(a_key); it != a_card.end() && it->is_string()) {
                return it->get<std::string>();
            }
            return {};
        }

        bool CardBool(const Core::Json& a_card, const char* a_key)
        {
            if (const auto it = a_card.find(a_key); it != a_card.end() && it->is_boolean()) {
                return it->get<bool>();
            }
            return false;
        }

        class Menu final : public Items::ItemMenu
        {
        public:
            Menu() :
                ItemMenu("magic", RE::MagicMenu::MENU_NAME)
            {}

        protected:
            Core::Json Page() const override
            {
                return { { "title", "Magic" }, { "hands", true }, { "favorite", true }, { "unlock", true } };
            }

            const RE::BSFixedString* OpenEvent(const RE::UserEvents& a_events) const override { return &a_events.quickMagic; }

            RE::GFxValue* List(RE::IMenu& a_menu) override
            {
                auto* list = Data(a_menu).itemList;
                return list ? &list->root : nullptr;
            }

            // Besides its place in the game's list, each entry has the fields the game's movie draws from:
            //   text        its name
            //   equipState  0 not in use, 1 in use, 2 left hand, 3 right hand, 4 both hands
            //   favorite    it is a favorite
            //   enabled     the game lets the player use it (a shout with no word unlocked is not)
            //   filter      the game's flags for the categories it is listed under
            //   type        its form type, as the game numbers them
            // Only the entries the game's own menu would show are sent (MagicRules::Listed): not the abilities.
            Core::Json Rows(RE::IMenu& a_menu) override
            {
                Core::Json rows = Core::Json::array();
                auto*      list = Data(a_menu).itemList;
                for (std::uint32_t i = 0; list && i < list->items.size(); ++i) {
                    auto* item = list->items[i];
                    if (!item) {
                        continue;
                    }
                    auto&         data = item->data;
                    const char*   dataName = data.GetName();
                    const auto    dataFilter = data.GetFilterFlag();
                    std::uint32_t objFilter = 0;
                    std::string   objText;
                    std::string   objCardName;
                    if (item->obj.IsObject()) {
                        RE::GFxValue val;
                        if (dataFilter == 0 && item->obj.GetMember("filterFlag", &val) && val.IsNumber()) {
                            const double num = val.GetNumber();
                            if (std::isfinite(num) && num > 0.0) {
                                objFilter = static_cast<std::uint32_t>(num);
                            }
                        }
                        if (!dataName || !*dataName) {
                            if (item->obj.GetMember("text", &val) && val.IsString() && val.GetString() && *val.GetString()) {
                                objText = val.GetString();
                            }
                            if (item->obj.GetMember("cardName", &val) && val.IsString() && val.GetString() && *val.GetString()) {
                                objCardName = val.GetString();
                            }
                        }
                    }
                    const auto resolved = MagicRules::ResolveRow(
                        dataFilter, objFilter, dataName ? dataName : "", objText, objCardName);
                    if (!MagicRules::Listed(resolved.filter, resolved.name)) {
                        continue;
                    }
                    Core::Json row{
                        { "index", i },
                        { "text", std::string{ resolved.name } },
                        { "equipState", data.GetEquipState() },
                        { "favorite", data.GetFavorite() },
                        { "enabled", data.GetEnabled() },
                        { "filter", resolved.filter },
                        { "type", data.baseForm ? std::to_underlying(data.baseForm->GetFormType()) : 0 },
                    };
                    bool negative = false;
                    if (item->obj.IsObject()) {
                        RE::GFxValue neg;
                        if (item->obj.GetMember("negativeEffect", &neg) && neg.IsBool()) {
                            negative = neg.GetBool();
                        }
                    }
                    if (!negative) {
                        if (const auto* eff = data.baseForm ? data.baseForm->As<RE::EffectSetting>() : nullptr) {
                            negative = eff->IsDetrimental();
                        }
                    }
                    if (negative) {
                        row["negativeEffect"] = true;
                        row["tint"] = "loss";
                    }
                    rows.push_back(std::move(row));
                }
                return rows;
            }

            bool Has(RE::IMenu& a_menu, std::uint32_t a_index) override { return Item(a_menu, a_index) != nullptr; }

            const RE::TESForm* CardForm(RE::IMenu& a_menu, std::uint32_t a_index) override
            {
                auto* item = Item(a_menu, a_index);
                return item ? item->data.baseForm : nullptr;
            }

            // The game fills its own card for the entry's form, as when its movie asks for one. For active
            // effects, live duration, negativity, description text, and source name come from item->obj.
            Core::Json Card(RE::IMenu& a_menu, std::uint32_t a_index) override
            {
                auto* item = Item(a_menu, a_index);
                auto* card = Data(a_menu).itemCard;
                if (!item || (!card && !item->obj.IsObject())) {
                    return Core::Json::object();
                }
                Core::Json out = Core::Json::object();
                if (card && item->data.baseForm) {
                    card->SetForm(item->data.baseForm);
                    out = Plain(card->obj);
                }
                if (item->obj.IsObject()) {
                    RE::GFxValue value;
                    if (item->obj.GetMember("timeRemaining", &value) && value.IsNumber()) {
                        out["timeRemaining"] = value.GetNumber();
                    }
                    if (item->obj.GetMember("negativeEffect", &value) && value.IsBool()) {
                        out["negativeEffect"] = value.GetBool();
                    }
                    if (item->obj.GetMember("strEffects", &value) && value.IsString() && value.GetString() && *value.GetString()) {
                        out["effects"] = value.GetString();
                    }
                    if (item->obj.GetMember("cardName", &value) && value.IsString() && value.GetString() && *value.GetString()) {
                        const std::string_view source = value.GetString();
                        const char*            rowName = item->data.GetName();
                        if (!rowName || source != rowName) {
                            const std::string existing = CardString(out, "description");
                            if (existing.empty()) {
                                out["description"] = std::string{ "From: " } + std::string{ source };
                            }
                        }
                    }
                }
                if (CardString(out, "effects").empty() && !item->data.effectDesc.empty()) {
                    out["effects"] = item->data.effectDesc.c_str();
                }
                return out;
            }

            // The player's unspent dragon souls go with the list, so the page can show them and gate unlocking.
            void Also(RE::IMenu&, Core::Json& a_update) override
            {
                auto*       player = RE::PlayerCharacter::GetSingleton();
                const auto* values = player ? player->AsActorValueOwner() : nullptr;
                a_update["dragonSouls"] = values ? MagicRules::DragonSouls(values->GetActorValue(RE::ActorValue::kDragonSouls)) : 0;
            }

            // The game's menu does this in its own key handling and has no callback for it, so the list of
            // magic favorites is changed as that handling changes it.
            void Favorite(RE::IMenu& a_menu, std::uint32_t a_index) override
            {
                auto* item = Item(a_menu, a_index);
                auto* form = item ? item->data.baseForm : nullptr;
                auto* favorites = RE::MagicFavorites::GetSingleton();
                if (!form || !favorites || (!form->Is(RE::FormType::Spell) && !form->Is(RE::FormType::Shout))) {
                    return;
                }
                if (item->data.GetFavorite()) {
                    favorites->RemoveFavorite(form);
                } else {
                    favorites->SetFavorite(form);
                }
                Data(a_menu).itemList->Update();
            }

            // "unlock|<index>": spends one dragon soul to unlock the next known-but-locked word of a shout.
            // Like Favorite, the game's MagicMenu handles XButton/R directly in C++ rather than via a GFx
            // callback, so we perform the same soul deduction and PlayerCharacter::UnlockWord here.
            void Other(RE::IMenu& a_menu, std::string_view a_name, std::span<const int> a_numbers) override
            {
                if (a_name != "unlock" || a_numbers.size() != 1 || a_numbers[0] < 0) {
                    return;
                }
                Unlock(a_menu, static_cast<std::uint32_t>(a_numbers[0]));
            }

        private:
            static void Unlock(RE::IMenu& a_menu, std::uint32_t a_index)
            {
                auto* item = Item(a_menu, a_index);
                auto* shout = item && item->data.baseForm ? item->data.baseForm->As<RE::TESShout>() : nullptr;
                auto* card = Data(a_menu).itemCard;
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* values = player ? player->AsActorValueOwner() : nullptr;
                if (!shout || !card || !player || !values) {
                    return;
                }
                const int souls = MagicRules::DragonSouls(values->GetActorValue(RE::ActorValue::kDragonSouls));
                if (souls < 1) {
                    SKSE::log::debug("[magic] unlock {}: no dragon souls available", a_index);
                    return;
                }

                // Ask the game's ItemCard which words are known and which are already unlocked.
                card->SetForm(shout);
                const Core::Json plain = Plain(card->obj);
                const std::array<std::string, 3> dragons{
                    CardString(plain, "dragonWord0"),
                    CardString(plain, "dragonWord1"),
                    CardString(plain, "dragonWord2"),
                };
                const std::array<std::string, 3> meanings{
                    CardString(plain, "word0"),
                    CardString(plain, "word1"),
                    CardString(plain, "word2"),
                };
                const std::array<MagicRules::WordState, 3> states{ {
                    { dragons[0], meanings[0], CardBool(plain, "unlocked0") },
                    { dragons[1], meanings[1], CardBool(plain, "unlocked1") },
                    { dragons[2], meanings[2], CardBool(plain, "unlocked2") },
                } };
                const auto locked = MagicRules::NextLockedWord(states);
                if (!locked) {
                    SKSE::log::debug("[magic] unlock {}: no locked known word on shout", a_index);
                    return;
                }

                std::array<MagicRules::VariationWord, 3> variations{};
                for (std::uint32_t i = 0; i < 3; ++i) {
                    if (const auto* w = shout->variations[i].word) {
                        const char* dragon = w->GetFullName();
                        const char* meaning = w->translation.c_str();
                        variations[i] = {
                            true,
                            dragon ? std::string_view{ dragon } : std::string_view{},
                            meaning ? std::string_view{ meaning } : std::string_view{},
                        };
                    }
                }
                const auto matched = MagicRules::MatchVariation(*locked, states[*locked], variations);
                auto*      word = matched ? shout->variations[*matched].word : nullptr;
                if (!word) {
                    SKSE::log::warn("[magic] unlock {}: shout variation has no WordOfPower for slot {}", a_index, *locked);
                    return;
                }

                values->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kDragonSouls, -1.0f);
                player->UnlockWord(word);
                RE::PlaySound("UISkillNewShoutLearned");
                SKSE::log::debug("[magic] unlocked word '{}' ({}) on shout {} (souls remaining: {})",
                    states[*locked].dragon, *matched, a_index, souls - 1);
                if (auto* list = Data(a_menu).itemList) {
                    list->Update();
                }
            }

            static RE::MagicMenu::RUNTIME_DATA& Data(RE::IMenu& a_menu)
            {
                return static_cast<RE::MagicMenu&>(a_menu).GetRuntimeData();
            }

            static RE::MagicItemList::Item* Item(RE::IMenu& a_menu, std::uint32_t a_index)
            {
                auto* list = Data(a_menu).itemList;
                return list && a_index < list->items.size() ? list->items[a_index] : nullptr;
            }
        };

        Menu g_menu;
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return Items::MakeSurface(g_menu, "Magic", [] { return g_menu.Build(); }, [](RE::IMenu&) { return g_menu.Ready(); });
    }
}
