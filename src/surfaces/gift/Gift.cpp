#include "surfaces/gift/Gift.h"

#include "surfaces/items/ItemMenu.h"

namespace Lodestar::Gift
{
    namespace
    {
        class Menu final : public Items::ItemMenu
        {
        public:
            Menu() :
                ItemMenu("gift", RE::GiftMenu::MENU_NAME)
            {}

        protected:
            // The game has set who gives and who receives before it builds the menu. The title is the other
            // one's name.
            Core::Json Page() const override
            {
                const auto* player = RE::PlayerCharacter::GetSingleton();
                const auto  gifter = RE::TESObjectREFR::LookupByHandle(RE::GiftMenu::GetGifterRefHandle());
                const auto  receiver = RE::TESObjectREFR::LookupByHandle(RE::GiftMenu::GetReceiverRefHandle());
                const auto& other = gifter.get() == player ? receiver : gifter;
                const char* name = other ? other->GetDisplayFullName() : nullptr;
                return {
                    { "title", name && *name ? name : "Gift" },
                    { "transfer", true },
                    { "verbs", { "Take", "Give" } },
                };
            }

            // Opened by a script: no key of its own, and no Tab menu behind it.
            const RE::BSFixedString* OpenEvent(const RE::UserEvents&) const override { return nullptr; }

            RE::GFxValue* List(RE::IMenu& a_menu) override
            {
                auto* list = Data(a_menu).itemList;
                return list ? &list->root : nullptr;
            }

            // One side only: what the giver has that may be given.
            Core::Json Rows(RE::IMenu& a_menu) override { return ListRows(Data(a_menu).itemList); }

            RE::ItemList::Item* Listed(RE::IMenu& a_menu, std::uint32_t a_index) override { return Item(a_menu, a_index); }
            RE::ItemCard*       ItemCardOf(RE::IMenu& a_menu) override { return Data(a_menu).itemCard; }

            bool Has(RE::IMenu& a_menu, std::uint32_t a_index) override { return Item(a_menu, a_index) != nullptr; }

            Core::Json Card(RE::IMenu& a_menu, std::uint32_t a_index) override
            {
                auto* item = Item(a_menu, a_index);
                auto* card = Data(a_menu).itemCard;
                if (!item || !card || !item->data.objDesc) {
                    return Core::Json::object();
                }
                card->SetItem(item->data.objDesc, false);
                Tell("RequestItemCardInfo");
                return Plain(card->obj);
            }

            bool Model() const override { return true; }

            // The game's gift menu has no favorites.
            void Favorite(RE::IMenu&, std::uint32_t) override {}

            // "transfer|<index>|<count>". A count of 0 is a plain press: one.
            void Other(RE::IMenu& a_menu, std::string_view a_name, std::span<const int> a_numbers) override
            {
                if (a_name != "transfer" || a_numbers.size() != 2 || a_numbers[1] < 0) {
                    return;
                }
                const auto index = static_cast<std::uint32_t>(a_numbers[0]);
                auto*      item = Item(a_menu, index);
                const auto count = (std::clamp)(static_cast<std::uint32_t>(a_numbers[1]), 1u, (std::max)(item->data.GetCount(), 1u));
                SKSE::log::debug("[gift] {} of {}", count, index);
                const RE::GFxValue arguments[]{ RE::GFxValue{ static_cast<double>(count) } };
                Act(index, "ItemSelect", arguments);
            }

        private:
            static RE::GiftMenu::RUNTIME_DATA& Data(RE::IMenu& a_menu)
            {
                return static_cast<RE::GiftMenu&>(a_menu).GetRuntimeData();
            }

            static RE::ItemList::Item* Item(RE::IMenu& a_menu, std::uint32_t a_index)
            {
                return ListItem(Data(a_menu).itemList, a_index);
            }
        };

        Menu g_menu;
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return Items::MakeSurface(g_menu, "Gift", [] { return g_menu.Build(); }, [](RE::IMenu&) { return g_menu.Ready(); });
    }
}
