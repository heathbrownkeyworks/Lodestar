// Writes ../favorites.json, the Favorites menu's scenarios: node fixtures/build/favorites.mjs
// Invented data, with the game's own names where it has them. The same file every run: nothing random, no
// dates. What each field is for is said at the top of src/menus/favorites.js.
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

// What a group knows a favorite by: here its name, run together.
const idOf = (text) => text.replace(/[^A-Za-z0-9]+(.)?/g, (all, next) => (next ?? '').toUpperCase()).replace(/^./, (first) => first.toLowerCase());
const favorite = (form) => (text, more = {}) => ({ id: idOf(text), text, form, ...more });
const weapon = favorite('Weapon');
const armor = favorite('Armor');
const potion = favorite('AlchemyItem');
const spell = favorite('Spell');
const shout = favorite('Shout');

// The keys as the plugin reads them from the game's controls: Q opens and closes the menu, 1 to 8 are the hotkeys.
const state = { closeKeys: ['KeyQ'], hotkeys: [1, 2, 3, 4, 5, 6, 7, 8].map((digit) => [`Digit${digit}`]) };

const group = (items, more = {}) => ({ items: items.map(idOf), ...more });

// A sword-and-shield Nord with a bow and a few spells, as the game lists the favorites: by name.
const typical = {
  label: 'Mid-game: sword and shield, a bow, a few spells and potions, three groups',
  data: {
    state,
    favorites: [
      armor('Banded Iron Shield', { shield: true, slots: ['shield'], where: 'worn' }),
      spell('Battle Cry', { slot: 'voice' }),
      spell('Candlelight'),
      spell('Conjure Familiar'),
      weapon('Dwarven War Axe'),
      weapon('Elven Dagger'),
      spell('Flames'),
      spell('Healing', { hotkey: 3 }),
      weapon('Hunting Bow', { hands: 2, hotkey: 1 }),
      spell('Oakflesh'),
      potion('Potion of Cure Disease', { count: 1 }),
      potion('Potion of Healing', { count: 2 }),
      potion('Potion of Minor Healing', { count: 6, hotkey: 2 }),
      potion('Potion of Minor Magicka', { count: 4 }),
      potion('Potion of Minor Stamina', { count: 3 }),
      favorite('Scroll')('Scroll of Fireball', { count: 2 }),
      weapon('Staff of Flames'),
      armor('Steel Armor', { slots: ['body'], where: 'worn' }),
      favorite('Ammo')('Steel Arrow', { count: 87, where: 'worn' }),
      armor('Steel Cuffed Boots', { slots: ['feet'] }),
      armor('Steel Helmet', { slots: ['head', 'hair'], where: 'worn' }),
      weapon('Steel Sword', { where: 'right', hotkey: 0 }),
      favorite('Light')('Torch', { count: 3 }),
      shout('Unrelenting Force', { where: 'voice' }),
      potion('Venison Stew', { count: 2 }),
      potion('Weak Poison', { count: 2, poison: true }),
      shout('Whirlwind Sprint'),
    ],
    groups: [
      group(['Steel Sword', 'Banded Iron Shield', 'Steel Armor', 'Steel Helmet', 'Unrelenting Force'], { unequipHands: true, mainHand: idOf('Steel Sword'), offHand: idOf('Banded Iron Shield') }),
      group(['Hunting Bow', 'Steel Arrow', 'Whirlwind Sprint'], { unequipHands: true }),
      group(['Flames', 'Healing', 'Battle Cry', 'Potion of Minor Magicka'], { unequipHands: true, offHand: idOf('Flames') }),
    ],
  },
};

// The same pack, from a plugin that also says what each favorite is.
const told = {
  label: 'The same, with the form type of each favorite, which the page would like and the plugin does not send today',
  data: { ...typical.data, wanted: true },
};

const empty = {
  label: 'No favorites, no groups, and the game gave no keys',
  data: { state: {}, favorites: [] },
};

// The stress scenario: a heavily modded game.

