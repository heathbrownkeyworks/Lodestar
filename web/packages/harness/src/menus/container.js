// The plugin's side of the container menu (src/surfaces/container/Container.cpp over src/surfaces/items), for
// the harness. The scenario's data:
//   menu        what the game has set before it builds the menu:
//                 target     the name of what or who is opened; without one the page is told "Container"
//                 mode       0 looting, 1 stealing, 2 picking a pocket, 3 trading with a follower
//                 capacity   mode 3: the weight the follower can carry
//   items       both sides in the one list, as the game lists them and ./shared/items.js reads them: an item
//               with "mine" is the player's, any other the container's
//   arriving    the items the 'itemAdded' event puts in the container, one each time
// The page is told the menu moves items between two sides and can put in a hand. Besides the shared messages it
// sends "transfer|<index>|<count>" and "takeall".
import { Form, addItems, itemCard, itemList, itemMenu, listEvents, listRows, removeItems, stolen, useItem } from './shared/items.js';

const Mode = { loot: 0, steal: 1, pickpocket: 2, follower: 3 };

const septims = { text: 'Gold', type: Form.Misc, filter: 0x200, count: 12, value: 1, weight: 0, card: { type: 3 } };

export default {
  title: 'Container',
  page: 'items',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const mode = data.menu?.mode ?? Mode.loot;
    const target = data.menu?.target;
    const capacity = data.menu?.capacity;
    const list = itemList(data.items, false);
    const who = target || 'the container';

    // What the other side holds weighs this much.
    const held = () => list.reduce((sum, item) => sum + (item && !item.mine ? item.weight * Math.max(item.count, 1) : 0), 0);

    // The owner of a pocket notices some things go or come: the game closes the menu.
    function caught(item) {
      if (mode !== Mode.pickpocket || !item.game?.caught) return false;
      game.note(`${who} notices "${item.text}": the game closes the menu`);
      game.close();
      return true;
    }

    // Count of an item to the player. What is not the player's to take is stolen.
    function take(item, count) {
      if (caught(item)) return null;
      const mine = addItems(list, item, count, true, mode === Mode.steal || mode === Mode.pickpocket ? stolen(item) : {});
      removeItems(list, item, count);
      game.note(`sound: ${count} of "${item.text}" taken from ${who}`);
      return mine;
    }

    function give(item, count) {
      if (item.game?.quest) {
        game.note(`notification: "Quest items cannot be removed from your inventory." ("${item.text}")`);
        return false;
      }
      if (mode === Mode.follower && capacity !== undefined && held() + item.weight * count > capacity) {
        game.note(`notification: "${who} cannot carry any more."`);
        return false;
      }
      if (caught(item)) return false;
      addItems(list, item, count, false);
      removeItems(list, item, count);
      game.note(`sound: ${count} of "${item.text}" given to ${who}`);
      return true;
    }

    return itemMenu(game, (menu) => ({
      id: 'container',
      page: () => ({
        title: target || 'Container',
        hands: true,
        transfer: true,
        sides: true,
        verbs: ['Take', 'Give'],
        takeAll: mode !== Mode.follower,
        weightless: true,
        mode,
      }),
      closeKeys: [],
      list,
      rows: () => listRows(list, { sides: true }),
      card: itemCard,
      model: true,

      // The game's container menu has no favorites.
      favorite: () => false,

      // EquipItem with the hand: an item that is not the player's yet is taken first, one of it.
      use(item, hand) {
        if (item.mine) return useItem(game, list, item, hand);
        const taken = take(item, 1);
        if (taken) useItem(game, list, taken, hand);
        return !!taken;
      },

      // "transfer|<index>|<count>": ItemTransfer, to the player when the item is the other side's, else to the
      // other side. A count of 0 is a plain press: one, or all of what weighs nothing and is taken.
      // "takeall": TakeAllItems.
      other(name, numbers) {
        if (name === 'takeall' && numbers.length === 0) {
          if (mode === Mode.pickpocket || mode === Mode.follower) {
            game.note('TakeAllItems: the game takes nothing from a pocket or a follower');
            return false;
          }
          for (const item of list.filter((other) => other && !other.mine)) take(item, Math.max(item.count, 1));
          game.note('everything is taken: the game closes the menu');
          game.close();
          return false;
        }
        if (name !== 'transfer' || numbers.length !== 2 || numbers[1] < 0) return false;
        const item = list[numbers[0]];
        const has = Math.max(item.count, 1);
        const whole = numbers[1] === 0 && !item.mine && item.weight === 0;
        const count = whole ? has : Math.min(Math.max(numbers[1], 1), has);
        return item.mine ? give(item, count) : !!take(item, count);
      },

      events: listEvents(game, menu, list, {
        arriving: data.arriving?.length ? data.arriving : [septims],
        mine: false,
        added: `Something is put in ${who}`,
        removed: `Something is taken from ${who}`,
        closes: 'The game closes the menu',
      }),
    }));
  },
};
