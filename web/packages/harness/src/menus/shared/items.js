// What the plugin's five item menus share (src/surfaces/items/ItemMenu.cpp), for the harness. Inventory,
// magic, container, barter and gift work the same way, which is here; what a menu lists and what can be done
// with it is in its own file beside ../index.js, as in the plugin.
// Not a menu itself: the glob in ../index.js takes only the files beside it.
//
// The page sends "items", "select|<index>", "use|<index>|<hand>", "favorite|<index>" and what the menu's own
// file takes. It is sent { items, ... } whenever the game has listed its items, and { card, of } for the item
// it selected. An index is the item's place in the game's list, which does not outlast a new list.

// The game's form types, as far as these menus list them (RE::FormType).
export const Form = {
  MagicEffect: 18,
  Spell: 22,
  Scroll: 23,
  Armor: 26,
  Book: 27,
  Ingredient: 30,
  Light: 31,
  Misc: 32,
  Weapon: 41,
  Ammo: 42,
  Key: 45,
  Alchemy: 46,
  SoulGem: 52,
  Shout: 119,
};

// equipState, as the game numbers it.
export const Equip = { none: 0, on: 1, left: 2, right: 3, both: 4 };

// The filter flag of the favorites category, which a favorite is listed under besides its own.
export const FAVORITES = 1;

// How far the other side's filter flags are from the player's in a menu with two sides.
const OTHER_SIDE = 10;

// The plugin's JSON has every object's keys in order of name (nlohmann::json).
export const sorted = (object) => Object.fromEntries(Object.entries(object).sort(([a], [b]) => (a < b ? -1 : a > b ? 1 : 0)));

const blank = { text: '', count: 1, equipState: 0, favorite: false, enabled: true, filter: 0, type: 0, value: 0, weight: 0 };

// The game's list of items (RE::ItemList), from a fixture: each item at its place, which is its "index" to the
// page. A place can be empty (null), as in the game: the page is not told of it and no index is its.
// An item has the fields of the game's list, all optional (text, count, equipState, favorite, enabled, filter,
// type, value, weight, mine) and:
//   card   what the game puts on its card besides its name, value and weight; false when the game has none
//   game   what the game knows of it that its list does not say:
//          { hand: 'two', slot: 'body', quest, poison, tome, caught }
//   art    the icon the plugin names for it (HudArt::ObjectArt), when the guess below would be wrong
// filter is the player's side's flag for the item's category: the other side's is worked out from it.
export function itemList(items = [], mine = true) {
  return items.map((item) => item && { ...blank, mine, ...item });
}

// What the plugin reads of an item's form for its row (HudArt::ObjectArt and ArmorClassLabel): the stand-in
// guesses it from the fixture's name, card and slot, as the game would know it from the form.
const weaponArt = [
  [/great ?sword|claymore/i, 'greatsword'],
  [/battle ?axe/i, 'battleaxe'],
  [/war ?axe|\baxe\b/i, 'war-axe'],
  [/war ?hammer|maul/i, 'warhammer'],
  [/\bmace\b/i, 'mace'],
  [/dagger|knife|shiv/i, 'dagger'],
  [/crossbow/i, 'crossbow'],
  [/\bbow\b/i, 'bow'],
  [/staff/i, 'staff'],
];

const SOLID_FOOD_WORDS = /\b(bacon|batter|bisque|bowl|bread|cake|candy|cheese|chop|chowder|cookie|croissant|crostata|dumpling|fondue|glaze|ham|honeycomb|jam|jelly|jerky|loaf|marinade|meat|muffin|omelette|pasty|pie|pudding|roast|roll|salad|sandwich|sauce|sausage|soup|steak|stew|taffy|tart)\b/i;
const ALCOHOL_WORDS = /\b(absinthe|alcohol|ale|arkhi|beer|bloodwine|booze|bourbon|brandy|champagne|cider|flin|gin|greef|grog|jagga|kumis|kvass|lager|liqueur|liquor|matze|mazte|mead|moonshine|rotmeth|rum|sake|sangria|schnapps|scotch|shein|stout|sujamma|tequila|vodka|whiskey|whisky|wine|black-briar reserve)\b/i;
const DRINK_WORDS = /\b(beverage|chai|cocoa|coffee|drink|espresso|juice|kefir|latte|lemonade|matcha|milk|mocha|nectar|punch|tea|water|waterskin|hot chocolate)\b/i;

