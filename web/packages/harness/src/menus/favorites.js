// The plugin's side of the Favorites menu (src/surfaces/favorites/: Favorites.cpp, Groups.cpp, GroupUse.cpp),
// for the harness, and behind it the part of the game the plugin acts on: what the player holds and wears.
//
// The scenario's data is what the game and the plugin hold:
//   state      what the page is shown with: { closeKeys: [codes], hotkeys: [[codes] for each of the eight] }
//   favorites  the game's list of favorites, in its order: [{ id, text, form, count, hotkey, where, ... }]
//                id      what a group knows it by (the plugin's ItemKey)
//                form    the game's form type: 'Weapon', 'Armor', 'Ammo', 'Light', 'AlchemyItem', 'Ingredient',
//                        'Spell', 'Scroll', 'Shout', or anything else
//                count   how many are carried; the game puts it in the name it lists
//                hotkey  0 to 7, or none
//                where   how it is in use now: 'right', 'left', 'both' (hands), 'worn', 'voice', or not
//                hands   2 for a weapon or spell that takes both
//                slot    a spell with a place of its own: 'voice' (a power), 'left', 'right'
//                slots   the places on the body a piece of armor takes: ['body'], ['head', 'hair']
//                shield  a shield: worn, and takes the left hand
//                poison  a poison: the game asks before it goes on the weapon
//   groups     the eight groups: [{ items: [ids, in the order added], unequipArmor, unequipHands, mainHand,
//              offHand }], the hands as ids
//   delay      how long the game takes to act on 'use', 'hotkey' and 'usegroup', in ms (0)
//   wanted     true sends what the page would like and the plugin does not send today (docs/contracts/
//              favorites.md): each favorite's 'type', the game's number for its form type

// HudArt::Tint: an enchanted weapon or piece of armor is blue, a potion (not food) or a scroll green.
function tintOf(one) {
  if ((one.form === 'Weapon' || one.form === 'Armor') && one.enchanted) return 'enchanted';
  if ((one.form === 'AlchemyItem' && !one.food) || one.form === 'ScrollItem') return 'consumable';
  return '';
}

