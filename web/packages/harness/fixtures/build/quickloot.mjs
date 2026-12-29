// Writes ../quickloot.json, the scenarios of the quick loot panel: node fixtures/build/quickloot.mjs
//
// Invented, not captured from the game. "typical" is the Thief Cache of Heath's two screenshots of QuickLoot IE
// (2026-11-27). What each field is for is said at the top of src/menus/quickloot.js.
// The same file every run: nothing random, no dates.
import { writeFileSync } from 'node:fs';

const file = new URL('../quickloot.json', import.meta.url);

// RE::FormType numbers, as docs/contracts/items-shared.md uses them.
const T = { armor: 26, book: 27, ingredient: 30, misc: 32, weapon: 41, ammo: 42, key: 45, potion: 46, soulGem: 52 };

let next = 0;
const item = (text, count, type, value, weight, extra = {}) => ({
  index: next++,
  text,
  count,
  type,
  value,
  weight,
  stolen: false,
  enchanted: 0,
  book: '',
  quest: false,
  gold: false,
  ...extra,
});
const list = (...items) => {
  next = 0;
  return items.map((make) => make());
};

const thiefCache = () =>
  list(
    () => item('Iron Arrow', 10, T.ammo, 1, 0, { art: 'arrow' }),
    () => item('Septim', 7, T.misc, 1, 0, { art: 'gold', gold: true }),
    () => item('Lockpick', 2, T.misc, 2, 0, { art: 'lockpick' }),
    () => item('Dragonbone Arrow', 11, T.ammo, 11, 0, { art: 'arrow' }),
    () => item('Dragonbone Dagger of Stasis', 1, T.weapon, 1507, 5.5, { art: 'dagger', enchanted: 2 }),
    () => item('Flawless Garnet', 1, T.misc, 150, 0.1, { art: 'gem' }),
    () => item('Aquamarine', 1, T.misc, 200, 0.1, { art: 'gem' }),
  );

const bandit = () =>
  list(
    () => item('Iron Sword', 1, T.weapon, 25, 9, { art: 'sword' }),
    () => item('Fur Armor', 1, T.armor, 20, 6, { art: 'armor-light-body' }),
    () => item('Hide Boots', 1, T.armor, 10, 1, { art: 'armor-light-feet' }),
    () => item('Gold', 34, T.misc, 1, 0, { art: 'gold', gold: true }),
    () => item('Minor Healing Potion', 2, T.potion, 18, 0.5, { art: 'potion-health' }),
    () => item('Note to Bandit Chief', 1, T.book, 0, 0, { art: 'note', book: 'unread', quest: true }),
    () => item('Petty Soul Gem', 1, T.soulGem, 20, 0.1, { art: 'soul-gem' }),
  );

// A bandit's gear weighed against what the player has on (docs/contracts/quickloot.md, stat and vs): a better
// war axe, better but heavier armor, worse boots, enchanted gauntlets for hands that wear nothing.
const vs = (text, art, stat, weight, value, more = {}) => ({ text, art, ...more, stat, weight, value });
const banditChief = () =>
  list(
    () => item('Steel War Axe', 1, T.weapon, 55, 11, { art: 'war-axe', stat: 13, vs: vs('Iron Sword', 'sword', 8, 9, 25) }),
    () => item('Steel Armor', 1, T.armor, 275, 35, { art: 'armor-heavy-body', stat: 31, vs: vs('Fur Armor', 'armor-light-body', 23, 6, 20) }),
    () => item('Hide Boots', 1, T.armor, 10, 1, { art: 'armor-light-feet', stat: 5, vs: vs('Leather Boots', 'armor-light-feet', 8, 2, 25) }),
    () => item('Elven Gauntlets of Archery', 1, T.armor, 318, 1, { art: 'armor-light-hands', enchanted: 1, tint: 'enchanted', stat: 9 }),
    () => item('Gold', 61, T.misc, 1, 0, { art: 'gold', gold: true }),
    () => item('Potion of Healing', 1, T.potion, 36, 0.5, { art: 'potion-health', tint: 'consumable' }),
  );

const merchantChest = () =>
  list(
    () => item('Steel Plate Armor', 1, T.armor, 625, 38, { art: 'armor-heavy-body' }),
    () => item('Glass Dagger of Burning', 1, T.weapon, 380, 4.5, { art: 'dagger', enchanted: 1 }),
    () => item('Gold', 420, T.misc, 1, 0, { art: 'gold', gold: true }),
    () => item('The Lusty Argonian Maid, v1', 1, T.book, 25, 1, { book: 'read' }),
    () => item('Silver Ring', 1, T.armor, 30, 0.25, { art: 'ring' }),
  );