function consumableClassOf(item) {
  if (item.consumableClass) return item.consumableClass;
  const name = item.text ?? '';
  if (item.game?.poison || /poison/i.test(name)) return 'Poison';
  if (!(item.filter & 0x20)) return 'Potion';
  if (SOLID_FOOD_WORDS.test(name)) return 'Food';
  if (ALCOHOL_WORDS.test(name)) return 'Alcohol';
  if (DRINK_WORDS.test(name)) return 'Drink';
  return 'Food';
}

function formArt(item) {
  if (item.art) return item.art;
  const name = item.text ?? '';
  switch (item.type) {
    case Form.Weapon:
      return weaponArt.find(([test]) => test.test(name))?.[1] ?? (item.game?.hand === 'two' ? 'greatsword' : 'sword');
    case Form.Armor: {
      const slot = item.game?.slot ?? (/\bring\b/i.test(name) ? 'ring' : /amulet|necklace/i.test(name) ? 'amulet' : /circlet/i.test(name) ? 'circlet' : '');
      if (['shield', 'ring', 'amulet', 'circlet'].includes(slot)) return slot;
      return `armor-${armorClassOf(item).split(' ')[0].toLowerCase()}-${['body', 'head', 'hands', 'feet', 'shoulders'].includes(slot) ? slot : 'misc'}`;
    }
    case Form.Ammo:
      return 'arrow';
    case Form.Light:
      return 'torch';
    case Form.SoulGem:
      return 'soul-gem';
    case Form.Alchemy: {
      const kind = consumableClassOf(item);
      if (kind === 'Poison') return 'poison';
      if (kind === 'Alcohol' || kind === 'Drink') return 'drink';
      if (kind === 'Food') return 'food-meat';
      return 'potion-health';
    }
    case Form.Misc:
      return name === 'Gold' ? 'gold' : /lockpick/i.test(name) ? 'lockpick' : '';
    default:
      return '';
  }
}

// HudArt::Tint: the colour an item's name is drawn in. The stand-in knows an enchantment by the effects on a
// weapon's or armor's card, and a book that teaches by a spell tome's mark or a skill named on its card.
function formTint(item) {
  switch (item.type) {
    case Form.Weapon:
    case Form.Armor:
      return item.card?.effects?.trim() || item.game?.enchanted ? 'enchanted' : '';
    case Form.Alchemy:
      return item.filter & 0x20 ? '' : 'consumable';
    case Form.Scroll:
      return 'consumable';
    case Form.Book:
      return item.game?.tome || item.card?.description ? 'consumable' : '';
    default:
      return '';
  }
}

// Where a piece of armor is worn, from the fixture's slot or its name, as formArt reads it.
const slotOf = (item) => item.game?.slot ?? (/ring/i.test(item.text ?? '') ? 'ring' : /amulet|necklace/i.test(item.text ?? '') ? 'amulet' : /circlet/i.test(item.text ?? '') ? 'circlet' : 'body');

// ItemMenu::Compared (items/Equipped.h): what the player has equipped where `item` would go, as the page is sent
// it, or null. A weapon is weighed against the one in the right hand (else the left), armor against what is
// worn in its slot; nothing is weighed against itself.
export function compared(list, item, card) {
  if (!item || (item.mine !== false && item.equipState !== Equip.none)) return null;
  const mine = list.filter((one) => one && one.mine !== false && one !== item);
  let on = null;
  if (item.type === Form.Weapon) {
    const held = (states) => mine.find((one) => one.type === Form.Weapon && states.includes(one.equipState));
    on = held([Equip.right, Equip.both]) ?? held([Equip.left]);
  } else if (item.type === Form.Armor) {
    on = mine.find((one) => one.type === Form.Armor && one.equipState !== Equip.none && slotOf(one) === slotOf(item));
  }
  if (!on) return null;
  const art = formArt(on);
  const tint = formTint(on);
  return {
    text: on.text,
    type: on.type,
    value: on.value,
    weight: Math.fround(on.weight),
    stolen: !!(on.card && on.card.stolen),
    card: card(on),
    ...(art ? { art } : {}),
    ...(tint ? { tint } : {}),
  };
}

const armorClassOf = (item) => ({ 'Heavy Armor': 'Heavy armor', 'Light Armor': 'Light armor' })[item.card?.skillText] ?? 'Clothing';

