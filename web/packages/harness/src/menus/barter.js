// The plugin's side of the barter menu (src/surfaces/barter/Barter.cpp over src/surfaces/items), for the
// harness. The scenario's data:
//   menu        what the game has set before it builds the menu:
//                 merchant   the merchant's name; without one the page is told "Merchant"
//                 buyMult    what an item's worth is multiplied by when the player buys it
//                 sellMult   and when the player sells it. Without both nothing can be bought or sold, as when
//                            the game's movie does not say them
//   gold        { player, merchant }: each side's gold
//   items       both sides in the one list, as the game lists them and ./shared/items.js reads them: an item
//               with "mine" is the player's, any other the merchant's. "value" is the item's worth: the page is
//               sent the price
//   arriving    the items the 'itemAdded' event adds to the merchant's, one each time
// The page is told the menu moves items between two sides, as buying and selling. Besides the shared messages
// it sends "transfer|<index>|<count>".
import { Form, addItems, itemCard, itemList, itemMenu, listEvents, listRows, removeItems } from './shared/items.js';

const lockpick = { text: 'Lockpick', type: Form.Misc, filter: 0x200, count: 5, value: 2, weight: 0, card: { type: 3 } };

export default {
  title: 'Barter',
  page: 'items',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const merchant = data.menu?.merchant;
    const who = merchant || 'the merchant';
    const buy = data.menu?.buyMult ?? 0;
    const sell = data.menu?.sellMult ?? 0;
    const known = buy > 0 && sell > 0;
    const gold = { player: 0, merchant: 0, ...data.gold };
    const list = itemList(data.items, false);

    // As the game's movie prices an item: one the player sells, or one the player buys, which costs 1 at least.
    const price = (item) => Math.floor((item.mine ? item.value * sell : Math.max(item.value * buy, 1)) + 0.5);

    return itemMenu(game, (menu) => ({
      id: 'barter',
      page: () => ({ title: merchant || 'Merchant', transfer: true, sides: true, verbs: ['Buy', 'Sell'] }),
      closeKeys: [],
      list,

      // Each item at the price it changes hands for.
      rows() {
        if (!known) game.note('the movie does not say what the merchant\'s prices are: nothing can be bought or sold');
        return listRows(list, { value: known ? price : undefined, sides: true });
      },

      // The game's own card for the item, with the price in place of the item's worth.
      card(item) {
        const card = itemCard(item);
        if (known && typeof card.value === 'number') card.value = price(item);
        return card;
      },
      model: true,

      // Each side's gold goes with the list.
      also(update) {
        update.gold = gold.player;
        update.theirGold = gold.merchant;
      },

      // The game's barter menu has no favorites.
      favorite: () => false,

      // ItemSelect with no argument or a hand is not what the game's barter movie sends.
      use(item) {
        game.note(`ItemSelect without a count and a price: what the game does with "${item.text}" is not known`);
        return false;
      },

      // "transfer|<index>|<count>": ItemSelect with the count, the price of one and whose it is. Bought when
      // the item is the merchant's, else sold. A count of 0 is a plain press: one.
      other(name, numbers) {
        if (name !== 'transfer' || numbers.length !== 2 || numbers[1] < 0) return false;
        const item = list[numbers[0]];
        if (item.card === false || !known) return false;
        const count = Math.min(Math.max(numbers[1], 1), Math.max(item.count, 1));
        const sum = price(item) * count;
        if (item.mine) {
          // A merchant pays no more than the gold they have.
          const paid = Math.min(sum, gold.merchant);
          gold.merchant -= paid;
          gold.player += paid;
          game.note(`sound: ${count} of "${item.text}" sold to ${who} for ${paid} gold`);
        } else {
          if (sum > gold.player) {
            game.note(`notification: "You don't have enough gold." (${count} of "${item.text}" cost ${sum})`);
            return false;
          }
          gold.player -= sum;
          gold.merchant += sum;
          game.note(`sound: ${count} of "${item.text}" bought from ${who} for ${sum} gold`);
        }
        addItems(list, item, count, !item.mine);
        removeItems(list, item, count);
        return true;
      },

      events: [
        ...listEvents(game, menu, list, {
          arriving: data.arriving?.length ? data.arriving : [lockpick],
          mine: false,
          added: `${who} gets something new to sell`,
          removed: `${who} no longer has something`,
          closes: 'The game closes the menu',
        }),
        {
          id: 'goldChanged',
          label: 'The player gains 100 gold',
          run() {
            gold.player += 100;
            menu.relist();
          },
        },
        {
          id: 'theirGoldChanged',
          label: `${who} gains 500 gold`,
          run() {
            gold.merchant += 500;
            menu.relist();
          },
        },
      ],
    }));
  },
};
