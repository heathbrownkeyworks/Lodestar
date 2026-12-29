#include "surfaces/container/Container.h"

#include <cmath>

#include "surfaces/book/Book.h"
#include "surfaces/items/Equipped.h"
#include "surfaces/items/ItemMenu.h"

namespace Lodestar::Container
{
    namespace
    {
        using Mode = RE::ContainerMenu::ContainerMode;

        class Menu final : public Items::ItemMenu
        {
        public:
            Menu() :
                ItemMenu("container", RE::ContainerMenu::MENU_NAME)
            {}

        protected:
            // The game has set whose items these are, and how the player came to them, before it builds the menu.
            //   mode  0 looting, 1 stealing, 2 picking a pocket, 3 trading with a follower
            Core::Json Page() const override
            {
                const auto  mode = RE::ContainerMenu::GetContainerMode();
                const auto  target = RE::TESObjectREFR::LookupByHandle(RE::ContainerMenu::GetTargetRefHandle());
                const char* name = target ? target->GetDisplayFullName() : nullptr;
                Core::Json  page{
                    { "title", name && *name ? name : "Container" },
                    { "hands", true },
                    { "transfer", true },
                    { "sides", true },
                    { "verbs", { "Take", "Give" } },
                    { "takeAll", mode != Mode::kNPCMode && mode != Mode::kPickpocket },
                    { "weightless", true },
                    { "readBook", true },
                    { "mode", std::to_underlying(mode) },
                };
                if (mode == Mode::kNPCMode && target && target->As<RE::Actor>()) {
                    page["compareTarget"] = name && *name ? name : "Follower";
                }
                return page;
            }

            // Opened by activating something: no key of its own, and no Tab menu behind it.
            const RE::BSFixedString* OpenEvent(const RE::UserEvents&) const override { return nullptr; }

            RE::GFxValue* List(RE::IMenu& a_menu) override
            {
                auto* list = Data(a_menu).itemList;
                return list ? &list->root : nullptr;
            }

            // Both sides in the one list, as the game lists them: "mine" tells them apart.
            Core::Json Rows(RE::IMenu& a_menu) override { return ListRows(Data(a_menu).itemList); }

            RE::ItemList::Item* Listed(RE::IMenu& a_menu, std::uint32_t a_index) override { return Item(a_menu, a_index); }
            RE::ItemCard*       ItemCardOf(RE::IMenu& a_menu) override { return Data(a_menu).itemCard; }

            bool Has(RE::IMenu& a_menu, std::uint32_t a_index) override { return Item(a_menu, a_index) != nullptr; }

            // The game fills its own card for the item, then is asked for it as its movie asks: that adds what
            // only this menu knows, such as the chance of picking a pocket.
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

            Core::Json TargetCompared(RE::IMenu& a_menu, std::uint32_t a_index, double& a_viewedStat) override
            {
                a_viewedStat = -1.0;
                if (RE::ContainerMenu::GetContainerMode() != Mode::kNPCMode) {
                    return nullptr;
                }
                const auto targetRef = RE::TESObjectREFR::LookupByHandle(RE::ContainerMenu::GetTargetRefHandle());
                auto*      follower = targetRef ? targetRef->As<RE::Actor>() : nullptr;
                auto*      item = Item(a_menu, a_index);
                auto*      card = Data(a_menu).itemCard;
                auto*      viewed = item ? item->data.objDesc : nullptr;
                if (!follower || !viewed || !card) {
                    return nullptr;
                }
                const float viewedStat = Items::Equipped::Stat(*follower, *viewed);
                if (viewedStat >= 0.0f) {
                    a_viewedStat = std::round(viewedStat);
                }
                const bool mine = Mine(*item);
                auto*      on = Items::Equipped{ follower }.For(*viewed, !mine);
                if (!on || !on->object) {
                    return nullptr;
                }
                card->SetItem(on, false);
                Core::Json plain = Plain(card->obj);
                if (const float heldStat = Items::Equipped::Stat(*follower, *on); heldStat >= 0.0f) {
                    if (on->object->IsWeapon()) {
                        plain["damage"] = std::round(heldStat);
                    } else if (on->object->IsArmor()) {
                        plain["armor"] = std::round(heldStat);
                    }
                }
                return Items::EquippedRow(*on, std::move(plain));
            }

            bool Model() const override { return true; }

            // The game's container menu has no favorites.
            void Favorite(RE::IMenu&, std::uint32_t) override {}

            // EquipItem with the hand (below 0 for the item's own way), and for an item that is not the
            // player's yet, how many to take first.
            void Use(RE::IMenu& a_menu, std::uint32_t a_index, int a_hand, bool) override
            {
                auto* item = Item(a_menu, a_index);
                if (!item) {
                    return;
                }
                const bool mine = Mine(*item);
                SKSE::log::debug("[container] equip {} (hand {}, {})", a_index, a_hand, mine ? "the player's" : "taken first");
                const RE::GFxValue arguments[]{ RE::GFxValue{ static_cast<double>(a_hand < 0 ? -1 : a_hand) }, RE::GFxValue{ 1.0 } };
                Act(a_index, "EquipItem", std::span{ arguments }.first(mine ? 1 : 2));
            }

            // "transfer|<index>|<count>": to the player when the item is the other side's, else to the other
            // side. A count of 0 is a plain press: one, or as in the game's own menu all of what weighs nothing
            // and is taken. "takeall".
            void Other(RE::IMenu& a_menu, std::string_view a_name, std::span<const int> a_numbers) override
            {
                if (a_name == "takeall" && a_numbers.empty()) {
                    SKSE::log::debug("[container] take all");
                    Tell("TakeAllItems");
                } else if (a_name == "readbook" && a_numbers.size() == 1 && a_numbers[0] >= 0) {
                    auto* item = Item(a_menu, static_cast<std::uint32_t>(a_numbers[0]));
                    auto* entry = item ? item->data.objDesc : nullptr;
                    auto* book = entry && entry->object ? entry->object->As<RE::TESObjectBOOK>() : nullptr;
                    if (book && !book->TeachesSpell()) {
                        const RE::ExtraDataList* extra = (entry->extraLists && !entry->extraLists->empty()) ? entry->extraLists->front() : nullptr;
                        Book::OpenReadOnly(book, extra);
                    }
                } else if (a_name == "transfer" && a_numbers.size() == 2 && a_numbers[1] >= 0) {
                    const auto  index = static_cast<std::uint32_t>(a_numbers[0]);
                    auto*       item = Item(a_menu, index);
                    const bool  mine = Mine(*item);
                    const auto  has = (std::max)(item->data.GetCount(), 1u);
                    const auto* entry = item->data.objDesc;
                    const bool  whole = a_numbers[1] == 0 && !mine && entry && entry->GetWeight() == 0.0f;
                    const auto  count = whole ? has : (std::clamp)(static_cast<std::uint32_t>(a_numbers[1]), 1u, has);
                    SKSE::log::debug("[container] {} {} of {}", mine ? "give" : "take", count, index);
                    const RE::GFxValue arguments[]{ RE::GFxValue{ static_cast<double>(count) }, RE::GFxValue{ !mine } };
                    Act(index, "ItemTransfer", arguments);
                }
            }

        private:
            static RE::ContainerMenu::RUNTIME_DATA& Data(RE::IMenu& a_menu)
            {
                return static_cast<RE::ContainerMenu&>(a_menu).GetRuntimeData();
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
        };

        Menu g_menu;
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return Items::MakeSurface(g_menu, "Container", [] { return g_menu.Build(); }, [](RE::IMenu&) { return g_menu.Ready(); });
    }
}
