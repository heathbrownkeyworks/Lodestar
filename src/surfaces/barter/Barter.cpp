#include "surfaces/barter/Barter.h"

#include "surfaces/inventory/Inventory.h"
#include "surfaces/items/ItemMenu.h"

#undef PlaySound  // Windows macro collides with RE::PlaySound

namespace Lodestar::Barter
{
    namespace
    {
        // What the game's prices are multiplied by for this merchant. The game hands them to its movie when
        // the menu opens and has the movie price every item, so they are read from the movie.
        struct Multipliers
        {
            double buy = 0.0;
            double sell = 0.0;

            [[nodiscard]] bool Known() const { return buy > 0.0 && sell > 0.0; }

            // As the game's movie prices an item: one the player sells, or one the player buys, which costs
            // 1 at least.
            [[nodiscard]] double Price(double a_value, bool a_mine) const
            {
                const double price = a_mine ? a_value * sell : (std::max)(a_value * buy, 1.0);
                return std::floor(price + 0.5);
            }
        };

        class Menu final : public Items::ItemMenu
        {
        public:
            Menu() :
                ItemMenu("barter", RE::BarterMenu::MENU_NAME)
            {}

        protected:
            // The game has set who the merchant is before it builds the menu.
            Core::Json Page() const override
            {
                const auto  target = RE::TESObjectREFR::LookupByHandle(RE::BarterMenu::GetTargetRefHandle());
                const char* name = target ? target->GetDisplayFullName() : nullptr;
                return {
                    { "title", name && *name ? name : "Merchant" },
                    { "transfer", true },
                    { "sides", true },
                    { "verbs", { "Buy", "Sell" } },
                    { "protectFavorites", Inventory::ProtectFavorites() },
                };
            }

            // Opened from a conversation: no key of its own, and no Tab menu behind it.
            const RE::BSFixedString* OpenEvent(const RE::UserEvents&) const override { return nullptr; }

            RE::GFxValue* List(RE::IMenu& a_menu) override
            {
                auto* list = Data(a_menu).itemList;
                return list ? &list->root : nullptr;
            }

            // Both sides in the one list, as the game lists them, each item at the price it changes hands for.
            Core::Json Rows(RE::IMenu& a_menu) override
            {
                Core::Json rows = ListRows(Data(a_menu).itemList);
                if (const auto by = Read(a_menu); by.Known()) {
                    for (auto& row : rows) {
                        row["value"] = by.Price(row.value("value", 0.0), row.value("mine", false));
                    }
                } else {
                    SKSE::log::warn("[barter] the movie does not say what the merchant's prices are: nothing can be bought or sold");
                }
                return rows;
            }

            RE::ItemList::Item* Listed(RE::IMenu& a_menu, std::uint32_t a_index) override { return Item(a_menu, a_index); }
            RE::ItemCard*       ItemCardOf(RE::IMenu& a_menu) override { return Data(a_menu).itemCard; }

            bool Has(RE::IMenu& a_menu, std::uint32_t a_index) override { return Item(a_menu, a_index) != nullptr; }

            // The game's own card for the item, with the price in place of the item's worth.
            Core::Json Card(RE::IMenu& a_menu, std::uint32_t a_index) override
            {
                auto* item = Item(a_menu, a_index);
                auto* card = Data(a_menu).itemCard;
                if (!item || !card || !item->data.objDesc) {
                    return Core::Json::object();
                }
                card->SetItem(item->data.objDesc, false);
                Tell("RequestItemCardInfo");
                Core::Json plain = Plain(card->obj);
                if (const auto by = Read(a_menu); by.Known() && plain.contains("value") && plain["value"].is_number()) {
                    plain["value"] = by.Price(plain["value"].get<double>(), Mine(*item));
                }
                return plain;
            }

            // Price the Currently Equipped item with the same buy/sell multiplier as the selected row so
            // value comparisons on the Barter page compare like for like.
            Core::Json Compared(RE::IMenu& a_menu, std::uint32_t a_index) override
            {
                Core::Json compared = ItemMenu::Compared(a_menu, a_index);
                if (!compared.is_object()) {
                    return compared;
                }
                auto*      item = Item(a_menu, a_index);
                const auto by = Read(a_menu);
                if (item && by.Known()) {
                    const bool mine = Mine(*item);
                    if (compared.contains("value") && compared["value"].is_number()) {
                        compared["value"] = by.Price(compared["value"].get<double>(), mine);
                    }
                    if (compared.contains("card") && compared["card"].is_object() &&
                        compared["card"].contains("value") && compared["card"]["value"].is_number()) {
                        compared["card"]["value"] = by.Price(compared["card"]["value"].get<double>(), mine);
                    }
                }
                return compared;
            }

