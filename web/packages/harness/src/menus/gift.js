// The plugin's side of the gift menu (src/surfaces/gift/Gift.cpp over src/surfaces/items), for the harness.
// The scenario's data:
//   menu        what the game has set before it builds the menu:
//                 other     the name of the one the player gives to or takes from; without one the page is
//                           told "Gift"
//                 giving    false when the other one is the giver and the player takes
//   items       what the giver has that may be given, as ./shared/items.js reads them
//   arriving    the items the 'itemAdded' event adds, one each time
// The page is told the menu's items change hands, and lists one side only. Besides the shared messages it sends
// "transfer|<index>|<count>".
import { Form, itemCard, itemList, itemMenu, listEvents, listRows, removeItems } from './shared/items.js';

const apple = { text: 'Red Apple', type: Form.Alchemy, filter: 0x20, value: 3, weight: 0.1, card: { type: 5, effects: 'Restore 2 points of Health.' } };

export default {
  title: 'Gift',
  page: 'items',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const other = data.menu?.other;
    const giving = data.menu?.giving !== false;
    const list = itemList(data.items, giving);

    return itemMenu(game, (menu) => ({
      id: 'gift',
      page: () => ({ title: other || 'Gift', transfer: true, verbs: ['Take', 'Give'] }),
      closeKeys: [],
      list,
      rows: () => listRows(list),
      card: itemCard,
      model: true,

      // The game's gift menu has no favorites.
      favorite: () => false,

      // ItemSelect with no argument or a hand is not what the game's gift movie sends.
      use(item) {
        game.note(`ItemSelect without a count: what the game does with "${item.text}" is not known`);
        return false;
      },

      // "transfer|<index>|<count>": ItemSelect with the count. A count of 0 is a plain press: one.
      other(name, numbers) {
        if (name !== 'transfer' || numbers.length !== 2 || numbers[1] < 0) return false;
        const item = list[numbers[0]];
        const count = Math.min(Math.max(numbers[1], 1), Math.max(item.count, 1));
        game.note(`sound: ${count} of "${item.text}" ${giving ? 'given to' : 'taken from'} ${other || 'the other one'}`);
        removeItems(list, item, count);
        return true;
      },

      events: listEvents(game, menu, list, {
        arriving: data.arriving?.length ? data.arriving : [apple],
        mine: giving,
        added: 'The giver gets something more to give',
        removed: 'The giver no longer has something',
        closes: 'The game closes the menu',
      }),
    }));
  },
};