// ItemMenu::ListRows: the items as the page is sent them. A weight is a float in the game, and reads as one.
export function listRows(list, { value = (item) => item.value, sides = false } = {}) {
  const rows = [];
  list.forEach((item, index) => {
    if (!item) return;
    const art = formArt(item);
    const tint = formTint(item);
    rows.push({
      ...(art ? { art } : {}),
      ...(tint ? { tint } : {}),
      ...(item.type === Form.Armor ? { armorClass: armorClassOf(item) } : {}),
      ...(item.type === Form.Alchemy ? { consumableClass: consumableClassOf(item) } : {}),
      ...(item.read ? { read: true } : {}),
      ...(item.enchantStatus ? { enchantStatus: item.enchantStatus } : {}),
      ...(item.teachesSkill ? { teachesSkill: item.teachesSkill } : {}),
      ...(item.skillArt ? { skillArt: item.skillArt } : {}),
      ...(item.quest ? { quest: true } : {}),
      count: item.count,
      enabled: item.enabled,
      equipState: item.equipState,
      favorite: item.favorite,
      filter: sides && !item.mine ? (item.filter << OTHER_SIDE) >>> 0 : item.filter,
      index,
      mine: item.mine,
      stolen: !!(item.card && item.card.stolen),
      text: item.text,
      type: item.type,
      value: value(item),
      weight: Math.fround(item.weight),
    });
  });
  return rows;
}

// What the game puts on the card of an item (ItemCard::SetItem, then every plain value of the card).
export function itemCard(item) {
  if (item.card === false) return {};
  return sorted({ name: item.text, value: item.value, weight: Math.fround(item.weight), ...item.card });
}

// Two items the game keeps as one stack.
const stackOf = (item) => `${item.type}|${item.text}|${item.value}|${item.weight}|${item.card && item.card.stolen ? 1 : 0}`;

// Takes count of an item out of the list. A stack with none left leaves the list, and every item after it
// moves up a place.
export function removeItems(list, item, count) {
  item.count -= count;
  if (item.count <= 0) list.splice(list.indexOf(item), 1);
  else if (item.count === 1 && item.equipState === Equip.both && item.game?.hand !== 'two') item.equipState = Equip.right;
}

// Adds count of an item to one side of the list: onto the stack of the same thing there, or as a new item,
// first in the list or last. Returns the item it is part of now.
export function addItems(list, item, count, mine, { changes = {}, first = false } = {}) {
  const added = { ...item, ...changes, count, mine, equipState: Equip.none, favorite: false, filter: (item.filter & ~FAVORITES) >>> 0 };
  const stack = list.find((other) => other && other.mine === mine && stackOf(other) === stackOf(added));
  if (stack) stack.count += count;
  else if (first) list.unshift(added);
  else list.push(added);
  return stack ?? added;
}

// An item that changes hands unlawfully is marked stolen on its card.
export const stolen = (item) => (item.card === false ? {} : { changes: { card: { ...item.card, stolen: true } } });

// Empties one of the player's hands (Equip.left or Equip.right) of whatever is held in it.
function emptyHand(list, hand) {
  for (const item of list) {
    if (!item || item.mine === false) continue;
    if (item.equipState === hand) item.equipState = Equip.none;
    else if (item.equipState === Equip.both) item.equipState = item.game?.hand === 'two' ? Equip.none : hand === Equip.left ? Equip.right : Equip.left;
    else if (hand === Equip.left && item.equipState === Equip.on && item.game?.slot === 'shield') item.equipState = Equip.none;
  }
}

// Puts something held in a hand, as the game does on ItemSelect: with hand below 0 the item's own way (out of
// use when it is in use, else the right hand), else into that hand, 0 the right and 1 the left, or out of it.
// pair: there is another of it for the other hand.
export function hold(list, item, hand, pair = item.count > 1) {
  if (hand < 0 && item.equipState !== Equip.none) {
    item.equipState = Equip.none;
  } else if (item.game?.hand === 'two') {
    emptyHand(list, Equip.left);
    emptyHand(list, Equip.right);
    item.equipState = Equip.both;
  } else {
    const want = hand === 1 ? Equip.left : Equip.right;
    const other = hand === 1 ? Equip.right : Equip.left;
    if (item.equipState === want) {
      item.equipState = Equip.none;
    } else if (item.equipState === Equip.both) {
      item.equipState = other;
    } else {
      const inOther = item.equipState === other;
      emptyHand(list, want);
      item.equipState = inOther && pair ? Equip.both : want;
    }
  }
}

// Something only one of which is in use at a time (ammunition, a power or shout): on, and the others off; or
// off when it was on.
export function only(list, item, alike) {
  const on = item.equipState === Equip.none;
  for (const other of list) {
    if (!other || other === item || other.mine === false) continue;
    if (alike(other) && other.equipState === Equip.on) other.equipState = Equip.none;
  }
  item.equipState = on ? Equip.on : Equip.none;
}

