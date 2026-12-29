// Writes the fixtures of the five item menus: ../inventory.json, magic.json, container.json, barter.json and
// gift.json. All of it is invented, not captured from the game.
// Run from web/packages/harness: node fixtures/build/items.mjs
// The same files every run: what varies in the large scenarios comes from a seeded generator.
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

// The game's form types (RE::FormType).
const T = { effect: 18, spell: 22, scroll: 23, armor: 26, book: 27, ingredient: 30, light: 31, misc: 32, weapon: 41, ammo: 42, key: 45, alchemy: 46, soulGem: 52, shout: 119 };

// The filter flags of the inventory's categories, and of the magic menu's.
const F = { favorites: 0x1, weapons: 0x2, armor: 0x4, potions: 0x8, scrolls: 0x10, food: 0x20, ingredients: 0x40, books: 0x80, keys: 0x100, misc: 0x200 };
const M = { favorites: 0x1, alteration: 0x2, illusion: 0x4, destruction: 0x8, conjuration: 0x10, restoration: 0x20, shouts: 0x40, powers: 0x80, effects: 0x100 };

// The kinds of card the game's movie draws ("type" on a card).
const C = { armor: 1, weapon: 2, misc: 3, book: 4, food: 5, potion: 6, spell: 7, ingredient: 8, key: 9, shout: 10, effect: 11, soulGem: 12, power: 13 };

// A number in an effect's text, in the game's markup.
const n = (value) => `<font face='$EverywhereBoldFont' size='20' color='#FFFFFF'>${value}</font>`;

// ---- One item, as ../../src/menus/shared/items.js reads it ----

function make(text, type, filter, value, weight, card, more = {}) {
  const { card: extra, game, ...rest } = more;
  const item = { text, type, filter: rest.favorite ? filter | F.favorites : filter, value, weight, ...rest };
  item.card = extra === false ? false : { ...card, ...extra };
  if (game) item.game = game;
  return item;
}

const weapon = (text, damage, weight, value, more) => make(text, T.weapon, F.weapons, value, weight, { type: C.weapon, damage, effects: '' }, more);
const ammo = (text, damage, value, count, more) => make(text, T.ammo, F.weapons, value, 0, { type: C.weapon, damage, effects: '' }, { count, ...more });
const armor = (text, rating, weight, value, slot, more = {}) =>
  make(text, T.armor, F.armor, value, weight, { type: C.armor, armor: rating, effects: '' }, { ...more, game: { slot, ...more.game } });
const potion = (text, value, effects, count = 1, more) => make(text, T.alchemy, F.potions, value, 0.5, { type: C.potion, effects }, { count, ...more });
const food = (text, value, weight, effects, count = 1, more) => make(text, T.alchemy, F.food, value, weight, { type: C.food, effects }, { count, ...more });
const scroll = (text, value, effects, count = 1, more) => make(text, T.scroll, F.scrolls, value, 0.5, { type: C.spell, effects }, { count, ...more });
const ingredient = (text, value, weight, effects, count = 1, more) =>
  make(text, T.ingredient, F.ingredients, value, weight, { type: C.ingredient, itemEffect0: effects[0] ?? '', itemEffect1: effects[1] ?? '', itemEffect2: effects[2] ?? '', itemEffect3: effects[3] ?? '' }, { count, ...more });
const book = (text, value, more) => make(text, T.book, F.books, value, 1, { type: C.book }, more);
const key = (text, more) => make(text, T.key, F.keys, 0, 0, { type: C.key }, more);
const misc = (text, value, weight, count = 1, more) => make(text, T.misc, F.misc, value, weight, { type: C.misc }, { count, ...more });
const soulGem = (text, value, weight, soulLVL, count = 1, more) => make(text, T.soulGem, F.misc, value, weight, { type: C.soulGem, soulLVL }, { count, ...more });
const torch = (count) => make('Torch', T.light, F.misc, 2, 0.5, { type: C.misc }, { count });

const mine = (items) => items.map((item) => item && { ...item, mine: true });
const heavy = { card: { skillText: 'Heavy Armor' } };
const light = { card: { skillText: 'Light Armor' } };

// ---- A believable mid-game character: a Nord spellsword around level 27 ----