// 200 items, the unkind case: names up to 80 characters, counts to 9999, items with no art and no weight.
function stress() {
  next = 0;
  const words = ['Ancient', 'Nordic', 'Dwarven', 'Ebony', 'Daedric', 'Glass', 'Elven', 'Orcish', 'Steel', 'Iron'];
  const kinds = [
    ['Sword', T.weapon, 'sword', 14],
    ['War Axe', T.weapon, 'war-axe', 16],
    ['Bow', T.weapon, 'bow', 12],
    ['Helmet', T.armor, 'armor-heavy-head', 7],
    ['Ingot', T.misc, 'ingot', 1],
    ['Mora Tapinella', T.ingredient, undefined, 0.25],
    ['Arrow', T.ammo, 'arrow', 0],
    ['Key to the Long-Forgotten Vault', T.key, undefined, 0],
  ];
  const out = [];
  for (let n = 0; n < 200; n++) {
    const [kind, type, art, weight] = kinds[n % kinds.length];
    const long = n % 23 === 0;
    const text = long
      ? `${words[n % words.length]} ${kind} of the Long Night and the Thousand Burning Stars of Sovngarde Beyond`.slice(0, 80)
      : `${words[n % words.length]} ${kind}`;
    const extra = { enchanted: n % 7 === 0 ? 2 : n % 11 === 0 ? 1 : 0, stolen: n % 13 === 0 };
    if (art && n % 17 !== 0) extra.art = art;
    // The long names are the most valuable, so the default order puts them on screen.
    const made = item(text, n % 9 === 0 ? 9999 : (n % 5) + 1, type, long ? 9000 + n : 3 + ((n * 37) % 4000), weight, extra);
    if (n % 19 === 0) delete made.weight;
    out.push(made);
  }
  return out;
}

const target = (name, kind, items, more = {}) => ({ name, kind, locked: false, owned: false, items, ...more });
const scenario = (label, data, more = {}) => ({ label, data: { carry: { now: 132, most: 1387 }, activate: ['KeyE'], ...data }, ...more });

const fixture = {
  menu: 'quickloot',
  invented: true,
  note: 'Invented data, not captured from the game. "typical" is the Thief Cache of Heath\'s screenshots of QuickLoot IE. Replace with a capture in phase 2. Written by fixtures/build/quickloot.mjs.',
  scenarios: {
    typical: scenario('The Thief Cache by the crosshair', { target: target('Thief Cache', 'container', thiefCache()) }),
    body: scenario('A dead bandit', { target: target('Bandit', 'person', bandit()) }),
    compare: scenario('A dead bandit chief: each piece of gear weighed against what the player has on', {
      target: target('Bandit Chief', 'person', banditChief()),
    }),
    steal: scenario("Belethor's chest: taking is stealing", { target: target('Chest', 'container', merchantChest(), { owned: true }) }),
    empty: scenario('An empty barrel, with "show when empty" on', {
      target: target('Barrel', 'container', []),
      settings: { whenEmpty: true },
    }),
    emptyHidden: scenario('An empty barrel, with "show when empty" off: no panel', { target: target('Barrel', 'container', []) }),
    stress: scenario('200 items, long names, no icons, no weights', { target: target('Ancient Nordic Burial Urn of the Forgotten Jarls', 'container', stress()) }),
    combat: scenario('In combat with "show in combat" off: no panel', {
      target: target('Thief Cache', 'container', thiefCache()),
      player: { combat: true },
      settings: { inCombat: false },
    }),
    locked: scenario('A locked chest: no panel until it is unlocked', { target: target('Strongbox', 'container', merchantChest(), { locked: true }) }),
    dragon: scenario('A dead dragon with "dragons" off: no panel', {
      target: target('Dragon', 'dragon', list(() => item('Dragon Bone', 2, T.misc, 500, 15, { art: 'dragon-bone' }), () => item('Dragon Scales', 1, T.misc, 250, 10))),
      settings: { dragons: false },
    }),
    pad: scenario('The Thief Cache with a pad in use', { target: target('Thief Cache', 'container', thiefCache()), player: { pad: true } }),
    disabled: scenario('Quick loot switched off: no panel', { target: target('Thief Cache', 'container', thiefCache()), settings: { enabled: false } }),
    fewRows: scenario('Two items, with at least four rows', {
      target: target('Satchel', 'container', list(() => item('Lockpick', 3, T.misc, 2, 0, { art: 'lockpick' }), () => item('Garlic', 2, T.ingredient, 1, 0.1))),
      settings: { minRows: 4 },
    }),
    topRight: scenario('Anchored at the top right, no offset', { target: target('Thief Cache', 'container', thiefCache()), settings: { anchor: 'topRight', offsetX: 0, offsetY: 0 } }),
    columnsVw: scenario('Value and weight only', { target: target('Thief Cache', 'container', thiefCache()), settings: { columns: 'vw' } }),
    sortRatio: scenario('Sorted by value per weight', { target: target('Thief Cache', 'container', thiefCache()), settings: { sort: 'ratio' } }),
    keepEmpty: scenario('The Thief Cache with "show when empty" on', { target: target('Thief Cache', 'container', thiefCache()), settings: { whenEmpty: true } }),
    columnsNone: scenario('No number columns', { target: target('Thief Cache', 'container', thiefCache()), settings: { columns: 'none' } }),
  },
};

writeFileSync(file, `${JSON.stringify(fixture, null, 2)}\n`);