// What the game does when the player uses one of their own items (the inventory's ItemSelect, the container's
// EquipItem). True when the game lists its items again after it.
export function useItem(game, list, item, hand) {
  if (!item.enabled) {
    game.note(`the game does not let the player use "${item.text}"`);
    return false;
  }
  switch (item.type) {
    case Form.Weapon:
    case Form.Scroll:
      hold(list, item, hand);
      game.note(`sound: "${item.text}" is ${item.equipState ? 'drawn' : 'put away'}`);
      return true;

    case Form.Armor:
      if (item.equipState === Equip.none) {
        if (item.game?.slot === 'shield') emptyHand(list, Equip.left);
        only(list, item, (other) => other.type === Form.Armor && item.game?.slot && other.game?.slot === item.game.slot);
      } else {
        item.equipState = Equip.none;
      }
      game.note(`sound: "${item.text}" is ${item.equipState ? 'put on' : 'taken off'}`);
      return true;

    case Form.Ammo:
      only(list, item, (other) => other.type === Form.Ammo);
      return true;

    // A torch is held in the left hand.
    case Form.Light:
      if (item.equipState === Equip.none) {
        emptyHand(list, Equip.left);
        item.equipState = Equip.left;
      } else {
        item.equipState = Equip.none;
      }
      return true;

    case Form.Alchemy:
      if (item.game?.poison) {
        poison(game, list, item);
        return false;
      }
      game.note(`sound: "${item.text}" is drunk or eaten, and its effects begin`);
      removeItems(list, item, 1);
      return true;

    case Form.Ingredient:
      game.note(`sound: "${item.text}" is eaten, and its first effect is learned`);
      removeItems(list, item, 1);
      return true;

    case Form.Book:
      if (item.game?.tome) {
        game.note(`"${item.text}" is read and gone: the spell is learned`);
        removeItems(list, item, 1);
        return true;
      }
      game.note(`the game opens the Book Menu with "${item.text}" above the page, which steps aside until it closes`);
      return false;

    default:
      game.note(`"${item.text}" has no use: nothing happens`);
      return false;
  }
}

// The game asks before a poison goes on the weapon in hand, in a message box above the page.
function poison(game, list, item) {
  const weapon = list.find((other) => other?.mine && other.type === Form.Weapon && other.equipState >= Equip.left);
  if (!weapon) {
    game.note('notification: "You must have a weapon equipped to use a poison."');
    return;
  }
  const poisoned = weapon.card && weapon.card.poisoned;
  const question = poisoned
    ? `Your ${weapon.text} is already poisoned. Do you want to replace the poison with ${item.text}?`
    : `Do you want to poison your ${weapon.text} with ${item.text}?`;
  game.messageBox(question, ['Yes', 'No']).then((button) => {
    if (button < 0) return;
    if (button === 0) {
      removeItems(list, item, 1);
      if (weapon.card !== false) weapon.card = { ...weapon.card, poisoned: true };
      game.note(`sound: "${weapon.text}" is poisoned`);
    }
    game.reopen();
  });
}