export default {
  title: 'Favorites',
  page: 'favorites',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const favorites = data.favorites ?? [];
    const groups = Array.from({ length: groupCount }, (_, at) => ({
      items: [],
      unequipArmor: false,
      unequipHands: false,
      mainHand: '',
      offHand: '',
      ...data.groups?.[at],
    }));
    const delay = data.delay ?? 0;
    const timers = new Set(); // what the game has yet to hear or to do

    const byId = (id) => favorites.find((one) => one.id === id);
    const indexOf = (id) => (id ? favorites.findIndex((one) => one.id === id) : -1);
    const other = (hand) => (hand === 'right' ? 'left' : 'right');
    const isShield = (one) => one.where === 'worn' && !!one.shield;

    // Rows: the favorites as the game gave them to its own movie, with the kind and the groups added.
    const rows = () =>
      favorites.map((one, index) => ({
        index,
        text: `${one.text ?? ''}${one.count === undefined || one.count === 1 ? '' : ` (${one.count})`}`,
        equipState: equipStates[one.where] ?? 0,
        hotkey: one.hotkey ?? -1,
        kind: kinds[one.form] ?? '',
        groups: groups.flatMap((group, at) => (group.items.includes(one.id) ? [at] : [])),
        stolen: !!one.stolen,
        ...(one.quest ? { quest: true } : {}),
        ...(data.wanted && types[one.form] !== undefined && { type: types[one.form] }),
        ...(tintOf(one) && { tint: tintOf(one) }),
      }));

    // Sets: how each of the eight groups is used.
    const sets = () =>
      groups.map((group) => ({
        unequipArmor: group.unequipArmor,
        unequipHands: group.unequipHands,
        main: indexOf(group.mainHand),
        off: indexOf(group.offHand),
      }));

    const list = () => ({ favorites: rows(), sets: sets() });

    // What the game does a moment later: it hears the page on its own thread, after the page's call has
    // returned, and it acts on 'use', 'hotkey' and 'usegroup' in its own time after that.
    function later(act, ms = 0) {
      const timer = setTimeout(() => {
        timers.delete(timer);
        act();
      }, ms);
      timers.add(timer);
    }

    // Takes whatever is in a hand out of it. A spell in both hands stays in the other; a two-handed weapon,
    // and in the left a shield, go altogether.
    function empty(hand) {
      for (const one of favorites) {
        if (one.where === hand || (hand === 'left' && isShield(one))) one.where = '';
        else if (one.where === 'both') one.where = one.form === 'Spell' && one.hands !== 2 ? other(hand) : '';
      }
    }

    // Puts a favorite in use, and out of use what it takes the place of.
    function put(one, where) {
      const was = one.where;
      if (where === 'both') {
        empty('right');
        empty('left');
      } else if (where === 'right' || where === 'left') {
        empty(where);
        // The same spell in the other hand too is in both.
        if (one.form === 'Spell' && (was === other(where) || was === 'both')) where = 'both';
      } else if (where === 'voice') {
        for (const spoken of favorites) if (spoken.where === 'voice') spoken.where = '';
      } else {
        if (one.shield) empty('left');
        const shares = (worn) => (one.form === 'Ammo' ? worn.form === 'Ammo' : worn.form === 'Armor' && (one.slots ?? []).some((slot) => worn.slots?.includes(slot)));
        for (const worn of favorites) if (worn.where === 'worn' && shares(worn)) worn.where = '';
      }
      one.where = where;
    }

    // One of them is eaten, drunk or used up. The last one is a favorite no more: the game's list is one
    // shorter, and every favorite after it has a new number.
    function consume(one) {
      one.count = (one.count ?? 1) - 1;
      game.note(`sound: "${one.text ?? ''}" is used; ${Math.max(one.count, 0)} left`);
      if (one.count <= 0) favorites.splice(favorites.indexOf(one), 1);
    }

    // ItemSelect, as the game's own menu does when the player picks a favorite: it is equipped, or taken off
    // if it is on; a potion or food is taken.
    function select(one) {
      const flip = (where) => (one.where ? (one.where = '') : put(one, where));
      switch (one.form) {
        case 'Weapon':
        case 'Scroll':
          flip(one.hands === 2 ? 'both' : 'right');
          break;
        case 'Spell':
          flip(one.slot === 'voice' ? 'voice' : one.hands === 2 ? 'both' : (one.slot ?? 'right'));
          break;
        case 'Shout':
          flip('voice');
          break;
        case 'Armor':
        case 'Ammo':
          flip('worn');
          break;
        case 'Light':
          flip('left');
          break;
        case 'AlchemyItem':
          if (one.poison) poison(one);
          else consume(one);
          return;
        case 'Ingredient':
          consume(one);
          return;
        default:
          game.note(`"${one.text ?? ''}" is nothing the game equips or takes: nothing happens`);
          return;
      }
      game.note(`sound: equip or unequip. "${one.text ?? ''}" is now ${one.where ? `in use (${one.where})` : 'not in use'}`);
    }

    // A poison goes on the weapon in hand, and the game asks first, in a message box above the page.
    function poison(one) {
      const weapon = favorites.find((held) => held.form === 'Weapon' && held.where);
      if (!weapon) {
        game.note('the game says, in the HUD: "You must have a weapon equipped to use a poison."');
        return;
      }
      game.messageBox(`Do you wish to poison your ${weapon.text}?`, ['Yes', 'No']).then((answer) => {
        if (answer < 0) return;
        if (answer === 0) consume(one);
        game.reopen();
      });
    }

    // Hotkey: on the key (0 to 7), or off the one it is on, as the game's menu does for that key's press.
    function hotkey(one, key) {
      if (one.hotkey === key) {
        one.hotkey = -1;
        return;
      }
      for (const held of favorites) if (held.hotkey === key) held.hotkey = -1;
      one.hotkey = key;
    }

    // Groups::Toggle: in the group, or out of it when it is in. One taken out is no longer a hand of the group.
    function toggle(at, id) {
      const group = groups[at];
      if (!group) return 'none';
      if (group.items.includes(id)) {
        group.items = group.items.filter((held) => held !== id);
        if (group.mainHand === id) group.mainHand = '';
        if (group.offHand === id) group.offHand = '';
        return 'removed';
      }
      if (group.items.length >= most) return 'full';
      group.items.push(id);
      return 'added';
    }

    // What the player holds in a hand now, as a group would know it. A shield is the left hand's.
    const held = (hand) => favorites.find((one) => one.where === hand || one.where === 'both' || (hand === 'left' && isShield(one)))?.id ?? '';

    // SetGroup: 0 turns "unequip armor" on or off, 1 "unequip hands", 2 makes what the player holds the group's
    // main and off hand, as far as those are favorites of the group.
    function setGroup(at, what) {
      if (what > 2) return;
      const group = groups[at];
      if (group && what === 0) group.unequipArmor = !group.unequipArmor;
      else if (group && what === 1) group.unequipHands = !group.unequipHands;
      else if (group) {
        const main = held('right');
        const off = held('left');
        group.mainHand = group.items.includes(main) ? main : '';
        // A two-handed weapon is in both: it is the main hand.
        group.offHand = off !== main && group.items.includes(off) ? off : '';
      }
      game.update(list());
    }

    // UseGroup: every favorite of the group, as far as hands, voice and body have room. The off hand first,
    // then the main hand, then the rest in the order they were put in.
    function useGroup(at) {
      const group = groups[at];
      if (!group) return;
      const hasOff = !!group.offHand;
      const hasMain = !!group.mainHand && group.mainHand !== group.offHand;
      const order = [
        ...(hasOff ? [group.offHand] : []),
        ...(hasMain ? [group.mainHand] : []),
        ...group.items.filter((id) => !(hasOff && id === group.offHand) && !(hasMain && id === group.mainHand)),
      ];
      const found = [];
      let gone = 0;
      for (const id of order) {
        const one = byId(id);
        if (one) found.push(one);
        else {
          toggle(at, id);
          gone += 1;
        }
      }
      if (!found.length) {
        game.note(`group ${at + 1} has nothing to use, and ${gone} that are favorites no more were taken out`);
        return;
      }

      // What the group has taken so far.
      let right = false;
      let left = false;
      let spoken = false;
      const worn = new Set();
      let used = 0;
      const take = (one, where) => {
        put(one, where);
        used += 1;
      };
      // The right hand, or the left when the right is taken or the left is asked for. Nothing when both are.
      const hand = (leftFirst) => {
        if (!right && !(leftFirst && !left)) {
          right = true;
          return 'right';
        }
        if (!left) {
          left = true;
          return 'left';
        }
        return '';
      };
      const both = () => {
        if (right || left) return false;
        right = left = true;
        return true;
      };

      if (group.unequipHands) {
        empty('right');
        empty('left');
      }

      const poisons = [];
      for (const one of found) {
        const offHand = hasOff && one.id === group.offHand;
        let to = '';
        switch (one.form) {
          case 'Weapon':
            if (one.hands !== 2) to = hand(offHand);
            else if (both()) to = 'both';
            break;
          case 'Armor':
            if (one.shield) {
              if (!left) {
                left = true;
                to = 'worn';
              }
            } else if (!(one.slots ?? []).some((slot) => worn.has(slot))) {
              for (const slot of one.slots ?? []) worn.add(slot);
              to = 'worn';
            }
            break;
          case 'Light':
            if (!left) {
              left = true;
              to = 'left';
            }
            break;
          case 'Scroll':
            to = hand(offHand);
            break;
          case 'AlchemyItem':
            if (one.poison) poisons.push(one);
            else {
              consume(one);
              used += 1;
            }
            break;
          case 'Ingredient':
            consume(one);
            used += 1;
            break;
          case 'Ammo':
            to = 'worn';
            break;
          case 'Spell':
            if (one.slot === 'voice') {
              if (!spoken) {
                spoken = true;
                to = 'voice';
              }
            } else if (one.hands === 2) {
              if (both()) to = 'both';
            } else if (one.slot === 'left' || one.slot === 'right') {
              const taken = one.slot === 'left' ? left : right;
              if (!taken) {
                if (one.slot === 'left') left = true;
                else right = true;
                to = one.slot;
              }
            } else {
              to = hand(offHand);
            }
            break;
          case 'Shout':
            if (!spoken) {
              spoken = true;
              to = 'voice';
            }
            break;
          default:
            break;
        }
        if (to) take(one, to);
      }
      // Poisons last, so they go on the weapon the group drew.
      for (const one of poisons) {
        consume(one);
        used += 1;
      }

      let off = 0;
      if (group.unequipArmor) {
        for (const one of favorites) {
          if (one.form === 'Armor' && one.where === 'worn' && !one.shield && !(one.slots ?? []).some((slot) => worn.has(slot))) {
            one.where = '';
            off += 1;
          }
        }
      }
      game.note(
        `sound: equip, once. Group ${at + 1} used: ${used} of its favorites, ${off} other favorite pieces of armor came off` +
          `${group.unequipArmor ? ' (and whatever else the player wore that is no favorite)' : ''}, and ${gone} that are favorites no more were taken out`,
      );
    }

    // A whole number as std::from_chars reads one, or null.
    const number = (text) => (/^\d+/.test(text) ? parseInt(text, 10) : null);
    // "<a>|<b>" as two numbers, or null.
    const pair = (text) => {
      const bar = text.indexOf('|');
      const numbers = [number(text.slice(0, bar)), number(text.slice(bar + 1))];
      return bar < 0 || numbers.includes(null) ? null : numbers;
    };

    // "favorites", "use|<index>", "hotkey|<index>|<key 0 to 7>", "group|<index>|<group 0 to 7>",
    // "usegroup|<group 0 to 7>", "groupset|<group 0 to 7>|<what>"
    function hear(message) {
      if (message === 'favorites') {
        game.update(list());
      } else if (message.startsWith('use|')) {
        const one = favorites[number(message.slice(4)) ?? -1];
        if (one) later(() => select(one), delay);
      } else if (message.startsWith('hotkey|')) {
        const [index, key] = pair(message.slice(7)) ?? [];
        const one = favorites[index];
        if (one && key < groupCount) later(() => hotkey(one, key), delay);
      } else if (message.startsWith('usegroup|')) {
        const at = number(message.slice(9));
        if (at !== null) later(() => useGroup(at), delay);
      } else if (message.startsWith('groupset|')) {
        const numbers = pair(message.slice(9));
        if (numbers) setGroup(...numbers);
      } else if (message.startsWith('group|')) {
        const [index, at] = pair(message.slice(6)) ?? [];
        if (!favorites[index]) return;
        const change = toggle(at, favorites[index].id);
        game.update({ ...list(), ...(change === 'full' && { full: at }) });
      }
    }

    return {
      // The keys the page needs besides the menu's own: the game's Favorites key, which closes the menu as it
      // opened it, and the eight hotkeys.
      state: () => structuredClone(data.state ?? {}),

      // The game hears the page a turn later, as on its own thread: after the page's call has returned.
      onPage(message) {
        later(() => hear(message));
      },

      // What the game was still to hear or to do when the menu closed is left undone.
      closed() {
        for (const timer of timers) clearTimeout(timer);
        timers.clear();
      },

      // The plugin sends this page nothing it did not ask for: these change what the game holds, and the page
      // hears of it when it next asks for the list.
      events: [
        {
          id: 'handsEmptied',
          label: "The game empties the player's hands (the page is not told)",
          run() {
            empty('right');
            empty('left');
            game.note('the plugin sends nothing: the page shows it at its next "favorites"');
          },
        },
        {
          id: 'favoriteGone',
          label: 'The first favorite leaves the pack: every number after it changes (the page is not told)',
          run() {
            const [gone] = favorites.splice(0, 1);
            game.note(`"${gone?.text ?? ''}" is a favorite no more. The plugin sends nothing: the page's rows keep their old numbers until its next "favorites"`);
          },
        },
      ],
    };
  },
};

// Groups::kGroups, and Groups::kMost: the favorites one group takes.
const groupCount = 8;
const most = 32;

// The tab a favorite is listed under, by its form type (Kind in Favorites.cpp). Anything else is under All only.
const kinds = {
  Weapon: 'gear',
  Armor: 'gear',
  Ammo: 'gear',
  Light: 'gear',
  AlchemyItem: 'aid',
  Ingredient: 'aid',
  Spell: 'magic',
  Scroll: 'magic',
  Shout: 'magic',
};

// The game's number for each form type (RE::FormType), which the page would like as 'type'.
const types = { Spell: 22, Scroll: 23, Armor: 26, Ingredient: 30, Light: 31, Misc: 32, Weapon: 41, Ammo: 42, AlchemyItem: 46, Shout: 119 };

// The game's equipState for how a favorite is in use: 1 worn or in use, 2 left hand, 3 right hand, 4 both.
const equipStates = { worn: 1, voice: 1, left: 2, right: 3, both: 4 };