const carried = () => [
  weapon('Skyforge Steel Sword', 11, 12, 70, { equipState: 3, favorite: true }),
  weapon('Dawnbreaker', 12, 10, 740, {
    favorite: true,
    card: { effects: `Burns for ${n(10)} points, and when killing undead, a chance to cause a fiery explosion that turns or destroys nearby undead.`, charge: 2100, usedCharge: 1480 },
  }),
  weapon('Glass Bow', 15, 14, 820, { favorite: true, game: { hand: 'two' } }),
  weapon('Steel Greatsword', 17, 17, 90, { game: { hand: 'two' } }),
  weapon('Dwarven Dagger', 7, 3.5, 55, { count: 2 }),
  weapon('Staff of Fireballs', 8, 8, 1309, {
    card: { effects: `A fiery explosion for ${n(40)} points of damage in a ${n(15)} foot radius. Targets on fire take extra damage.`, charge: 500, usedCharge: 500 },
  }),
  ammo('Steel Arrow', 10, 2, 62, { equipState: 1 }),
  ammo('Dwarven Arrow', 14, 4, 17),
  ammo('Iron Arrow', 8, 1, 9),
  armor('Steel Plate Armor', 40, 38, 625, 'body', { equipState: 1, ...heavy }),
  armor('Steel Plate Helmet', 19, 6, 300, 'head', { equipState: 1, ...heavy }),
  armor('Steel Plate Gauntlets', 14, 6, 125, 'hands', { equipState: 1, ...heavy }),
  armor('Steel Plate Boots', 14, 9, 125, 'feet', { equipState: 1, ...heavy }),
  armor('Dwarven Shield', 26, 12, 225, 'shield', heavy),
  armor('Elven Armor', 29, 4, 225, 'body', light),
  armor('Amulet of Talos', 0, 1, 25, 'amulet', { equipState: 1, card: { effects: `Time between shouts is reduced ${n(20)}%.` } }),
  armor('Ring of Minor Health', 0, 0.25, 152, 'ring', { equipState: 1, card: { effects: `Increases your Health by ${n(20)} points.` } }),
  armor('Novice Robes of Destruction', 0, 1, 149, 'body', { card: { effects: `Destruction spells cost ${n(12)}% less to cast. Magicka regenerates ${n(50)}% faster.` } }),
  armor('Fine Clothes', 0, 1, 50, 'body'),
  potion('Potion of Minor Healing', 17, `Restore ${n(25)} points of Health.`, 4, { favorite: true }),
  potion('Potion of Healing', 36, `Restore ${n(50)} points of Health.`, 2),
  potion('Potion of Minor Magicka', 20, `Restore ${n(25)} points of Magicka.`, 3),
  potion('Potion of Enhanced Stamina', 44, `Stamina is increased by ${n(40)} points for ${n(60)} seconds.`),
  potion('Potion of Resist Fire', 86, `Resist ${n(30)}% of fire damage for ${n(60)} seconds.`, 2),
  potion('Frostbite Venom', 21, `Burns the target ${n(5)} points for ${n(4)} seconds.`, 3, { game: { poison: true } }),
  potion('Skooma', 25, `Restore ${n(25)} points of Stamina.`),
  scroll('Scroll of Fireball', 100, `A fiery explosion for ${n(40)} points of damage in a ${n(15)} foot radius.`, 2),
  scroll('Scroll of Conjure Flame Atronach', 100, `Summons a Flame Atronach for ${n(60)} seconds wherever the caster is pointing.`),
  food('Sweet Roll', 2, 0.1, `Restore ${n(5)} points of Health.`, 3),
  food('Apple Pie', 5, 0.5, `Restore ${n(10)} points of Health.`),
  food('Bread', 2, 0.2, `Restore ${n(2)} points of Health.`, 2),
  food('Eidar Cheese Wedge', 2, 0.25, `Restore ${n(1)} points of Health.`, 3),
  food('Venison Chop', 5, 2, `Restore ${n(5)} points of Health.`, 4),
  food('Salmon Steak', 4, 0.1, `Restore ${n(5)} points of Health.`, 2),
  food('Nord Mead', 5, 0.5, `Restore ${n(15)} points of Stamina.`, 6),
  food('Cabbage', 2, 0.25, `Restore ${n(1)} points of Health.`, 2),
  ingredient('Blue Mountain Flower', 2, 0.1, ['Restore Health', 'Fortify Conjuration', '', ''], 11),
  ingredient('Deathbell', 4, 0.1, ['Damage Health', '', '', ''], 4),
  ingredient('Salt Pile', 2, 0.2, ['Weakness to Magic', 'Fortify Restoration', '', ''], 7),
  ingredient("Giant's Toe", 20, 1, ['Damage Stamina', 'Fortify Health', '', '']),
  ingredient('Void Salts', 125, 0.2, ['', '', '', ''], 2),
  ingredient('Troll Fat', 15, 1, ['Resist Poison', '', '', ''], 2),
  ingredient('Wheat', 5, 0.1, ['Restore Health', 'Fortify Health', '', ''], 9),
  ingredient('Bear Claws', 2, 0.1, ['Restore Stamina', '', '', ''], 3),
  ingredient('Luna Moth Wing', 5, 0.1, ['Damage Magicka', '', '', ''], 5),
  book('The Book of the Dragonborn', 12),
  book('The Lusty Argonian Maid, v1', 15),
  book('Biography of Barenziah, v1', 20),
  book('Mystery of Talara, v 3', 50, { card: { description: 'Destruction' } }),
  book('Spell Tome: Ice Spike', 96, { game: { tome: true }, card: { description: `A spike of ice that does ${n(25)} points of frost damage to Health and Stamina.` } }),
  make('Letter from a Friend', T.book, F.books, 0, 0, { type: C.book }),
  key('Breezehome Key'),
  key('Riverwood Trader Key'),
  misc('Gold', 1, 0, 1847),
  misc('Lockpick', 2, 0, 23),
  misc('Dragon Bone', 500, 15, 3),
  misc('Dragon Scales', 250, 10, 4),
  misc('Iron Ingot', 7, 1, 6),
  misc('Leather Strips', 3, 0.1, 12),
  misc('Garnet', 100, 0.1),
  misc('Flawless Ruby', 350, 0.1),
  misc('Troll Skull', 50, 2.5),
  misc('Roll of Paper', 2, 0.1, 4),
  misc('Linen Wrap', 2, 0.3, 3),
  misc('Dragonstone', 0, 25, 1, { game: { quest: true } }),
  misc('Golden Claw', 100, 0.5, 1, { game: { quest: true } }),
  misc('Unusual Gem', 200, 0.5, 1, { game: { quest: true } }),
  soulGem('Petty Soul Gem', 10, 0.1, 0, 2),
  soulGem('Grand Soul Gem (Grand)', 500, 0.5, 5),
  soulGem('Black Soul Gem', 750, 1, 0),
  torch(3),
];

// What a merchant lists of it: no gold, no keys, nothing a quest needs.
const forSale = (items) => items.filter((item) => item.text !== 'Gold' && item.type !== T.key && !item.game?.quest);

// ---- The large scenarios ----