// The item menu itself (ItemMenu): what the stage is given for the menu. `build(menu)` returns what the menu's
// own class has in the plugin:
//   id                     the view's name
//   page()                 ItemMenu::Page: what the page is told about the menu each time it comes up
//   closeKeys              the keys of the control that opens the menu and of the Tab menu, or [] for a menu
//                          the game opens another way
//   list                   the game's list of items
//   rows()                 ItemMenu::Rows
//   card(item)             ItemMenu::Card
//   model                  the game shows a 3D model of the selected item
//   also(update)           ItemMenu::Also: what goes to the page with the list besides the items
//   favorite(item)         ItemMenu::Favorite. True when the game lists its items again
//   use(item, hand)        ItemMenu::Use. True when the game lists its items again
//   other(name, numbers)   ItemMenu::Other: a message that is the menu's own, with the numbers after its name
//                          (none, or first the place of an item the list has). True when the game lists again
//   events                 the menu's game events
// and is given `menu.relist()`: the game has listed its items again (its movie's InvalidateListData).
export function itemMenu(game, build) {
  let opened = 0; // changes whenever the page comes up or the menu closes: what was asked before is dropped
  let zoomed = false;

  // Everything the plugin does for the page it does a moment later, on the game thread.
  const later = (work) => {
    const then = opened;
    setTimeout(() => then === opened && work(), 0);
  };

  const menu = {
    // The game's word that it has listed its items again reaches the page as the new list, a task later.
    relist: () => setTimeout(sendRows, 0),
  };
  const own = build(menu);
  const item = (index) => (index >= 0 ? own.list[index] : undefined) ?? null;

  function sendRows() {
    const update = { items: own.rows() };
    own.also?.(update);
    game.update(sorted(update));
  }

  // The page's selection: the game shows that item's 3D model, and the page gets its card.
  function select(index) {
    const selected = item(index);
    if (own.model && zoomed) {
      zoomed = false;
      game.update({ zoomed: false });
    }
    if (own.model) game.note(selected ? `the game shows the 3D model of "${selected.text}"` : 'the game shows no 3D model');
    if (selected) game.update({ card: own.card(selected), of: index, equipped: compared(own.list, selected, own.card) });
  }

  // ItemMenu::OnPage. The numbers after the message's name: two at most, and anything else ends it.
  function onMessage(message) {
    const bar = message.indexOf('|');
    const name = bar < 0 ? message : message.slice(0, bar);
    let rest = bar < 0 ? '' : message.slice(bar + 1);
    const numbers = [];
    while (rest !== '' && numbers.length < 2) {
      const next = rest.indexOf('|');
      const digits = (next < 0 ? rest : rest.slice(0, next)).match(/^-?\d+/)?.[0];
      const number = Number(digits);
      if (digits === undefined || number > 2147483647 || number < -2147483648) return;
      numbers.push(number);
      rest = next < 0 ? '' : rest.slice(next + 1);
    }
    const count = numbers.length;
    const first = count ? item(numbers[0]) : null;

    let relisted = false;
    if (name === 'items') sendRows();
    else if (name === 'previewRotate' && count === 2) {
      if (own.model) game.note(`3D preview rotated by (${numbers[0]}, ${numbers[1]})`);
    } else if (name === 'previewZoom') {
      if (own.model) {
        zoomed = count >= 1 ? numbers[0] !== 0 : !zoomed;
        game.update({ zoomed });
      }
    } else if (name === 'select' && count === 1) select(numbers[0]);
    else if (count === 0) relisted = own.other?.(name, []);
    else if (numbers[0] < 0) return;
    else if (name === 'use' && count === 2) relisted = first && own.use(first, numbers[1]);
    else if (name === 'favorite' && count === 1) relisted = first && own.favorite(first);
    else if (first) relisted = own.other?.(name, numbers);
    if (relisted) menu.relist();
  }

  return {
    // ItemMenu::State.
    state() {
      opened += 1;
      zoomed = false;
      return sorted({ ...own.page(), menu: own.id, model: !!own.model, closeKeys: own.closeKeys });
    },
    onPage: (message) => later(() => onMessage(message)),
    closed() {
      opened += 1;
      zoomed = false;
    },
    events: own.events,
  };
}

// The game events every item menu has: the game lists its items again because something was added or taken
// away outside the page, or for no reason the page can see, and the game closes the menu itself.
//   arriving   the items that are added, one for each time, round and round
//   mine       the side they are added to and taken from
export function listEvents(game, menu, list, { arriving, mine, added, removed, closes }) {
  let next = 0;
  return [
    {
      id: 'itemAdded',
      label: added,
      run() {
        const item = arriving[next++ % arriving.length];
        addItems(list, { ...blank, ...item }, item.count ?? 1, mine, { first: true });
        menu.relist();
      },
    },
    {
      id: 'itemRemoved',
      label: removed,
      run() {
        const item = list.find((other) => other && other.mine === mine && other.equipState === Equip.none);
        if (item) removeItems(list, item, item.count);
        menu.relist();
      },
    },
    { id: 'relisted', label: 'The game lists its items again, nothing changed', run: () => menu.relist() },
    {
      id: 'attachLore',
      label: 'Attach LoreBox prose to items in the list',
      run() {
        for (const item of list) {
          if (item && item.card !== false) {
            item.card = {
              ...(item.card ?? {}),
              lore: "Forged from Lorkhan's crystallized blood.\nMyths claim Daedric should always be worked on at night.",
            };
          }
        }
        menu.relist();
      },
    },
    { id: 'closes', label: closes, run: () => game.close() },
  ];
}

// Something whose state of use changes outside the page (a hotkey, a script): the first in use is no longer,
// or with nothing in use the first that can be is.
export function equipEvent(menu, list, canBe) {
  return {
    id: 'equipChanged',
    label: 'What is equipped changes outside the page',
    run() {
      const used = list.find((item) => item && item.mine !== false && item.equipState !== Equip.none);
      const free = list.find((item) => item && item.mine !== false && canBe(item));
      if (used) used.equipState = Equip.none;
      else if (free) free.equipState = Equip.on;
      menu.relist();
    },
  };
}