            bool Model() const override { return true; }

            // The game's barter menu has no favorites.
            void Favorite(RE::IMenu&, std::uint32_t) override {}

            // Each side's gold goes with the list.
            void Also(RE::IMenu& a_menu, Core::Json& a_update) override
            {
                const auto& data = Data(a_menu);
                a_update["gold"] = data.playerGold;
                a_update["theirGold"] = data.merchantGold;
                SKSE::log::debug("[barter] gold: the player {}, the merchant {}", data.playerGold, data.merchantGold);
            }

            // "transfer|<index>|<count>": bought when the item is the merchant's, else sold. A count of 0 is a
            // plain press: one. The game is told how many, the price of one, and whose it is, as its movie
            // tells it.
            void Other(RE::IMenu& a_menu, std::string_view a_name, std::span<const int> a_numbers) override
            {
                if (a_name != "transfer" || a_numbers.size() != 2 || a_numbers[1] < 0) {
                    return;
                }
                const auto index = static_cast<std::uint32_t>(a_numbers[0]);
                auto*      item = Item(a_menu, index);
                auto*      card = Data(a_menu).itemCard;
                const auto by = Read(a_menu);
                if (!item || !card || !item->data.objDesc || !by.Known()) {
                    return;
                }
                const bool mine = Mine(*item);
                if (mine && Inventory::ProtectFavorites() &&
                    (item->data.GetFavorite() != 0 || item->data.objDesc->IsFavorited())) {
                    RE::PlaySound("UIMenuCancel");
                    Send({ { "notice", "Unfavorite before selling." } });
                    return;
                }
                const auto count = (std::clamp)(static_cast<std::uint32_t>(a_numbers[1]), 1u, (std::max)(item->data.GetCount(), 1u));

                // The worth the game puts on the item's card is what its movie prices.
                card->SetItem(item->data.objDesc, false);
                Tell("RequestItemCardInfo");
                RE::GFxValue worth;
                const double value = card->obj.GetMember("value", &worth) && worth.IsNumber() ? worth.GetNumber() : item->data.objDesc->GetValue();
                const double price = by.Price(value, mine);

                SKSE::log::debug("[barter] {} {} of {} at {}", mine ? "sell" : "buy", count, index, price);
                const RE::GFxValue arguments[]{ RE::GFxValue{ static_cast<double>(count) }, RE::GFxValue{ price }, RE::GFxValue{ !mine } };
                Act(index, "ItemSelect", arguments);
            }

        private:
            static RE::BarterMenu::RUNTIME_DATA& Data(RE::IMenu& a_menu)
            {
                return static_cast<RE::BarterMenu&>(a_menu).GetRuntimeData();
            }

            static RE::ItemList::Item* Item(RE::IMenu& a_menu, std::uint32_t a_index)
            {
                return ListItem(Data(a_menu).itemList, a_index);
            }

            static bool Mine(RE::ItemList::Item& a_item)
            {
                auto* player = RE::PlayerCharacter::GetSingleton();
                return player && a_item.data.owner == player->GetHandle().native_handle();
            }

            // SkyUI's movie and those made from it keep them as _buyMult and _sellMult, the game's own as
            // fBuyMult and fSellMult.
            static Multipliers Read(RE::IMenu& a_menu)
            {
                auto&      root = Data(a_menu).root;
                const auto number = [&root](const char* a_name, const char* a_other) {
                    RE::GFxValue value;
                    for (const char* name : { a_name, a_other }) {
                        if (root.IsObject() && root.GetMember(name, &value) && value.IsNumber()) {
                            return value.GetNumber();
                        }
                    }
                    return 0.0;
                };
                return { number("_buyMult", "fBuyMult"), number("_sellMult", "fSellMult") };
            }
        };

        Menu g_menu;
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return Items::MakeSurface(g_menu, "Barter", [] { return g_menu.Build(); }, [](RE::IMenu&) { return g_menu.Ready(); });
    }
}