const kinds = [
  (text, i) => weapon(text, i % 4 === 0 ? { hands: 2 } : {}),
  (text, i) => armor(text, { slots: [['body'], ['head', 'hair'], ['feet'], ['hands'], ['ring'], ['amulet']][i % 6] }),
  (text) => favorite('Ammo')(text, { count: 250 }),
  (text) => favorite('Light')(text),
  (text, i) => potion(text, { count: [1, 2, 13, 99, 0, 4294967295][i % 6], ...(i % 5 === 0 ? { poison: true } : {}) }),
  (text, i) => favorite('Ingredient')(text, { count: 1 + (i % 40) }),
  (text, i) => spell(text, i % 9 === 0 ? { hands: 2 } : i % 7 === 0 ? { slot: 'voice' } : {}),
  (text, i) => favorite('Scroll')(text, { count: 1 + (i % 3) }),
  (text) => shout(text),
  (text) => favorite('Misc')(text),
];
const what = ['Greatsword', 'Cuirass', 'Arrow', 'Lantern', 'Philter', 'Root', 'Ward', 'Scroll', 'Shout', 'Soul Gem'];
const whose = [
  'Ancient Nord', 'Blades', 'Chillrend', 'Dawnguard', 'Ebony', 'Falmer', 'Glass', 'Hjaalmarch', 'Imperial', 'Jagged', 'Kynesgrove', 'Linwe', 'Miraak',
  'Nightingale', 'Orcish', 'Psijic', 'Quicksilver', 'Riften', 'Stalhrim', 'Thalmor', 'Ulfric', 'Volkihar',
];

const many = [];
for (const [w, owner] of whose.entries()) {
  for (const [k, thing] of what.entries()) {
    const i = w * what.length + k;
    let text = `${owner} ${thing}`;
    if (i % 13 === 6) text = `[Legacy of the Dragonborn] ${text}`;
    if (i % 31 === 9) text += ' of the Eternal Champion Who Closed the Jaws of Oblivion and Was Never Seen in Tamriel Again (Legendary)';
    many.push({ ...kinds[k](text, i), id: `f${i}` });
  }
}
// Names a page must not trip on, among the rest.
const unkind = [
  "<font color='#ff0000'>Crimson</font> Nirnroot &amp; a <b>bold</b> word",
  '$FAV_ITEM_0451',
  'Кровь Дракона 龍の血 «Sang de dragon» – Ætherium',
  'Dragonplate'.repeat(16),
  '  spaces before and after  ',
  '',
];
for (const [k, text] of unkind.entries()) many[k * 37 + 5].text = text;

// In use, and on the eight hotkeys.
for (const [index, where] of [[0, 'both'], [1, 'worn'], [2, 'worn'], [8, 'voice'], [11, 'worn'], [21, 'worn'], [31, 'worn']]) many[index].where = where;
for (let key = 0; key < 8; key++) many[key * 27 + 3].hotkey = key;

// Every group full: thirty-two of them, a run of the list each. Group 3 also holds two that are favorites no
// more, as a group does until it is next used.
const full = [0, 1, 2, 3, 4, 5, 6, 7].map((g) => {
  const items = Array.from({ length: 32 }, (_, k) => many[(g * 27 + k) % many.length].id);
  if (g === 2) items.splice(30, 2, 'soldLastWeek', 'droppedInADungeon');
  const hands = items.map((id) => many.find((one) => one.id === id)).filter((one) => one?.form === 'Weapon' && one.hands !== 2);
  return { items, unequipArmor: g % 2 === 0, unequipHands: g % 3 === 0, mainHand: hands[0]?.id ?? '', offHand: hands[1]?.id ?? '' };
});

const stress = {
  label: `A modded game: ${many.length} favorites, every group full, long and odd names, zero and huge counts, and a game slow to act`,
  data: { state: { closeKeys: ['KeyQ', 'F13'], hotkeys: state.hotkeys }, favorites: many, groups: full, delay: 150 },
};

const fixture = {
  menu: 'favorites',
  invented: true,
  note: 'Invented data, not captured from the game: written by fixtures/build/favorites.mjs, which is where to change it. Replace with a capture in phase 2.',
  scenarios: { typical, told, empty, stress },
};

// One line for each row of data, so the file can be read and compared.
function format(value, depth = 0) {
  if (depth >= 5 || value === null || typeof value !== 'object') return JSON.stringify(value);
  const list = Array.isArray(value);
  const parts = list ? value.map((one) => format(one, depth + 1)) : Object.entries(value).map(([key, one]) => `${JSON.stringify(key)}: ${format(one, depth + 1)}`);
  if (!parts.length) return list ? '[]' : '{}';
  const pad = '  '.repeat(depth);
  return `${list ? '[' : '{'}\n${parts.map((part) => `${pad}  ${part}`).join(',\n')}\n${pad}${list ? ']' : '}'}`;
}

writeFileSync(fileURLToPath(new URL('../favorites.json', import.meta.url)), `${format(fixture)}\n`);
