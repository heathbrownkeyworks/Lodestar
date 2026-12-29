// The plugin's side of the inventory (src/surfaces/inventory/Inventory.cpp over src/surfaces/items), for the
// harness. The scenario's data:
//   items       the player's items, as ./shared/items.js reads them
//   arriving    the items the 'itemAdded' event adds, one each time
//   closeKeys   the keys bound to Quick Inventory and to the Tab menu, when they are not I and Tab
// The page is told the menu can drop, put in a hand and favorite. Besides the shared messages it sends
// "drop|<index>|<count>".
import { FAVORITES, Form, addItems, equipEvent, itemCard, itemList, itemMenu, listEvents, listRows, removeItems, useItem } from './shared/items.js';

// What the game's own menu lets the player make a favorite.
const canBeFavorite = [Form.Weapon, Form.Armor, Form.Ammo, Form.Light, Form.Alchemy, Form.Ingredient, Form.Scroll];

const sweetRoll = { text: 'Sweet Roll', type: Form.Alchemy, filter: 0x20, value: 2, weight: 0.1, card: { type: 5, effects: 'Restore 5 points of Health.' } };
const gold = { text: 'Gold', type: Form.Misc, filter: 0x200, value: 1, weight: 0, card: { type: 3 } };

export default {
  title: 'Inventory',
  page: 'items',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const list = itemList(data.items, true);

    return itemMenu(game, (menu) => ({
      id: 'inventory',
      page: () => ({ title: 'Inventory', drop: true, hands: true, favorite: true }),
      closeKeys: data.closeKeys ?? ['KeyI', 'Tab'],
      list,
      rows: () => listRows(list),
      card: itemCard,
      model: true,

      // The game's menu does this in its own key handling: the inventory is changed as that changes it.
      favorite(item) {
        if (!canBeFavorite.includes(item.type)) return false;
        item.favorite = !item.favorite;
        item.filter = (item.favorite ? item.filter | FAVORITES : item.filter & ~FAVORITES) >>> 0;
        return true;
      },

      // ItemSelect, with no argument or with the hand.
      use: (item, hand) => useItem(game, list, item, hand),

      // "drop|<index>|<count>": ItemDrop with the count.
      other(name, numbers) {
        if (name !== 'drop' || numbers.length !== 2 || numbers[1] <= 0) return false;
        const item = list[numbers[0]];
        if (item.game?.quest) {
          game.note(`notification: "Quest items cannot be removed from your inventory." ("${item.text}")`);
          return false;
        }
        const count = Math.min(numbers[1], Math.max(item.count, 1));
        game.note(`sound: ${count} of "${item.text}" dropped into the world at the player's feet`);
        removeItems(list, item, count);
        return true;
      },

      events: [
        ...listEvents(game, menu, list, {
          arriving: data.arriving?.length ? data.arriving : [sweetRoll],
          mine: true,
          added: 'An item is added to the inventory',
          removed: 'An item is taken from the inventory',
          closes: 'The game closes the menu',
        }),
        {
          id: 'goldChanged',
          label: 'The player gains 250 gold',
          run() {
            addItems(list, gold, 250, true);
            menu.relist();
          },
        },
        equipEvent(menu, list, (item) => item.type === Form.Armor),
      ],
    }));
  },
};
