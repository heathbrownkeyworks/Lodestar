// The plugin's side of the magic menu (src/surfaces/magic/Magic.cpp over src/surfaces/items), for the harness.
// The scenario's data:
//   items         the game's list: the spells, powers, shouts and abilities the player has and the active
//                 effects on them. Each has text, equipState, favorite, enabled, filter and type, all optional,
//                 and:
//                   card   what the game puts on its card besides its name; false when the game has none
//                   game   what the game knows of it that its list does not say:
//                          { hand: 'two' } a spell cast with both hands, { voice: true } a power
//   dragonSouls   unspent dragon souls (defaults to 2 when the list has shouts, else 0)
//   arriving      the spells the 'itemAdded' event adds, one each time
//   effects       the active effects the 'effectGained' event adds, one each time
//   closeKeys     the keys bound to Quick Magic and to the Tab menu, when they are not P and Tab
// The page is told the menu can put in a hand, favorite, and unlock shout words.
import { Equip, FAVORITES, Form, equipEvent, hold, itemMenu, listEvents, only, sorted } from './shared/items.js';

const blank = { text: '', equipState: 0, favorite: false, enabled: true, filter: 0, type: Form.Spell };

const ACTIVE_EFFECTS = 0x100; // the filter flag of the active effects' category

const candlelight = {
  text: 'Candlelight',
  filter: 0x2,
  card: { type: 7, magicSchoolName: 'Alteration', castLevel: 0, spellCost: 21, castTime: 0.5, effects: 'Creates a hovering light that lasts for <font color="#FFFFFF">60</font> seconds.' },
};
const wellRested = { text: 'Well Rested', type: Form.MagicEffect, filter: ACTIVE_EFFECTS, card: { type: 11, effects: 'All skills improve 10% faster.', timeRemaining: 28800 } };

// What the plugin sends of the game's list (MagicRules::Listed): an entry the game lists under a category, as
// its own menu shows only those, and with a name. An ability is listed under none.
const listed = (item) => item.filter !== 0 && item.text !== '';

// Spoken, not held: a power or a shout.
const voiced = (item) => item.type === Form.Shout || !!item.game?.voice;

function nextLockedSlot(card) {
  if (!card) return -1;
  for (const slot of [0, 1, 2]) {
    const dragon = typeof card[`dragonWord${slot}`] === 'string' ? card[`dragonWord${slot}`].trim() : '';
    const meaning = typeof card[`word${slot}`] === 'string' ? card[`word${slot}`].trim() : '';
    if ((dragon || meaning) && !card[`unlocked${slot}`]) return slot;
  }
  return -1;
}

export default {
  title: 'Magic',
  page: 'items',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const list = (data.items ?? []).map((item) => item && { ...blank, ...item, card: item.card && typeof item.card === 'object' ? { ...item.card } : item.card });
    const effects = data.effects?.length ? data.effects : [wellRested];
    let dragonSouls = data.dragonSouls ?? (list.some((item) => item?.type === Form.Shout) ? 2 : 0);
    let nextEffect = 0;

    return itemMenu(game, (menu) => ({
      id: 'magic',
      page: () => ({ title: 'Magic', hands: true, favorite: true, unlock: true }),
      closeKeys: data.closeKeys ?? ['KeyP', 'Tab'],
      list,

      // The game's list has no count, value or weight for these, and they are all the player's.
      rows() {
        const rows = [];
        list.forEach((item, index) => {
          if (!item || !listed(item)) return;
          rows.push({ enabled: item.enabled, equipState: item.equipState, favorite: item.favorite, filter: item.filter, index, text: item.text, type: item.type });
        });
        return rows;
      },

      also(update) {
        update.dragonSouls = dragonSouls;
      },

      card: (item) => (item.card === false ? {} : sorted({ name: item.text, ...item.card })),
      model: false,

      // The game's menu does this in its own key handling. Only a spell or a shout can be a favorite.
      favorite(item) {
        if (item.type !== Form.Spell && item.type !== Form.Shout) return false;
        item.favorite = !item.favorite;
        item.filter = (item.favorite ? item.filter | FAVORITES : item.filter & ~FAVORITES) >>> 0;
        return true;
      },

      // ItemSelect, with no argument or with the hand.
      use(item, hand) {
        if (item.type === Form.MagicEffect) {
          game.note(`"${item.text}" is an active effect: nothing happens`);
          return false;
        }
        if (!item.enabled) {
          game.note(`sound: the shout fails, no word of "${item.text}" is unlocked`);
          return false;
        }
        if (voiced(item)) only(list, item, voiced);
        else hold(list, item, hand, true);
        game.note(`sound: "${item.text}" is ${item.equipState ? 'readied' : 'put away'}`);
        return true;
      },

      // unlock|<index>: spends a dragon soul to unlock the next known-but-locked word of a shout.
      other(name, numbers) {
        if (name !== 'unlock' || numbers.length !== 1) return false;
        const item = list[numbers[0]];
        if (!item || item.type !== Form.Shout || dragonSouls < 1) return false;
        const slot = nextLockedSlot(item.card);
        if (slot < 0) return false;
        dragonSouls -= 1;
        item.card = { ...item.card, [`unlocked${slot}`]: true };
        item.enabled = true;
        game.note(`sound: UISkillNewShoutLearned ("${item.card[`dragonWord${slot}`]}" on "${item.text}", ${dragonSouls} left)`);
        return true;
      },

      events: [
        ...listEvents(game, menu, list, {
          arriving: (data.arriving?.length ? data.arriving : [candlelight]).map((item) => ({ ...blank, ...item })),
          added: 'A spell is learned',
          removed: 'A spell is forgotten',
          closes: 'The game closes the menu',
        }),
        {
          id: 'effectGained',
          label: 'An active effect begins',
          run() {
            list.push({ ...blank, ...effects[nextEffect++ % effects.length] });
            menu.relist();
          },
        },
        {
          id: 'effectEnded',
          label: 'An active effect ends',
          run() {
            const at = list.findIndex((item) => item?.type === Form.MagicEffect);
            if (at >= 0) list.splice(at, 1);
            menu.relist();
          },
        },
        equipEvent(menu, list, (item) => item.type === Form.Shout && item.enabled),
      ],
    }));
  },
};