// A seeded generator (mulberry32): the same numbers every run.
function seeded(seed) {
  let a = seed;
  return () => {
    a = (a + 0x6d2b79f5) | 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

const materials = ['Iron', 'Steel', 'Orcish', 'Dwarven', 'Elven', 'Nordic Carved', 'Glass', 'Ebony', 'Stalhrim', 'Daedric', 'Dragonbone', 'Skyforge Steel', 'Ancient Nord', 'Imperial', 'Falmer', 'Forsworn', 'Silver', 'Chitin', 'Bonemold'];
const weapons = [['Dagger', 4, 2.5], ['Sword', 7, 9], ['War Axe', 8, 11], ['Mace', 9, 13], ['Greatsword', 15, 16, 'two'], ['Battleaxe', 16, 20, 'two'], ['Warhammer', 18, 24, 'two'], ['Bow', 6, 5, 'two'], ['Crossbow', 19, 14, 'two']];
const strikes = ['', '', ' of Embers', ' of Frost', ' of Sparks', ' of Soul Snares', ' of Fear', ' of Banishing', ' of the Vampire', ' of Malediction', ' of Thunderbolts', ' of the Inferno', ' of Winter', ' of Devouring', ' of Animus'];
const pieces = [['Armor', 20, 30, 'body'], ['Helmet', 12, 5, 'head'], ['Gauntlets', 10, 4, 'hands'], ['Boots', 10, 6, 'feet'], ['Shield', 17, 10, 'shield']];
const wards = ['', '', ' of Major Health', ' of Eminent Destruction', ' of the Major Knight', ' of Peerless Archery', ' of Waterbreathing', ' of Resist Fire', ' of Extreme Smithing', ' of the Noble Squire', ' of Dwindling Frost', ' of Major Wielding'];
const tags = ['', '', '', '', '[Armor] ', '[W] ', '[BDOR] ', '[Kirax] ', '[DX] ', '(3BA) ', '{HDT-SMP} ', 'CBBE ', 'zzz_', '_TEST_', '*NEW* '];
const tails = ['', '', '', '', ' (Fine)', ' (Superior)', ' (Exquisite)', ' (Epic)', ' (Legendary)', ' [Reforged]', ' - HDT-SMP 3BA', ' v2.1', ' (Replica)', ' - Black and Gold Recolour'];
const brews = ['Potion', 'Draught', 'Philter', 'Elixir', 'Solution'];
const cures = ['Healing', 'Magicka', 'Stamina', 'Resist Fire', 'Resist Frost', 'Resist Shock', 'Fortify Smithing', 'Fortify Enchanting', 'Waterbreathing', 'the Berserker', 'Invisibility', 'Light Feet', 'the Defender', 'Glibness', 'Haggling', 'True Shot', 'Regeneration', 'Lasting Potency'];
const venoms = ['Weak Poison', 'Frostbite Venom', 'Lingering Poison', 'Paralysis Poison', 'Poison of Fear', 'Poison of Frenzy', 'Deadly Aversion to Fire', 'Malign Stamina Poison'];
const plants = ['Blue Mountain Flower', 'Deathbell', 'Salt Pile', "Giant's Toe", 'Void Salts', 'Troll Fat', 'Wheat', 'Bear Claws', 'Luna Moth Wing', 'Nirnroot', 'Crimson Nirnroot', 'Jazbay Grapes', 'Snowberries', 'Thistle Branch', 'Lavender', 'Tundra Cotton', 'Glowing Mushroom', 'Bleeding Crown', 'Imp Stool', 'Fly Amanita', "Namira's Rot", 'Blisterwort', 'Hagraven Feathers', 'Ectoplasm', 'Vampire Dust', 'Daedra Heart', 'Fire Salts', 'Frost Salts', 'Glow Dust', 'Bone Meal', 'Skeever Tail', 'Slaughterfish Egg', 'Abecean Longfin', 'Histcarp', 'River Betty', 'Chaurus Eggs', 'Dwarven Oil', 'Taproot', 'Spriggan Sap', 'Canis Root'];
const dishes = ['Sweet Roll', 'Apple Pie', 'Bread', 'Venison Stew', 'Horker Stew', 'Elsweyr Fondue', 'Beef Stew', 'Cabbage Potato Soup', 'Grilled Leeks', 'Baked Potatoes', 'Salmon Steak', 'Honey Nut Treat', 'Boiled Creme Treat', 'Long Taffy Treat', 'Nord Mead', 'Honningbrew Mead', 'Black-Briar Reserve', 'Alto Wine', 'Spiced Wine', 'Ale', 'Goat Cheese Wheel', 'Mammoth Cheese Bowl', 'Charred Skeever Hide', 'Pheasant Roast', 'Rabbit Haunch', 'Horse Haunch', "Horker Loaf", 'Lavender Dumpling', 'Jazbay Crostata', 'Snowberry Crostata'];
const titles = ['The Lusty Argonian Maid', 'Biography of Barenziah', 'A Dance in Fire', 'The Wolf Queen', 'Brief History of the Empire', 'The Real Barenziah', '2920, The Last Year of the First Era', 'King Edward', 'Mystery of Talara', 'The Argonian Account', 'Feyfolken', 'The Firsthold Revolt'];
const clutter = ['Iron Ingot', 'Steel Ingot', 'Corundum Ore', 'Ebony Ingot', 'Leather', 'Leather Strips', 'Wolf Pelt', 'Bear Pelt', 'Sabre Cat Tooth', 'Garnet', 'Amethyst', 'Flawless Sapphire', 'Dwemer Cog', 'Dwemer Gyro', 'Centurion Dynamo Core', 'Bent Dwemer Scrap Metal', 'Silver Candlestick', 'Wooden Bowl', 'Tankard', 'Charcoal', 'Roll of Paper', 'Quill', 'Inkwell', 'Embalming Tool', 'Linen Wrap', 'Burned Book', 'Ruined Book', 'Broom', 'Basket', 'Troll Skull', 'Mammoth Tusk', 'Dragon Bone', 'Dragon Scales', 'Firewood'];
const doors = ['Breezehome', 'Honeyside', 'Vlindrel Hall', 'Proudspire Manor', 'Hjerim', 'Lakeview Manor', "Arcadia's Cauldron", 'The Bannered Mare', 'Dragonsreach Jail', 'Riverwood Trader', 'Bleak Falls Sanctum', 'Mzulft Storeroom'];
const magics = ['Fireball', 'Ice Storm', 'Chain Lightning', 'Conjure Frost Atronach', 'Mass Paralysis', 'Calm', 'Fury', 'Harmony', 'Blizzard', 'Turn Greater Undead', 'Grand Healing', 'Dragonhide'];

const of = (list, at) => list[at % list.length];

// One made-up item, the at-th: what it is goes round the kinds, what it is called and worth comes from random.
function stocked(at, random) {
  const pick = (list) => list[Math.floor(random() * list.length)];
  const whole = (most) => Math.floor(random() * most);
  const kind = at % 16;
  const name = (text) => `${pick(tags)}${text}${pick(tails)}`;
  const stack = random() < 0.25 ? 1 + whole(40) : 1;

  if (kind < 4) {
    const material = whole(materials.length);
    const [what, damage, weight, hand] = pick(weapons);
    const strike = pick(strikes);
    return weapon(name(`${materials[material]} ${what}${strike}`), damage + material * 2, weight + material, (damage + material * 3) * (strike ? 90 : 12), {
      card: strike ? { effects: `Target takes ${n(5 + whole(30))} points of damage${strike.replace(' of', ' from')}.`, charge: 3000, usedCharge: whole(3000) } : {},
      ...(hand ? { game: { hand } } : {}),
    });
  }
  if (kind < 8) {
    const material = whole(materials.length);
    const [what, rating, weight, slot] = pick(pieces);
    const ward = pick(wards);
    return armor(name(`${materials[material]} ${what}${ward}`), rating + material * 3, weight + material, (rating + material * 4) * (ward ? 70 : 9), slot, {
      card: { skillText: material % 2 ? 'Light Armor' : 'Heavy Armor', ...(ward ? { effects: `Wearer is ${n(10 + whole(60))}% better${ward.replace(' of', ' at')}.` } : {}) },
    });
  }
  if (kind === 8) {
    const cure = pick(cures);
    return potion(`${pick(brews)} of ${cure}`, 20 + whole(600), `${cure}: ${n(10 + whole(90))} points for ${n(30 + whole(270))} seconds.`, stack);
  }
  if (kind === 9) {
    return random() < 0.4
      ? potion(pick(venoms), 15 + whole(300), `Causes ${n(3 + whole(40))} points of poison damage for ${n(4 + whole(20))} seconds.`, stack, { game: { poison: true } })
      : scroll(`Scroll of ${pick(magics)}`, 50 + whole(500), `${pick(magics)} for ${n(20 + whole(80))} points.`, stack);
  }
  if (kind === 10) return food(pick(dishes), 1 + whole(30), [0.1, 0.25, 0.5, 1, 2][whole(5)], `Restore ${n(1 + whole(20))} points of Health.`, stack);
  if (kind === 11) return ingredient(pick(plants), 1 + whole(250), [0.1, 0.2, 0.25, 0.5, 1][whole(5)], ['Restore Health', 'Damage Stamina', 'Fortify Sneak', 'Resist Frost'].slice(0, whole(5)), 1 + whole(60));
  if (kind === 12) return book(`${pick(titles)}, v${1 + whole(12)}`, 5 + whole(90));
  if (kind === 13) return random() < 0.2 ? key(`${pick(doors)} Key`) : soulGem(`${pick(['Petty', 'Lesser', 'Common', 'Greater', 'Grand'])} Soul Gem`, 10 + whole(500), 0.1 + whole(5) / 10, whole(6), stack);
  return misc(name(pick(clutter)), whole(400), [0, 0.1, 0.5, 1, 2.5, 15][whole(6)], 1 + whole(random() < 0.2 ? 300 : 12));
}

// The unkind items: names too long for any column, odd characters, the game's markup and a page's own, every
// field of a card and none, nothing and far too much of a number.
const unkind = () => [
  armor('[Armor] Ebony Mail of the Eternal Daedric Champion (Reforged, Legendary) - HDT-SMP 3BA', 9999, 62.5, 2147483647, 'body', {
    equipState: 1,
    favorite: true,
    card: {
      skillText: 'Heavy Armor',
      effects: `Opponents in melee range take ${n(5)} points of poison damage per second. <font color='#6B8E23'>You move more quietly</font>, and <b>Boethiah</b> watches. Increases your Health by ${n(100000)} points & your pride by ${n('1e21')}%.`,
      stolen: true,
      charge: 4294967295,
      usedCharge: 0,
      description: 'A gift, of a kind. <br>Line two of the description.',
      poisoned: true,
      soulLVL: 5,
      pickpocketChance: 0,
    },
  }),
  misc('', 0, 0),
  misc('   ', 1, 1),
  weapon('W'.repeat(240), 1, 1, 1),
  misc(`${'A very long name made of many short words that goes on and on '.repeat(6)}and then stops`, 12, 0.5, 7),
  weapon("Þórr's Hammer «Mjǫllnir» — ᚦᚢᚱ", 60, 30, 5000, { game: { hand: 'two' } }),
  weapon('龍の剣 (Dragon Sword) 屠龍刀', 22, 9, 1200),
  weapon('Меч Довакина', 21, 9, 1100),
  weapon('سيف التنين المفقود', 20, 9, 1000),
  food('Sweet Roll 🍰 (Cursed)', 2, 0.1, `Restore ${n(5)} points of Health. 🍰`, 6),
  weapon('Z̷a̷l̷g̷o̷ ̷B̷l̷a̷d̷e̷', 13, 9, 666),
  weapon("<font color='#FF0000'>Red</font> Blade", 13, 9, 300),
  misc('<b>Bold</b> & <i>italic</i> <img src=x onerror=alert(1)> </span></div>', 5, 0.1),
  misc('&amp; &lt;entity&gt; &#9731; &nbsp;', 5, 0.1),
  misc('$LODESTAR_MissingTranslation{0}', 5, 0.1),
  misc('Name with\na newline and\ta tab', 5, 0.1),
  misc('"Quoted" \'name\' \\ backslash | bar % percent {0} %s', 5, 0.1),
  misc('Nothing at all of this', 10, 1, 0),
  misc('More of this than can be', 1, 0, 4294967295),
  misc('Septim (commemorative, one million)', 1, 0, 1000000),
  misc('Worth nothing, weighs nothing', 0, 0),
  misc('Worth less than nothing', -150, 0.5),
  misc('Worth everything', 2147483647, 0.01),
  misc('Weighs a mountain', 3, 123456789.5),
  misc('Weighs almost nothing', 3, 0.0000001),
  weapon('Cannot be used', 9, 9, 9, { enabled: false }),
  weapon('In the left hand', 9, 9, 9, { equipState: 2 }),
  weapon('In both hands', 9, 9, 9, { equipState: 4, count: 2 }),
  weapon('In a state the page has no word for', 9, 9, 9, { equipState: 7 }),
  make('Of no form the game names', 0, 0, 1, 1, {}),
  make('Of a form type no menu lists', 200, 0x80000000, 1, 1, { type: 99 }),
  misc('Has no card', 4, 4, 1, { card: false }),
  make('Has a card with nothing of its own', T.misc, F.misc, 4, 4, {}),
  weapon('Iron Dagger', 4, 2, 10),
  weapon('Iron Dagger', 4, 2, 10, { card: { effects: `Target takes ${n(5)} points of frost damage.` } }),
  weapon('Iron Dagger', 4, 2, 10, { card: { stolen: true } }),
  weapon('iron dagger', 4, 2, 10),
  weapon('IRON DAGGER', 4, 2, 10),
];

// count items for one side: the unkind ones spread through the made-up ones, and a few of the list's places
// empty, as the game leaves them.
function hoard(count, seed, side = {}) {
  const random = seeded(seed);
  const odd = unkind();
  const every = Math.floor(count / odd.length);
  const items = [];
  for (let at = 0; items.length < count; at += 1) {
    const item = at % every === 3 && odd.length ? odd.shift() : stocked(at, random);
    items.push({ ...item, ...side });
  }
  for (const gap of [1, Math.floor(count / 2), count - 2]) items.splice(gap, 0, null);
  return items;
}

// ---- Inventory ----

const inventory = {
  typical: {
    label: 'A level 27 Nord spellsword, mid-game',
    data: {
      items: carried(),
      arriving: [
        misc('Bounty Letter', 0, 0),
        weapon('Ebony War Axe', 15, 17, 865),
        potion('Potion of Minor Healing', 17, `Restore ${n(25)} points of Health.`, 2),
      ],
    },
  },
  empty: {
    label: 'Nothing carried, no key bound to the menu',
    data: { closeKeys: [] },
  },
  fresh: {
    label: 'A new character in Helgen: a few items, no scrolling',
    data: {
      items: [
        weapon('Iron Sword', 7, 9, 25),
        armor('Imperial Light Armor', 23, 6, 75, 'body', light),
        armor('Imperial Light Boots', 6, 2, 25, 'feet', light),
        armor('Roughspun Tunic', 0, 1, 1, 'body', { equipState: 1 }),
        armor('Footwraps', 0, 1, 1, 'feet', { equipState: 1 }),
        key('Helgen Keep Key'),
        misc('Lockpick', 2, 0, 7),
        potion('Potion of Minor Healing', 17, `Restore ${n(25)} points of Health.`, 6),
        torch(1),
      ],
    },
  },
  stress: {
    label: '2,000 items: long and odd names, markup, numbers at their ends, empty places in the list',
    data: { items: hoard(2000, 1187), closeKeys: ['KeyI', 'KeyB', 'Tab'] },
  },
};

// ---- Magic ----

const spell = (text, school, castLevel, spellCost, effects, more = {}) => {
  const { card, ...rest } = more;
  const filter = M[school.toLowerCase()];
  return { text, type: T.spell, filter: rest.favorite ? filter | M.favorites : filter, ...rest, card: card === false ? false : { type: C.spell, magicSchoolName: school, castLevel, spellCost, castTime: 0.5, effects, ...card } };
};
const power = (text, effects, more = {}) => ({ text, type: T.spell, filter: M.powers, ...more, card: { type: C.power, effects, spellCost: 0 }, game: { voice: true } });
const shout = (text, words, unlocked, effects, recharge, more = {}) => {
  const card = { type: C.shout, effects, spellCost: recharge };
  words.forEach(([dragon, word], at) => Object.assign(card, { [`dragonWord${at}`]: dragon, [`word${at}`]: word, [`unlocked${at}`]: at < unlocked }));
  return { text, type: T.shout, filter: more.favorite ? M.shouts | M.favorites : M.shouts, enabled: unlocked > 0, ...more, card };
};
// An ability: the game lists it with the player's spells but under no category, so its own menu never shows it
// and neither does the plugin. Racial ones, and the many hidden ones quests and mods give the player.
const ability = (text) => ({ text, type: T.spell, filter: 0, card: { type: C.spell, castLevel: 0, spellCost: 0, castTime: 0, effects: '' } });
const effect = (text, effects, timeRemaining, more = {}) => ({
  text,
  type: T.effect,
  filter: M.effects,
  ...more,
  card: { type: C.effect, effects, ...(timeRemaining === undefined ? {} : { timeRemaining }) },
});

const known = () => [
  ability(''),
  spell('Flames', 'Destruction', 0, 14, `A gout of fire that does ${n(8)} points per second. Targets on fire take extra damage.`, { equipState: 2, favorite: true, card: { castTime: 0 } }),
  spell('Firebolt', 'Destruction', 25, 41, `A blast of fire that does ${n(25)} points of damage. Targets on fire take extra damage.`, { favorite: true }),
  spell('Fireball', 'Destruction', 50, 133, `A fiery explosion for ${n(40)} points of damage in a ${n(15)} foot radius. Targets on fire take extra damage.`),
  spell('Frostbite', 'Destruction', 0, 16, `A blast of cold that does ${n(8)} points of damage per second to Health and Stamina.`, { card: { castTime: 0 } }),
  spell('Ice Spike', 'Destruction', 25, 48, `A spike of ice that does ${n(25)} points of frost damage to Health and Stamina.`),
  spell('Sparks', 'Destruction', 0, 19, `Lightning that does ${n(8)} points of shock damage to Health and Magicka per second.`, { card: { castTime: 0 } }),
  spell('Lightning Bolt', 'Destruction', 25, 51, `A bolt of lightning that does ${n(25)} points of shock damage to Health and half that to Magicka.`),
  spell('Fire Rune', 'Destruction', 25, 212, `Cast on a nearby surface, it explodes for ${n(50)} points of fire damage when enemies come near.`),
  spell('Healing', 'Restoration', 0, 12, `Heals the caster ${n(10)} points per second.`, { equipState: 3, favorite: true, card: { castTime: 0 } }),
  spell('Fast Healing', 'Restoration', 25, 73, `Heals the caster ${n(50)} points.`),
  spell('Close Wounds', 'Restoration', 50, 126, `Heals the caster ${n(100)} points.`),
  spell('Lesser Ward', 'Restoration', 0, 34, `Increases armor rating by ${n(40)} points and negates up to ${n(40)} points of spell damage or effects.`, { card: { castTime: 0 } }),
  spell('Steadfast Ward', 'Restoration', 25, 58, `Increases armor rating by ${n(60)} points and negates up to ${n(60)} points of spell damage or effects.`, { card: { castTime: 0 } }),
  spell('Turn Lesser Undead', 'Restoration', 25, 84, `Undead up to level ${n(6)} flee for ${n(30)} seconds.`),
  spell('Oakflesh', 'Alteration', 0, 103, `Improves the caster's armor rating by ${n(40)} points for ${n(60)} seconds.`),
  spell('Stoneflesh', 'Alteration', 25, 194, `Improves the caster's armor rating by ${n(60)} points for ${n(60)} seconds.`),
  spell('Candlelight', 'Alteration', 0, 21, `Creates a hovering light that lasts for ${n(60)} seconds.`),
  spell('Magelight', 'Alteration', 25, 84, `Ball of light that lasts ${n(60)} seconds and sticks where it strikes.`),
  spell('Transmute Mineral Ore', 'Alteration', 50, 88, 'Transmute one piece of unrefined Iron ore to Silver, or Silver ore to Gold if the caster is carrying any.'),
  spell('Detect Life', 'Alteration', 50, 100, 'Nearby living creatures, but not undead, machines or daedra, can be seen through walls.', { card: { castTime: 0 } }),
  spell('Conjure Familiar', 'Conjuration', 0, 107, `Summons a Familiar for ${n(60)} seconds wherever the caster is pointing.`),
  spell('Conjure Flame Atronach', 'Conjuration', 25, 150, `Summons a Flame Atronach for ${n(60)} seconds wherever the caster is pointing.`, { favorite: true }),
  spell('Bound Sword', 'Conjuration', 0, 93, `Creates a magic sword for ${n(120)} seconds. Sheathe it to dispel.`),
  spell('Bound Bow', 'Conjuration', 50, 207, `Creates a magic bow for ${n(120)} seconds. Sheathe it to dispel.`),
  spell('Raise Zombie', 'Conjuration', 0, 103, `Reanimate a weak dead body to fight for you for ${n(60)} seconds.`),
  spell('Soul Trap', 'Conjuration', 25, 107, `If target dies within ${n(60)} seconds, fills a soul gem.`),
  spell('Clairvoyance', 'Illusion', 0, 25, 'Shows the path to the current goal.', { card: { castTime: 0 } }),
  spell('Courage', 'Illusion', 0, 39, `Target won't flee for ${n(60)} seconds and gets some extra health and stamina.`),
  spell('Fury', 'Illusion', 0, 67, `Creatures and people up to level ${n(6)} will attack anything nearby for ${n(30)} seconds.`),
  spell('Calm', 'Illusion', 25, 146, `Creatures and people up to level ${n(9)} won't fight for ${n(30)} seconds.`),
  spell('Muffle', 'Illusion', 25, 144, `You move more quietly for ${n(180)} seconds.`),
  ability('Resist Frost'),
  ability('Combat Heal Rate'),
  ability('1stPCheckSpell'),
  power('Battle Cry', `Targets flee for ${n(30)} seconds.`),
  power('Summon Arvak', `Summons Arvak in the Soul Cairn or Tamriel wilderness to act as your steed.`),
  power('Horde: Follow', 'All followers resume following you.'),
  ability('Hunger Controller Spell'),
  shout('Unrelenting Force', [['Fus', 'Force'], ['Ro', 'Balance'], ['Dah', 'Push']], 3, 'Your Voice is raw power, pushing aside anything - or anyone - who stands in your path.', '15, 20, 45', { equipState: 1, favorite: true }),
  shout('Whirlwind Sprint', [['Wuld', 'Whirlwind'], ['Nah', 'Fury'], ['Kest', 'Tempest']], 2, 'The Thu\'um rushes forward, carrying you in its wake with the speed of a tempest.', '20, 25, 35'),
  shout('Fire Breath', [['Yol', 'Fire'], ['Toor', 'Inferno'], ['Shul', 'Sun']], 1, 'Inhale air, exhale flame, and behold the Thu\'um as inferno.', '30, 50, 100'),
  shout('Become Ethereal', [['Feim', 'Fade'], ['Zii', 'Spirit'], ['Gron', 'Bind']], 1, 'The Thu\'um reaches out to the Void, changing your form to one that cannot harm, or be harmed.', '20, 30, 40'),
  shout('Clear Skies', [['Lok', 'Sky'], ['Vah', 'Spring'], ['Koor', 'Summer']], 3, 'Skyrim itself yields before the Thu\'um, as you clear away fog and inclement weather.', '5, 10, 15'),
  shout('Throw Voice', [['Zul', 'Voice'], ['Mey', 'Fool'], ['Gut', 'Far']], 0, 'The Thu\'um is heard, but its source unknown, fooling those into seeking it out.', '30, 15, 5'),
  ability('Swim Check Spell'),
  ability('XP Controller Ability'),
  ability('Footsteps - Player'),
  effect('Resist Frost', `Your Nord blood gives you ${n(50)}% resistance to frost.`),
  effect('The Warrior Stone', `Combat skills increase ${n(20)}% faster.`),
  effect('Blessing of Talos', `Time between shouts is reduced ${n(20)}%.`, 21540),
  effect('Fortify Health', `Increases your Health by ${n(20)} points.`),
  effect('Well Rested', `All skills improve ${n(10)}% faster.`, 6120),
  effect('Rockjoint', `You are ${n(25)}% less effective with melee weapons.`),
  effect('Agent of Mara', `Resist Magic ${n(15)}%.`),
  effect('', ''),
];

const schools = ['Destruction', 'Restoration', 'Alteration', 'Conjuration', 'Illusion'];
const packs = ['', '', '', 'Apocalypse - ', '[Odin] ', 'Mysticism: ', 'Arcanum | ', 'Triumvirate - ', '(Elemental Destruction) ', 'zz_Debug '];
const castings = ['Bolt', 'Storm', 'Cloak', 'Rune', 'Wall', 'Lance', 'Nova', 'Ward', 'Aura', 'Curse', 'Blessing', 'Thrall', 'Grasp', 'Veil', 'Surge', 'Barrage'];
const sources = ['Fire', 'Frost', 'Lightning', 'Sun', 'Shadow', 'Poison', 'Bone', 'Blood', 'Storm', 'Earth', 'Water', 'Wind', 'Soul', 'Mind', 'Void', 'Aetherial', 'Daedric', 'Draconic'];
const ranks = ['Lesser', 'Minor', '', 'Greater', 'Grand', 'Master'];
const voices = [['Fus', 'Force'], ['Ro', 'Balance'], ['Dah', 'Push'], ['Yol', 'Fire'], ['Toor', 'Inferno'], ['Shul', 'Sun'], ['Fo', 'Frost'], ['Krah', 'Cold'], ['Diin', 'Freeze'], ['Tiid', 'Time'], ['Klo', 'Sand'], ['Ul', 'Eternity']];

const unkindMagic = () => [
  spell('[Apocalypse] Ocato\'s Preparation of the Eternal Daedric Champion (Reforged, Legendary Edition) - Dual Cast Only', 'Alteration', 100, 2147483647, `For ${n(600)} seconds, ${n('1e21')} things happen. <font color='#6B8E23'>Green words</font>, <b>bold words</b> & an ampersand.`, {
    equipState: 4,
    favorite: true,
    card: { castTime: 3.5, timeRemaining: 599.9999, description: 'Every field a card can have.', word0: 'A', dragonWord0: 'B', unlocked0: true },
    game: { hand: 'two' },
  }),
  spell('', 'Destruction', 0, 0, ''),
  spell('S'.repeat(240), 'Illusion', 0, 1, 'x'),
  spell(`${'A spell whose name is a whole sentence that will not end '.repeat(6)}until here`, 'Restoration', 25, 12, 'Words. '.repeat(120)),
  spell('Þrymskviða «Ǫndvegi» — ᚦᚢᚱ', 'Conjuration', 50, 300, 'Runes.'),
  spell('炎の嵐 (Firestorm) 火焰風暴', 'Destruction', 100, 1426, 'A 100 foot fire explosion.', { game: { hand: 'two' } }),
  spell('Заклинание Бури', 'Destruction', 75, 400, 'Буря.'),
  spell('عاصفة النار', 'Destruction', 75, 400, 'عاصفة.'),
  spell('Healing 💚 (Blessed)', 'Restoration', 0, 12, 'Heals. 💚'),
  spell("<font color='#FF0000'>Red</font> Bolt", 'Destruction', 25, 41, 'Red.'),
  spell('<b>Bold</b> & <i>italic</i> <img src=x onerror=alert(1)> </span></div>', 'Illusion', 25, 41, '<script>alert(1)</script>'),
  spell('$LODESTAR_MissingTranslation{0}', 'Alteration', 0, 5, '$MissingEffect'),
  spell('Name with\na newline and\ta tab', 'Alteration', 0, 5, 'Line one.\nLine two.'),
  spell('Costs nothing, level below any', 'Illusion', -1, 0, ''),
  spell('Costs a fraction', 'Illusion', 12.5, 0.3333333333, ''),
  spell('Cannot be cast', 'Illusion', 0, 10, '', { enabled: false }),
  spell('In a state the page has no word for', 'Illusion', 0, 10, '', { equipState: 7 }),
  spell('Has no card', 'Illusion', 0, 10, '', { card: false }),
  { text: 'Listed under nothing, of no form', type: 0, filter: 0, card: {} },
  { text: 'Listed under everything', type: 200, filter: 0xffffffff, card: { type: 99 } },
  spell('Flames', 'Destruction', 0, 14, 'One of five of the same name.'),
  spell('Flames', 'Destruction', 0, 14, 'Two.'),
  spell('Flames', 'Destruction', 0, 14, 'Three.'),
  spell('flames', 'Destruction', 0, 14, 'Four.'),
  spell('FLAMES', 'Destruction', 0, 14, 'Five.'),
  shout('Slen Tiid Vo (a shout with no word unlocked and a long name to go with it, from a mod)', [['Slen', 'Flesh'], ['Tiid', 'Time'], ['Vo', 'Undo']], 0, 'Undoes.', '900, 900, 900'),
  shout('One word, no more', [['Hun', 'Hero']], 1, 'A shout with one word only.', '180'),
  effect('An effect that has run out', 'It is over.', 0),
  effect('An effect with a year left', 'It goes on.', 31536000),
  effect('An effect with no text', ''),
];

function grimoire(count, seed) {
  const random = seeded(seed);
  const pick = (list) => list[Math.floor(random() * list.length)];
  const whole = (most) => Math.floor(random() * most);
  const odd = unkindMagic();
  const every = Math.floor(count / odd.length);
  const items = [];
  for (let at = 0; items.length < count; at += 1) {
    if (at % every === 3 && odd.length) {
      items.push(odd.shift());
    } else if (at % 20 === 17) {
      const words = [pick(voices), pick(voices), pick(voices)];
      items.push(shout(`${words.map(([dragon]) => dragon).join(' ')} (${pick(sources)} ${pick(castings)})`, words, whole(4), `The Thu'um does ${n(10 + whole(90))} points of something.`, `${10 + whole(50)}, ${40 + whole(80)}, ${100 + whole(500)}`));
    } else if (at % 20 === 18) {
      items.push(power(`${pick(packs)}${pick(sources)} ${pick(['Stone', 'Gift', 'Fury', 'Rite', 'Pact'])}`, `Once a day, ${n(10 + whole(90))} points of something for ${n(60)} seconds.`));
    } else if (at % 5 === 4) {
      items.push(effect(`${pick(packs)}${pick(['Blessing', 'Curse', 'Boon', 'Sign', 'Mark', 'Burden'])} of ${pick(sources)}`, `${pick(['Resist', 'Fortify', 'Weakness to', 'Regenerate'])} ${pick(sources)} ${n(5 + whole(70))}%.`, random() < 0.5 ? whole(86400) : undefined));
    } else {
      const school = pick(schools);
      const rank = whole(ranks.length);
      const text = `${pick(packs)}${ranks[rank] ? `${ranks[rank]} ` : ''}${pick(sources)} ${pick(castings)}`;
      items.push(spell(text, school, Math.min(rank, 4) * 25, 10 + rank * 60 + whole(200), `${n(5 + rank * 20 + whole(40))} points of ${pick(sources).toLowerCase()} damage for ${n(1 + whole(60))} seconds.`, {
        ...(random() < 0.04 ? { favorite: true } : {}),
        ...(rank === 5 ? { game: { hand: 'two' } } : {}),
      }));
    }
  }
  for (const gap of [1, Math.floor(count / 2), count - 2]) items.splice(gap, 0, null);
  return items;
}

const magic = {
  typical: {
    label: "A level 27 Nord spellsword: spells of five schools, powers (a mod's too), shouts, active effects, and abilities the game never shows",
    data: {
      items: known(),
      arriving: [
        spell('Ice Storm', 'Destruction', 50, 144, `A freezing whirlwind that does ${n(40)} points of frost damage per second to Health and Stamina.`),
        shout('Marked for Death', [['Krii', 'Kill'], ['Lun', 'Leech'], ['Aus', 'Suffer']], 1, 'Speak, and let your Voice herald doom, as an opponent\'s armor and lifeforce are weakened.', '20, 30, 40'),
      ],
      effects: [effect('Blessing of Akatosh', `Magicka regenerates ${n(10)}% faster.`, 28800), effect("The Lover's Comfort", `All skills improve ${n(15)}% faster.`, 28800)],
    },
  },
  empty: {
    label: 'Nothing known, nothing active, no key bound to the menu',
    data: { closeKeys: [] },
  },
  novice: {
    label: 'A new character: two spells, a power, two effects, no shouts',
    data: {
      items: [
        spell('Flames', 'Destruction', 0, 14, `A gout of fire that does ${n(8)} points per second. Targets on fire take extra damage.`, { card: { castTime: 0 } }),
        spell('Healing', 'Restoration', 0, 12, `Heals the caster ${n(10)} points per second.`, { card: { castTime: 0 } }),
        power('Battle Cry', `Targets flee for ${n(30)} seconds.`),
        ability('Resist Frost'),
        effect('Resist Frost', `Your Nord blood gives you ${n(50)}% resistance to frost.`),
        effect('The Warrior Stone', `Combat skills increase ${n(20)}% faster.`),
      ],
    },
  },
  stress: {
    label: '1,500 spells, shouts, powers and effects from many mods: long and odd names, markup, empty places',
    data: { items: grimoire(1500, 4201), closeKeys: ['KeyP', 'KeyK', 'Tab'] },
  },
};

// ---- Container ----

const chance = (item, pickpocketChance, more = {}) => ({ ...item, ...more, card: { ...item.card, pickpocketChance } });

const container = {
  typical: {
    label: 'Looting a corpse: a Bandit Chief',
    data: {
      menu: { target: 'Bandit Chief', mode: 0 },
      items: [
        weapon('Orcish Battleaxe', 19, 25, 165, { game: { hand: 'two' } }),
        armor('Steel Armor', 31, 35, 275, 'body', heavy),
        armor('Steel Horned Helmet', 17, 5, 125, 'head', heavy),
        armor('Steel Nordic Gauntlets', 12, 4, 55, 'hands', heavy),
        armor('Steel Cuffed Boots', 12, 8, 55, 'feet', heavy),
        ammo('Steel Arrow', 10, 2, 14),
        potion('Potion of Minor Healing', 17, `Restore ${n(25)} points of Health.`),
        food('Nord Mead', 5, 0.5, `Restore ${n(15)} points of Stamina.`, 6),
        misc('Gold', 1, 0, 87),
        misc('Lockpick', 2, 0, 8),
        misc('Amethyst', 120, 0.1),
        key("Bandit Chief's Key"),
        ...mine(carried()),
      ],
      arriving: [misc('Gold', 1, 0, 30), weapon('Iron Dagger', 4, 2, 10)],
    },
  },
  empty: {
    label: 'An empty container with no name, and nothing carried',
    data: {},
  },
  storing: {
    label: 'An empty chest at home: everything is on the player',
    data: { menu: { target: 'Chest', mode: 0 }, items: mine(carried()) },
  },
  steal: {
    label: "Stealing from an owned strongbox: what is taken is stolen",
    data: {
      menu: { target: "Belethor's Strongbox", mode: 1 },
      items: [
        misc('Gold', 1, 0, 412),
        misc('Flawless Amethyst', 180, 0.1, 2),
        misc('Silver Ingot', 50, 1, 3),
        armor('Gold Diamond Ring', 0, 0.25, 900, 'ring'),
        book('Deed to Goldenglow Estate', 0),
        potion('Potion of Glibness', 96, `You haggle for ${n(20)}% better prices for ${n(30)} seconds.`),
        ...mine(carried()),
      ],
    },
  },
  pickpocket: {
    label: "Picking Nazeem's pocket: each item has its chance, and one is noticed",
    data: {
      menu: { target: 'Nazeem', mode: 2 },
      items: [
        chance(misc('Gold', 1, 0, 143), 61),
        chance(key('Chillfurrow Farm Key'), 90),
        chance(misc('Flawless Garnet', 150, 0.1), 74),
        chance(armor('Gold Ring', 0, 0.25, 75, 'ring'), 68),
        chance(book("Nazeem's Letter to the Jarl", 0), 90),
        chance(weapon('Steel Dagger', 5, 2.5, 18), 43, { game: { caught: true } }),
        chance(food('Alto Wine', 12, 0.5, `Restore ${n(15)} points of Stamina.`), 82),
        ...mine(carried()).map((item) => chance(item, Math.max(0, 90 - Math.round(item.weight * 4)))),
      ],
    },
  },
  follower: {
    label: "Trading with a follower who can carry little more: no taking everything",
    data: {
      menu: { target: 'Lydia', mode: 3, capacity: 300 },
      items: [
        weapon('Steel Sword', 8, 10, 45, { equipState: 3 }),
        armor('Steel Armor', 31, 35, 275, 'body', { equipState: 1, ...heavy }),
        armor('Steel Shield', 24, 12, 150, 'shield', { equipState: 1, ...heavy }),
        weapon('Hunting Bow', 7, 7, 50, { game: { hand: 'two' } }),
        ammo('Iron Arrow', 8, 1, 20),
        misc('Dragon Bone', 500, 15, 8),
        misc('Dragon Scales', 250, 10, 9),
        misc('Dwarven Metal Ingot', 30, 1, 12),
        misc('Gold', 1, 0, 0),
        ...mine(carried()),
      ],
    },
  },
  stress: {
    label: '2,000 items, 500 of them in a chest with a very long name',
    data: {
      menu: { target: "Chest of the Eternal Daedric Champion's Forgotten Hoard (Respawning, Safe Storage) [Legacy of the Dragonborn - Safehouse Plus v5.3]", mode: 0 },
      items: [...hoard(500, 77), ...hoard(1500, 78, { mine: true })],
    },
  },
};

// ---- Barter ----

const belethor = () => [
  weapon('Iron Sword', 7, 9, 25),
  weapon('Steel War Axe', 9, 12, 55),
  weapon('Hunting Bow', 7, 7, 50, { game: { hand: 'two' } }),
  ammo('Iron Arrow', 8, 1, 40),
  ammo('Steel Arrow', 10, 2, 25),
  armor('Leather Armor', 26, 6, 125, 'body', light),
  armor('Hide Helmet', 10, 2, 25, 'head', light),
  armor('Iron Shield', 20, 12, 60, 'shield', heavy),
  armor('Silver Ring', 0, 0.25, 30, 'ring'),
  armor('Necklace of Minor Haggling', 0, 0.5, 240, 'amulet', { card: { effects: `Prices are ${n(12)}% better.` } }),
  potion('Potion of Minor Healing', 17, `Restore ${n(25)} points of Health.`, 3),
  potion('Potion of Minor Stamina', 20, `Restore ${n(25)} points of Stamina.`, 2),
  potion('Cure Disease', 79, 'Cures all diseases.'),
  scroll('Scroll of Candlelight', 15, `Creates a hovering light that lasts for ${n(60)} seconds.`),
  food('Bread', 2, 0.2, `Restore ${n(2)} points of Health.`, 4),
  food('Goat Cheese Wheel', 10, 2, `Restore ${n(15)} points of Health.`),
  food('Ale', 5, 0.5, `Restore ${n(15)} points of Stamina.`, 6),
  ingredient('Salt Pile', 2, 0.2, ['', '', '', ''], 5),
  ingredient('Garlic', 1, 0.25, ['', '', '', ''], 3),
  book('Spell Tome: Clairvoyance', 50, { game: { tome: true } }),
  book('The Red Book of Riddles', 10),
  book('Horker Attacks', 4),
  misc('Lockpick', 2, 0, 12),
  misc('Iron Ingot', 7, 1, 8),
  misc('Leather', 10, 2, 5),
  misc('Leather Strips', 3, 0.1, 20),
  misc('Firewood', 5, 5, 6),
  misc('Pickaxe', 5, 10),
  misc("Woodcutter's Axe", 5, 10),
  misc('Tankard', 1, 0.5, 2),
  soulGem('Petty Soul Gem', 10, 0.1, 0, 3),
  soulGem('Lesser Soul Gem (Lesser)', 50, 0.2, 2),
  torch(4),
];

const barter = {
  typical: {
    label: "Belethor's General Goods: a merchant with 750 gold",
    data: {
      menu: { merchant: 'Belethor', buyMult: 1.9, sellMult: 0.36 },
      gold: { player: 1847, merchant: 750 },
      items: [...belethor(), ...mine(forSale(carried()))],
      arriving: [weapon('Elven Dagger', 8, 4, 95), misc('Lockpick', 2, 0, 5)],
    },
  },
  empty: {
    label: 'A merchant with no name, nothing to sell and no gold; nothing carried',
    data: { menu: { buyMult: 1.9, sellMult: 0.36 } },
  },
  poorMerchant: {
    label: 'A merchant with 43 gold: most sales are for less than the price',
    data: {
      menu: { merchant: 'Lucan Valerius', buyMult: 2.15, sellMult: 0.3 },
      gold: { player: 1847, merchant: 43 },
      items: [...belethor().slice(0, 12), ...mine(forSale(carried()))],
    },
  },
  noGold: {
    label: 'The player has 9 gold: little can be bought',
    data: {
      menu: { merchant: 'Belethor', buyMult: 1.9, sellMult: 0.36 },
      gold: { player: 9, merchant: 750 },
      items: [...belethor(), ...mine(forSale(carried()).slice(0, 8))],
    },
  },
  noPrices: {
    label: "The game's movie does not say the prices: items show their worth, nothing can be bought or sold",
    data: {
      menu: { merchant: 'Belethor' },
      gold: { player: 1847, merchant: 750 },
      items: [...belethor(), ...mine(forSale(carried()))],
    },
  },
  stress: {
    label: '2,000 items, 600 of them the merchant\'s; a very long name, gold at its ends',
    data: {
      menu: { merchant: 'Khajiit Caravan Trader Ri\'saad the Far-Travelled, Purveyor of Fine Wares from Elsweyr [Trade & Barter - Caravan Overhaul]', buyMult: 2.75, sellMult: 0.15 },
      gold: { player: 2147483647, merchant: 99999999 },
      items: [...forSale(hoard(600, 311).filter(Boolean)), null, ...forSale(hoard(1400, 312, { mine: true }).filter(Boolean)), null],
    },
  },
};

// ---- Gift ----

const gift = {
  typical: {
    label: 'Giving a gift to a child: what the player has that a child may be given',
    data: {
      menu: { other: 'Lucia', giving: true },
      items: [
        misc("Child's Doll", 5, 0.5),
        weapon('Wooden Sword', 2, 3, 2),
        weapon('Iron Dagger', 4, 2, 10),
        food('Sweet Roll', 2, 0.1, `Restore ${n(5)} points of Health.`, 3),
        food('Honey Nut Treat', 2, 0.1, `Restore ${n(5)} points of Health.`, 2),
        food('Boiled Creme Treat', 4, 0.25, `Restore ${n(10)} points of Health.`),
        food('Apple Pie', 5, 0.5, `Restore ${n(10)} points of Health.`),
        food('Red Apple', 3, 0.1, `Restore ${n(2)} points of Health.`, 7),
        food('Long Taffy Treat', 3, 0.1, `Restore ${n(10)} points of Health.`, 12),
        armor("Child's Clothes", 0, 1, 1, 'body'),
        armor('Fine Clothes', 0, 1, 50, 'body'),
        book('Kolb & the Dragon', 12),
        book('Yellow Book of Riddles', 10),
      ],
      arriving: [food('Sweet Roll', 2, 0.1, `Restore ${n(5)} points of Health.`), misc('Troll Skull', 50, 2.5)],
    },
  },
  empty: {
    label: 'Nothing to give, to someone with no name',
    data: {},
  },
  taking: {
    label: 'Taking a gift: the other one gives, and the items are not the player\'s',
    data: {
      menu: { other: 'Eorlund Gray-Mane', giving: false },
      items: [
        weapon('Skyforge Steel Sword', 11, 12, 70),
        weapon('Skyforge Steel War Axe', 12, 14, 80),
        weapon('Skyforge Steel Greatsword', 20, 17, 140, { game: { hand: 'two' } }),
        weapon('Skyforge Steel Battleaxe', 21, 21, 150, { game: { hand: 'two' } }),
        weapon('Skyforge Steel Dagger', 8, 2.5, 25),
        ammo('Steel Arrow', 10, 2, 50),
      ],
    },
  },
  stress: {
    label: '1,500 items to give, to someone with a very long name',
    data: {
      menu: { other: 'Sofie the Flower Girl of Windhelm, Adopted Daughter of the Dragonborn (Hearthfire Multiple Adoptions - Now With Custom Home Support)', giving: true },
      items: hoard(1500, 9001),
    },
  },
};

// ---- The files ----

// A fixture as text: laid out by hand's rules, but each item of a list on one line.
function text(menu, scenarios) {
  const lists = [];
  const fixture = { menu, invented: true, note: 'Invented data, not captured from the game. Written by fixtures/build/items.mjs: change that, not this. Replace with a capture in phase 2.', scenarios };
  const laidOut = JSON.stringify(
    fixture,
    (name, value) => {
      if (!['items', 'arriving', 'effects'].includes(name) || !Array.isArray(value)) return value;
      lists.push(value);
      return `@list${lists.length - 1}@`;
    },
    2,
  );
  return `${laidOut.replace(/^( *)(.*)"@list(\d+)@"/gm, (all, indent, before, at) => {
    const rows = lists[at].map((item) => `${indent}  ${JSON.stringify(item)}`);
    return `${indent}${before}[${rows.length ? `\n${rows.join(',\n')}\n${indent}` : ''}]`;
  })}\n`;
}

for (const [menu, scenarios] of Object.entries({ inventory, magic, container, barter, gift })) {
  const file = fileURLToPath(new URL(`../${menu}.json`, import.meta.url));
  const written = text(menu, scenarios);
  writeFileSync(file, written);
  const counts = Object.entries(scenarios).map(([id, scenario]) => `${id} ${(scenario.data.items ?? []).filter(Boolean).length}`);
  console.log(`${menu}.json  ${(written.length / 1024).toFixed(0)} KB  ${counts.join(', ')}`);
}
