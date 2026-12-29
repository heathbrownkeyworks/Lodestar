// Writes ../crafting.json, the crafting menu's scenarios: node fixtures/build/crafting.mjs
// Invented data, with the game's own names for recipes, materials, ingredients, effects and enchantments
// where it has them. The same file every run: nothing random, no dates.
// What each field is for is said at the top of src/menus/crafting.js.
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

// The game's item card for what a row makes or is, as it fills it for its own movie: type 1 armor, 2 weapon,
// 3 misc, 5 food, 12 soul gem.
const weapon = (damage, weight, value) => ({ type: 2, damage, weight, value });
const armor = (rating, weight, value) => ({ type: 1, armor: rating, weight, value });
const misc = (weight, value) => ({ type: 3, weight, value });
const food = (effects, weight, value) => ({ type: 5, effects, weight, value });

const needs = (materials) => Object.entries(materials).map(([Name, RequiredCount]) => ({ Name, RequiredCount }));
const recipe = (text, materials, card, count) => ({ text, ...(count ? { count } : {}), needs: needs(materials), card: { name: text, ...card } });

const iron = 'Iron Ingot';
const steel = 'Steel Ingot';
const strips = 'Leather Strips';
const leather = 'Leather';
const corundum = 'Corundum Ingot';
const dwarven = 'Dwarven Metal Ingot';
const moonstone = 'Refined Moonstone';
const quicksilver = 'Quicksilver Ingot';
const gold = 'Gold Ingot';
const silver = 'Silver Ingot';
const firewood = 'Firewood';

// A forge, for a character with Steel, Dwarven and Elven Smithing.
const forge = [
  recipe('Iron Dagger', { [iron]: 1, [strips]: 1 }, weapon(4, 2, 10)),
  recipe('Iron Sword', { [iron]: 2, [strips]: 1 }, weapon(7, 9, 25)),
  recipe('Iron War Axe', { [iron]: 2, [strips]: 2 }, weapon(8, 11, 30)),
  recipe('Iron Mace', { [iron]: 3, [strips]: 2 }, weapon(9, 13, 35)),
  recipe('Iron Greatsword', { [iron]: 4, [strips]: 2 }, weapon(15, 16, 50)),
  recipe('Iron Battleaxe', { [iron]: 4, [strips]: 2 }, weapon(16, 20, 55)),
  recipe('Iron Warhammer', { [iron]: 4, [strips]: 3 }, weapon(18, 24, 60)),
  recipe('Iron Armor', { [iron]: 5, [strips]: 3 }, armor(25, 30, 125)),
  recipe('Iron Boots', { [iron]: 3, [strips]: 2 }, armor(10, 6, 25)),
  recipe('Iron Gauntlets', { [iron]: 2, [strips]: 2 }, armor(10, 5, 25)),
  recipe('Iron Helmet', { [iron]: 3, [strips]: 2 }, armor(15, 5, 60)),
  recipe('Iron Shield', { [iron]: 4, [strips]: 1 }, armor(20, 12, 60)),
  recipe('Banded Iron Armor', { [iron]: 5, [corundum]: 1, [strips]: 3 }, armor(28, 35, 200)),
  recipe('Banded Iron Shield', { [iron]: 4, [corundum]: 1, [strips]: 1 }, armor(22, 12, 100)),
  recipe('Steel Dagger', { [steel]: 1, [iron]: 1, [strips]: 1 }, weapon(5, 2.5, 18)),
  recipe('Steel Sword', { [steel]: 2, [iron]: 1, [strips]: 1 }, weapon(8, 10, 45)),
  recipe('Steel War Axe', { [steel]: 2, [iron]: 1, [strips]: 2 }, weapon(9, 12, 55)),
  recipe('Steel Mace', { [steel]: 3, [iron]: 1, [strips]: 1 }, weapon(10, 14, 65)),
  recipe('Steel Greatsword', { [steel]: 4, [iron]: 2, [strips]: 3 }, weapon(17, 17, 90)),
  recipe('Steel Battleaxe', { [steel]: 4, [iron]: 1, [strips]: 2 }, weapon(18, 21, 100)),
  recipe('Steel Warhammer', { [steel]: 4, [iron]: 1, [strips]: 3 }, weapon(20, 25, 110)),
  recipe('Steel Armor', { [steel]: 4, [iron]: 1, [strips]: 3 }, armor(31, 35, 275)),
  recipe('Steel Cuffed Boots', { [steel]: 3, [iron]: 1, [strips]: 2 }, armor(12, 8, 55)),
  recipe('Steel Nordic Gauntlets', { [steel]: 2, [iron]: 1, [strips]: 2 }, armor(12, 4, 55)),
  recipe('Steel Helmet', { [steel]: 2, [iron]: 1, [strips]: 2 }, armor(17, 5, 125)),
  recipe('Steel Shield', { [steel]: 4, [iron]: 1, [strips]: 1 }, armor(24, 12, 150)),
  recipe('Hide Armor', { [leather]: 4, [strips]: 3 }, armor(20, 5, 50)),
  recipe('Hide Boots', { [leather]: 2, [strips]: 2 }, armor(5, 1, 10)),
  recipe('Hide Bracers', { [leather]: 1, [strips]: 2 }, armor(5, 1, 10)),
  recipe('Hide Helmet', { [leather]: 2, [strips]: 1 }, armor(10, 2, 25)),
  recipe('Hide Shield', { [leather]: 4, [strips]: 2 }, armor(15, 4, 25)),
  recipe('Leather Armor', { [leather]: 4, [strips]: 3 }, armor(26, 6, 125)),
  recipe('Leather Boots', { [leather]: 2, [strips]: 2 }, armor(7, 2, 25)),
  recipe('Leather Bracers', { [leather]: 1, [strips]: 2 }, armor(7, 2, 25)),
  recipe('Leather Helmet', { [leather]: 2, [strips]: 1 }, armor(12, 2, 60)),
  recipe('Dwarven Dagger', { [dwarven]: 1, [iron]: 1, [steel]: 1, [strips]: 1 }, weapon(7, 3.5, 55)),
  recipe('Dwarven Sword', { [dwarven]: 2, [iron]: 1, [steel]: 1, [strips]: 1 }, weapon(10, 12, 135)),
  recipe('Dwarven Bow', { [dwarven]: 2, [iron]: 1 }, weapon(12, 10, 270)),
  recipe('Dwarven Armor', { [dwarven]: 3, [iron]: 1, [steel]: 1, [strips]: 3 }, armor(34, 45, 400)),
  recipe('Dwarven Helmet', { [dwarven]: 2, [iron]: 1, [steel]: 1, [strips]: 2 }, armor(18, 12, 200)),
  recipe('Elven Dagger', { [moonstone]: 1, [iron]: 1, [quicksilver]: 1, [strips]: 1 }, weapon(8, 4, 95)),
  recipe('Elven Sword', { [moonstone]: 1, [iron]: 1, [quicksilver]: 1, [strips]: 1 }, weapon(11, 13, 235)),
  recipe('Elven Bow', { [moonstone]: 2, [quicksilver]: 1 }, weapon(13, 12, 470)),
  recipe('Elven Armor', { [moonstone]: 4, [iron]: 1, [leather]: 1, [strips]: 3 }, armor(29, 4, 225)),
  recipe('Gold Ring', { [gold]: 1 }, armor(0, 0.25, 75), 2),
  recipe('Gold Necklace', { [gold]: 1 }, armor(0, 0.5, 120)),
  recipe('Gold Diamond Ring', { [gold]: 1, Diamond: 1 }, armor(0, 0.25, 900)),
  recipe('Gold Sapphire Ring', { [gold]: 1, Sapphire: 1 }, armor(0, 0.25, 500)),
  recipe('Silver Ring', { [silver]: 1 }, armor(0, 0.25, 30), 2),
  recipe('Silver Necklace', { [silver]: 1 }, armor(0, 0.5, 60)),
  recipe('Silver Amethyst Ring', { [silver]: 1, Amethyst: 1 }, armor(0, 0.25, 180)),
  recipe('Silver Garnet Ring', { [silver]: 1, Garnet: 1 }, armor(0, 0.25, 160)),
  recipe('Iron Arrow', { [firewood]: 1, [iron]: 1 }, weapon(8, 0, 1), 24),
  recipe('Steel Arrow', { [firewood]: 1, [steel]: 1 }, weapon(10, 0, 2), 24),
  recipe('Steel Bolt', { [firewood]: 1, [steel]: 1 }, weapon(10, 0, 2), 10),
  recipe('Nails', { [iron]: 1 }, misc(0.1, 1), 10),
  recipe('Iron Fittings', { [iron]: 1 }, misc(1, 1)),
  recipe('Hinge', { [iron]: 1 }, misc(0.5, 1), 2),
  recipe('Lock', { [iron]: 1, [corundum]: 1 }, misc(0.5, 1)),
];

// What the game files each recipe under at a forge, as it numbers its materials
// (ConstructibleObjectMenu::FilterFlags): 1 Hide, 3 Iron, 6 Steel, 7 Leather, 8 Dwarven, 9 Elven, 16 Jewelry,
// 17 what is neither (the Hearthfire fittings, a smelter's ingots). Guessed from the names here.
const materialOf = (text) =>
  /^(Gold|Silver)\b/.test(text) ? 16
  : /^(Nails|Iron Fittings|Hinge|Lock)$/.test(text) ? 17
  : /^(Banded )?Iron\b/.test(text) ? 3
  : /^Steel\b/.test(text) ? 6
  : /^Hide\b/.test(text) ? 1
  : /^Leather\b/.test(text) ? 7
  : /^Dwarven\b/.test(text) ? 8
  : /^Elven\b/.test(text) ? 9
  : undefined;
for (const one of forge) one.material = materialOf(one.text);

const typical = {
  label: 'At a forge, mid-game: steel, dwarven and elven',
  data: {
    bench: 'createObject',
    title: 'Blacksmith Forge',
    buttons: ['Craft', 'Exit', '', ''],
    needsTitle: 'Requires',
    skill: { name: 'Smithing', level: 42, progress: 35 },
    carry: { weight: 142.5, max: 300 },
    gold: 2380,
    pack: { [iron]: 9, [steel]: 6, [strips]: 14, [leather]: 5, [corundum]: 2, [dwarven]: 7, [moonstone]: 1, [gold]: 1, [silver]: 2, [firewood]: 6, Garnet: 2, Amethyst: 1 },
    recipes: forge,
    arrives: { pack: { [quicksilver]: 2, [moonstone]: 3 } },
  },
};

// A smelter: ore to ingots, all of it filed under one material, and nothing learned by it.
const smelter = [
  recipe('Corundum Ingot', { 'Corundum Ore': 2 }, misc(1, 40)),
  recipe('Dwarven Metal Ingot', { 'Large Decorative Dwemer Strut': 1 }, misc(1, 30), 3),
  recipe('Dwarven Metal Ingot', { 'Bent Dwemer Scrap Metal': 1 }, misc(1, 30), 2),
  recipe('Ebony Ingot', { 'Ebony Ore': 2 }, misc(1, 150)),
  recipe('Gold Ingot', { 'Gold Ore': 2 }, misc(1, 100)),
  recipe('Iron Ingot', { 'Iron Ore': 1 }, misc(1, 7)),
  recipe('Malachite Ingot', { 'Malachite Ore': 2 }, misc(1, 100)),
  recipe('Moonstone Ingot', { 'Moonstone Ore': 2 }, misc(1, 75)),
  recipe('Orichalcum Ingot', { 'Orichalcum Ore': 2 }, misc(1, 45)),
  recipe('Quicksilver Ingot', { 'Quicksilver Ore': 2 }, misc(1, 60)),
  recipe('Silver Ingot', { 'Silver Ore': 2 }, misc(1, 50)),
  recipe('Steel Ingot', { [iron]: 1, 'Corundum Ore': 1 }, misc(1, 20)),
];
for (const one of smelter) one.material = 17;

const smelting = {
  label: 'At a smelter: ore to ingots, under one material, no skill trained',
  data: {
    bench: 'createObject',
    title: 'Smelter',
    buttons: ['Craft', 'Exit', '', ''],
    needsTitle: 'Requires',
    carry: { weight: 286, max: 300 },
    gold: 1566,
    pack: { 'Corundum Ore': 3, 'Iron Ore': 7, 'Large Decorative Dwemer Strut': 2, 'Bent Dwemer Scrap Metal': 1, 'Gold Ore': 1, 'Moonstone Ore': 4, [iron]: 2 },
    recipes: smelter,
    arrives: { pack: { 'Ebony Ore': 4 } },
  },
};

const temper = (text, material, card, reach = 1, quality = 0) => ({ text, quality, reach, needs: needs({ [material]: 1 }), card: { name: text, ...card } });

const tempering = {
  label: 'At a grindstone: the weapons carried, some already improved',
  data: {
    bench: 'smithingWeapon',
    title: 'Grindstone',
    buttons: ['Improve', 'Exit', '', ''],
    needsTitle: 'Requires',
    skill: { name: 'Smithing', level: 42, progress: 35 },
    carry: { weight: 142.5, max: 300 },
    gold: 2380,
    pack: { [iron]: 3, [steel]: 2, [dwarven]: 4, 'Orichalcum Ingot': 1, 'Refined Malachite': 1 },
    improvable: [
      temper('Steel Sword', steel, weapon(8, 10, 45), 2),
      temper('Steel Greatsword', steel, weapon(17, 17, 90), 2, 1),
      temper('Skyforge Steel Sword', steel, weapon(11, 10, 70), 2, 2),
      temper('Iron Dagger', iron, weapon(4, 2, 10)),
      temper('Iron War Axe', iron, weapon(8, 11, 30)),
      temper('Hunting Bow', steel, weapon(7, 7, 50), 2),
      temper('Imperial Sword', steel, weapon(8, 10, 23), 2),
      temper('Ancient Nord Sword', steel, weapon(8, 12, 13), 2),
      temper('Dwarven War Axe', dwarven, weapon(11, 14, 165), 2),
      temper('Dwarven Bow', dwarven, weapon(12, 10, 270), 2),
      temper('Elven Dagger', moonstone, weapon(8, 4, 95), 2),
      temper('Elven Bow', moonstone, weapon(13, 12, 470), 2),
      temper('Orcish Mace', 'Orichalcum Ingot', weapon(12, 15, 105)),
      temper('Glass Dagger', 'Refined Malachite', weapon(9, 4.5, 165)),
      temper('Steel Sword of Embers', steel, { ...weapon(8, 10, 142), effects: 'Burns the target for 5 points. Targets on fire take extra damage.' }, 0),
      temper('Axe of Whiterun', steel, { ...weapon(11, 13, 444), effects: 'Target takes 12 points of frost damage to Health and Stamina.' }, 0),
    ],
    arrives: { pack: { [moonstone]: 2, [steel]: 3 } },
  },
};

// The game's alchemy effects, each with its description as the game words it (<mag> and <dur> stand for the
// numbers), what one ingredient gives of it and whether it harms.
const effect = (description, magnitude, duration, hostile = false) => ({ description, magnitude, duration, hostile });
const effects = {};
for (const stat of ['Health', 'Magicka', 'Stamina']) {
  effects[`Restore ${stat}`] = effect(`Restore <mag> points of ${stat}.`, 5, 0);
  effects[`Fortify ${stat}`] = effect(`${stat} is increased by <mag> points for <dur> seconds.`, 4, 60);
  effects[`Regenerate ${stat}`] = effect(`${stat} regenerates <mag>% faster for <dur> seconds.`, 5, 300);
  effects[`Damage ${stat}`] = effect(stat === 'Health' ? 'Causes <mag> points of poison damage.' : `Drains the target's ${stat} by <mag> points.`, 3, 0, true);
  effects[`Ravage ${stat}`] = effect(`Concentrated poison damages maximum ${stat.toLowerCase()} by <mag> points.`, 2, 10, true);
  effects[`Lingering Damage ${stat}`] = effect(`Drain the target's ${stat} by <mag> points per second for <dur> seconds.`, 1, 10, true);
}
for (const stat of ['Magicka', 'Stamina']) {
  effects[`Damage ${stat} Regen`] = effect(`Decrease the target's ${stat} regeneration by <mag>% for <dur> seconds.`, 100, 5, true);
}
for (const [school, words] of Object.entries({
  Conjuration: 'Conjurations spells last <mag>% longer for <dur> seconds.',
  Destruction: 'Destruction spells are <mag>% stronger for <dur> seconds.',
  Restoration: 'Restoration spells are <mag>% stronger for <dur> seconds.',
  Illusion: 'Illusion spells are <mag>% stronger for <dur> seconds.',
  Enchanting: 'For <dur> seconds, items are enchanted <mag>% stronger.',
  Smithing: 'For <dur> seconds, weapon and armor improving is <mag>% better.',
  'One-handed': 'One-handed weapons do <mag>% more damage for <dur> seconds.',
  'Two-handed': 'Two-handed weapons do <mag>% more damage for <dur> seconds.',
  Marksman: 'Bows do <mag>% more damage for <dur> seconds.',
  Block: 'Blocking absorbs <mag>% more damage for <dur> seconds.',
  'Heavy Armor': 'Increases Heavy Armor skill by <mag> points for <dur> seconds.',
  'Light Armor': 'Increases Light Armor skill by <mag> points for <dur> seconds.',
  Sneak: 'You are <mag>% harder to detect for <dur> seconds.',
  Lockpicking: 'Lockpicking is <mag>% easier for <dur> seconds.',
  Pickpocket: 'Pickpocketing is <mag>% easier for <dur> seconds.',
  Barter: 'You haggle for <mag>% better prices for <dur> seconds.',
  'Carry Weight': 'Carrying capacity increases by <mag> for <dur> seconds.',
})) {
  effects[`Fortify ${school}`] = effect(words, 4, school === 'Carry Weight' ? 300 : 60);
}
for (const kind of ['Fire', 'Frost', 'Shock', 'Magic', 'Poison']) {
  effects[`Resist ${kind}`] = effect(`Resist <mag>% of ${kind.toLowerCase()}${kind === 'Magic' || kind === 'Poison' ? '' : ' damage'} for <dur> seconds.`, 3, 60);
  effects[`Weakness to ${kind}`] = effect(`Target is <mag>% weaker to ${kind.toLowerCase()}${kind === 'Magic' || kind === 'Poison' ? '' : ' damage'} for <dur> seconds.`, 3, 30, true);
}
effects['Cure Disease'] = effect('Cures all diseases.', 0, 0);
effects.Invisibility = effect('Invisibility for <dur> seconds.', 0, 4);
effects.Waterbreathing = effect('Can breathe underwater for <dur> seconds.', 0, 5);
effects.Paralysis = effect('Target is paralyzed for <dur> seconds.', 0, 1, true);
effects.Slow = effect('Target moves at 50% speed for <dur> seconds.', 0, 5, true);
effects.Frenzy = effect('Creatures and people up to level <mag> will attack anything nearby for <dur> seconds.', 1, 10, true);
effects.Fear = effect('Creatures and people up to level <mag> flee from combat for <dur> seconds.', 1, 30, true);

// known: which of the four effects the player has found, as '1' and '0'.
const ingredient = (text, count, weight, value, names, known = '1000') => ({ text, count, weight, value, effects: names, known: [...known].map((mark) => mark === '1') });

const shelf = [
  ingredient('Blue Mountain Flower', 7, 0.1, 2, ['Restore Health', 'Fortify Conjuration', 'Fortify Health', 'Damage Magicka Regen'], '1010'),
  ingredient('Wheat', 5, 0.1, 5, ['Restore Health', 'Fortify Health', 'Damage Stamina Regen', 'Lingering Damage Magicka'], '1100'),
  ingredient('Red Mountain Flower', 4, 0.1, 2, ['Restore Magicka', 'Ravage Magicka', 'Fortify Magicka', 'Damage Health'], '1000'),
  ingredient('Purple Mountain Flower', 6, 0.1, 2, ['Restore Stamina', 'Fortify Sneak', 'Lingering Damage Magicka', 'Resist Frost'], '1001'),
  ingredient('Lavender', 9, 0.1, 1, ['Resist Magic', 'Fortify Stamina', 'Ravage Magicka', 'Fortify Conjuration'], '1000'),
  ingredient('Blue Butterfly Wing', 2, 0.1, 2, ['Damage Stamina', 'Fortify Conjuration', 'Damage Magicka Regen', 'Fortify Enchanting'], '1001'),
  ingredient('Butterfly Wing', 3, 0.1, 3, ['Restore Health', 'Fortify Barter', 'Lingering Damage Stamina', 'Damage Magicka'], '1100'),
  ingredient('Garlic', 4, 0.25, 1, ['Resist Poison', 'Fortify Stamina', 'Regenerate Magicka', 'Regenerate Health'], '1010'),
  ingredient('Salt Pile', 11, 0.2, 2, ['Weakness to Magic', 'Fortify Restoration', 'Slow', 'Regenerate Magicka'], '1000'),
  ingredient('Deathbell', 3, 0.1, 4, ['Damage Health', 'Ravage Stamina', 'Slow', 'Weakness to Poison'], '1010'),
  ingredient('Nightshade', 2, 0.1, 8, ['Damage Health', 'Damage Magicka Regen', 'Lingering Damage Stamina', 'Fortify Destruction'], '1000'),
  ingredient('Imp Stool', 5, 0.3, 0, ['Damage Health', 'Lingering Damage Health', 'Paralysis', 'Restore Health'], '1001'),
  ingredient('Canis Root', 2, 0.1, 5, ['Damage Stamina', 'Fortify One-handed', 'Fortify Marksman', 'Paralysis'], '0000'),
  ingredient('Mora Tapinella', 3, 0.25, 4, ['Restore Magicka', 'Lingering Damage Health', 'Regenerate Stamina', 'Fortify Illusion'], '1000'),
  ingredient("Giant's Toe", 1, 1, 20, ['Damage Stamina', 'Fortify Health', 'Fortify Carry Weight', 'Damage Stamina Regen'], '0100'),
  ingredient('Snowberries', 8, 0.1, 4, ['Resist Fire', 'Fortify Enchanting', 'Resist Frost', 'Resist Shock'], '1010'),
  ingredient('Thistle Branch', 6, 0.1, 1, ['Resist Frost', 'Ravage Stamina', 'Resist Poison', 'Fortify Heavy Armor'], '1000'),
  ingredient('Tundra Cotton', 5, 0.1, 1, ['Resist Magic', 'Fortify Magicka', 'Fortify Block', 'Fortify Barter'], '1000'),
  ingredient('Hanging Moss', 4, 0.25, 1, ['Damage Magicka', 'Fortify Health', 'Damage Magicka Regen', 'Fortify One-handed'], '1100'),
  ingredient('Luna Moth Wing', 2, 0.1, 5, ['Damage Magicka', 'Fortify Light Armor', 'Regenerate Health', 'Invisibility'], '1000'),
  ingredient('Vampire Dust', 1, 0.2, 25, ['Invisibility', 'Restore Magicka', 'Regenerate Health', 'Cure Disease'], '0000'),
  ingredient('Chaurus Eggs', 6, 0.2, 10, ['Weakness to Poison', 'Fortify Stamina', 'Damage Magicka', 'Invisibility'], '1000'),
  ingredient('Glowing Mushroom', 7, 0.2, 5, ['Resist Shock', 'Fortify Destruction', 'Fortify Smithing', 'Fortify Health'], '1010'),
  ingredient('Blisterwort', 4, 0.2, 12, ['Damage Stamina', 'Frenzy', 'Restore Health', 'Fortify Smithing'], '1011'),
  ingredient('Sabre Cat Tooth', 2, 0.1, 2, ['Restore Stamina', 'Fortify Heavy Armor', 'Fortify Smithing', 'Weakness to Poison'], '1000'),
  ingredient('Bear Claws', 3, 0.1, 2, ['Restore Stamina', 'Fortify Health', 'Fortify One-handed', 'Damage Magicka Regen'], '1000'),
  ingredient("Dragon's Tongue", 2, 0.1, 5, ['Resist Fire', 'Fortify Barter', 'Fortify Illusion', 'Fortify Two-handed'], '1100'),
  ingredient('Skeever Tail', 4, 0.2, 3, ['Damage Stamina Regen', 'Ravage Health', 'Damage Health', 'Fortify Light Armor'], '1000'),
  ingredient('Slaughterfish Egg', 5, 0.2, 3, ['Resist Poison', 'Fortify Pickpocket', 'Lingering Damage Health', 'Fortify Stamina'], '1000'),
  ingredient('Nordic Barnacle', 3, 0.2, 5, ['Damage Magicka', 'Waterbreathing', 'Regenerate Health', 'Fortify Pickpocket'], '1100'),
  ingredient('Ectoplasm', 2, 0.1, 25, ['Restore Magicka', 'Fortify Destruction', 'Fortify Magicka', 'Damage Health'], '1000'),
  ingredient('Bone Meal', 6, 0.5, 5, ['Damage Stamina', 'Resist Fire', 'Fortify Conjuration', 'Ravage Stamina'], '1000'),
  ingredient('Frost Mirriam', 3, 0.1, 1, ['Resist Frost', 'Fortify Sneak', 'Ravage Magicka', 'Damage Stamina Regen'], '1100'),
  ingredient('Elves Ear', 2, 0.1, 10, ['Restore Magicka', 'Fortify Marksman', 'Weakness to Frost', 'Resist Fire'], '1000'),
  ingredient('Jazbay Grapes', 4, 0.2, 1, ['Weakness to Magic', 'Fortify Magicka', 'Regenerate Magicka', 'Ravage Health'], '1000'),
  ingredient('Nirnroot', 1, 0.2, 10, ['Damage Health', 'Damage Stamina', 'Invisibility', 'Resist Magic'], '0000'),
  ingredient('Honeycomb', 2, 1, 5, ['Restore Stamina', 'Fortify Block', 'Fortify Light Armor', 'Ravage Stamina'], '1000'),
  ingredient('Fly Amanita', 5, 0.1, 2, ['Resist Fire', 'Fortify Two-handed', 'Frenzy', 'Regenerate Stamina'], '1000'),
  ingredient('Charred Skeever Hide', 2, 0.5, 1, ['Restore Stamina', 'Cure Disease', 'Resist Poison', 'Restore Health'], '1101'),
  ingredient('Rock Warbler Egg', 3, 0.5, 2, ['Restore Health', 'Fortify One-handed', 'Damage Stamina', 'Weakness to Magic'], '1000'),
];

const alchemyButtons = ['Select', 'Exit', 'Clear', 'Craft'];

const alchemy = {
  label: 'At an alchemy lab: forty ingredients, half their effects found',
  data: {
    bench: 'alchemy',
    title: 'Alchemy Lab',
    buttons: alchemyButtons,
    skill: { name: 'Alchemy', level: 36, progress: 60 },
    carry: { weight: 88.4, max: 300 },
    gold: 940,
    effects,
    ingredients: shelf,
    arrives: { ingredients: [ingredient('Blue Mountain Flower', 3, 0.1, 2, []), ingredient('Daedra Heart', 1, 0.5, 250, ['Restore Health', 'Damage Stamina Regen', 'Damage Magicka', 'Fear'], '0000')] },
  },
};

// An enchantment: what it goes on, the game's words for it (<mag> stands for its strength) and its strength
// from a grand soul with no skill. known false: still to be learned by taking it off something.
const enchantment = (text, on, description, magnitude, known = true) => ({ text, on, description, magnitude, ...(known ? {} : { known: false }) });
const enchantments = [
  enchantment('Fire Damage', 'weapon', 'Burns the target for <mag> points. Targets on fire take extra damage.', 12),
  enchantment('Frost Damage', 'weapon', 'Target takes <mag> points of frost damage to Health and Stamina.', 12),
  enchantment('Absorb Health', 'weapon', 'Absorb <mag> points of health.', 9),
  enchantment('Soul Trap', 'weapon', 'If target dies within <mag> seconds, fills a soul gem.', 6),
  enchantment('Fortify One-handed', 'armor', 'One-handed attacks do <mag>% more damage.', 24),
  enchantment('Fortify Health', 'armor', 'Increases your Health by <mag> points.', 37),
  enchantment('Fortify Carry Weight', 'armor', 'Carrying capacity increased by <mag> points.', 30),
  enchantment('Resist Fire', 'armor', 'Increases Fire Resistance by <mag>%.', 30),
  enchantment('Fortify Smithing', 'armor', 'Weapons and armor can be improved <mag>% better.', 15),
  enchantment('Muffle', 'armor', 'Wearer is muffled and moves silently.', 1),
  enchantment('Shock Damage', 'weapon', 'Target takes <mag> points of shock damage, and half as much Magicka damage.', 12, false),
  enchantment('Fear', 'weapon', 'Creatures and people up to level <mag> flee from combat for 30 seconds.', 10, false),
  enchantment('Fortify Sneak', 'armor', 'Sneaking is <mag>% better.', 24, false),
  enchantment('Fortify Alteration', 'armor', 'Alteration spells cost <mag>% less to cast.', 15, false),
  enchantment('Resist Frost', 'armor', 'Increases Frost Resistance by <mag>%.', 30, false),
];

// What the player carries that an enchanter lists. With an enchantment: to take it off and learn it.
const piece = (text, on, card, more = {}) => ({ text, on, card: { name: text, ...card }, ...more });
const soulGem = (text, soul, count, value) => ({ text, soul, count, card: { type: 12, name: text, soulLVL: ['', 'Petty', 'Lesser', 'Common', 'Greater', 'Grand'][soul], weight: 0.1 * soul + 0.1, value } });

const enchanting = {
  label: 'At an arcane enchanter: ten enchantments known, five to learn',
  data: {
    bench: 'enchanting',
    title: 'Arcane Enchanter',
    buttons: ['Select', 'Exit', 'Rename Item', 'Craft'],
    skill: { name: 'Enchanting', level: 38, progress: 10 },
    carry: { weight: 201, max: 300 },
    gold: 3105,
    enchantmentsAllowed: 1,
    enchantments,
    gear: [
      piece('Iron War Axe of Sparks', 'weapon', { ...weapon(8, 11, 68), effects: 'Target takes 5 points of shock damage, and half as much Magicka damage.' }, { enchantment: 'Shock Damage' }),
      piece('Steel Dagger of Fear', 'weapon', { ...weapon(5, 2.5, 177), effects: 'Creatures and people up to level 7 flee from combat for 30 seconds.' }, { enchantment: 'Fear' }),
      piece('Hide Boots of Minor Sneaking', 'armor', { ...armor(5, 1, 109), effects: 'Sneaking is 15% better.' }, { enchantment: 'Fortify Sneak' }),
      piece('Ring of Minor Alteration', 'armor', { ...armor(0, 0.25, 205), effects: 'Alteration spells cost 12% less to cast.' }, { enchantment: 'Fortify Alteration' }),
      piece('Necklace of Resist Frost', 'armor', { ...armor(0, 0.5, 407), effects: 'Increases Frost Resistance by 30%.' }, { enchantment: 'Resist Frost', count: 2 }),
      piece('Steel Sword of Embers', 'weapon', { ...weapon(8, 10, 142), effects: 'Burns the target for 5 points. Targets on fire take extra damage.' }, { enchantment: 'Fire Damage' }),
      piece('Steel Sword', 'weapon', weapon(8, 10, 45)),
      piece('Elven Dagger', 'weapon', weapon(8, 4, 95)),
      piece('Dwarven Bow', 'weapon', weapon(12, 10, 270)),
      piece('Iron Mace', 'weapon', weapon(9, 13, 35)),
      piece('Steel Armor', 'armor', armor(31, 35, 275)),
      piece('Leather Boots', 'armor', armor(7, 2, 25)),
      piece('Leather Bracers', 'armor', armor(7, 2, 25)),
      piece('Iron Helmet', 'armor', armor(15, 5, 60)),
      piece('Hide Shield', 'armor', armor(15, 4, 25)),
      piece('Gold Ring', 'armor', armor(0, 0.25, 75), { count: 2 }),
      piece('Silver Necklace', 'armor', armor(0, 0.5, 60)),
    ],
    soulGems: [
      soulGem('Petty Soul Gem (Petty)', 1, 3, 40),
      soulGem('Lesser Soul Gem (Lesser)', 2, 2, 80),
      soulGem('Common Soul Gem (Common)', 3, 1, 150),
      soulGem('Greater Soul Gem (Common)', 3, 1, 250),
      soulGem('Grand Soul Gem (Grand)', 5, 1, 500),
      soulGem('Black Soul Gem (Grand)', 5, 1, 750),
    ],
    arrives: { soulGems: [soulGem('Grand Soul Gem (Grand)', 5, 2, 500)], gear: [piece('Glass Sword', 'weapon', weapon(12, 14, 410))] },
  },
};

const salt = 'Salt Pile';
const cooking = [
  recipe('Apple Cabbage Stew', { Cabbage: 1, 'Red Apple': 1, [salt]: 1 }, food('Restore 10 points of Health. Restore 15 points of Stamina.', 0.5, 8)),
  recipe('Baked Potatoes', { Potato: 1 }, food('Restore 5 points of Health.', 0.1, 2)),
  recipe('Beef Stew', { 'Raw Beef': 1, [salt]: 1, Carrot: 1, Garlic: 1 }, food('Increase Stamina by 25 points for 720 seconds. Restore 2 points of Stamina per second for 720 seconds.', 0.5, 8)),
  recipe('Cabbage Soup', { Cabbage: 1, [salt]: 1 }, food('Restore 10 points of Health. Restore 10 points of Stamina.', 0.5, 5)),
  recipe('Cooked Beef', { 'Raw Beef': 1, [salt]: 1 }, food('Restore 10 points of Health.', 0.5, 5)),
  recipe('Elsweyr Fondue', { Ale: 1, 'Eidar Cheese Wheel': 1, 'Moon Sugar': 1 }, food('Increase Magicka by 100 points for 720 seconds. Magicka regenerates 25% faster for 720 seconds.', 0.5, 5)),
  recipe('Grilled Chicken Breast', { 'Chicken Breast': 1, [salt]: 1 }, food('Restore 5 points of Health.', 0.2, 4)),
  recipe('Grilled Leeks', { Leek: 1 }, food('Restore 6 points of Health.', 0.1, 2)),
  recipe('Horker Loaf', { 'Horker Meat': 1, [salt]: 1 }, food('Restore 10 points of Health.', 1, 4)),
  recipe('Horker Stew', { 'Horker Meat': 1, Lavender: 1, Tomato: 1, Garlic: 1 }, food('Restore 15 points of Stamina. Restore 1 point of Health per second for 720 seconds.', 0.5, 8)),
  recipe('Horse Haunch', { 'Horse Meat': 1, [salt]: 1 }, food('Restore 10 points of Health.', 2, 4)),
  recipe('Leg of Goat Roast', { 'Leg of Goat': 1, [salt]: 1 }, food('Restore 10 points of Health.', 1, 4)),
  recipe('Mammoth Steak', { 'Mammoth Snout': 1, [salt]: 1 }, food('Restore 10 points of Health.', 2, 8)),
  recipe('Pheasant Roast', { 'Pheasant Breast': 1, [salt]: 1 }, food('Restore 5 points of Health.', 0.2, 4)),
  recipe('Rabbit Haunch', { 'Raw Rabbit Leg': 1, [salt]: 1 }, food('Restore 5 points of Health.', 0.1, 3)),
  recipe('Salmon Steak', { 'Salmon Meat': 1 }, food('Restore 5 points of Health.', 0.1, 4)),
  recipe('Tomato Soup', { Tomato: 1, Leek: 1, Garlic: 1, [salt]: 1 }, food('Restore 10 points of Health. Restore 10 points of Stamina.', 0.5, 5)),
  recipe('Vegetable Soup', { Cabbage: 1, Potato: 1, Leek: 1, Tomato: 1 }, food('Restore 1 point of Health per second for 720 seconds. Restore 1 point of Stamina per second for 720 seconds.', 0.5, 5)),
  recipe('Venison Chop', { Venison: 1, [salt]: 1 }, food('Restore 5 points of Health.', 2, 5)),
  recipe('Venison Stew', { Venison: 1, [salt]: 1, Potato: 1, Leek: 1 }, food('Restore 15 points of Stamina. Restore 1 point of Health per second for 720 seconds. Restore 1 point of Stamina per second for 720 seconds.', 0.5, 8)),
];

const lacking = {
  label: 'A cooking pot and nothing to cook with: every recipe is off',
  data: {
    bench: 'createObject',
    title: 'Cooking Pot',
    buttons: ['Cook', 'Exit', '', ''],
    needsTitle: 'Requires',
    carry: { weight: 64, max: 300 },
    gold: 12,
    pack: { Garlic: 1 },
    recipes: cooking,
    arrives: { pack: { [salt]: 3, Venison: 2, Potato: 1, Leek: 1 } },
  },
};

const empty = {
  label: 'No recipes at all; the game gave no title, no button names and no card',
  data: {
    bench: 'createObject',
    arrives: { pack: { [iron]: 1 } },
  },
};

const emptyAlchemy = {
  label: 'An alchemy lab with no ingredients carried',
  data: {
    bench: 'alchemy',
    title: 'Alchemy Lab',
    buttons: alchemyButtons,
    skill: { name: 'Alchemy', level: 15, progress: 0 },
    effects,
    ingredients: [],
    arrives: { ingredients: [shelf[0], shelf[1]] },
  },
};

const emptyEnchanting = {
  label: 'An enchanter with no enchantment known, nothing to enchant and no soul gem',
  data: {
    bench: 'enchanting',
    title: 'Arcane Enchanter',
    buttons: ['Select', 'Exit', 'Rename Item', 'Craft'],
    skill: { name: 'Enchanting', level: 15, progress: 0 },
    enchantments: enchantments.map((one) => ({ ...one, known: false })),
    gear: [],
    soulGems: [],
    arrives: { soulGems: [soulGem('Petty Soul Gem (Petty)', 1, 1, 40)], gear: [piece('Iron Dagger', 'weapon', weapon(4, 2, 10))] },
  },
};

// The stress scenarios: a heavily modded game.

const mods = [
  'Immersive Armors', 'Heavy Armory', 'Legacy of the Dragonborn', 'Complete Crafting Overhaul Remastered', 'Bandolier - Bags and Pouches',
  'Cloaks of Skyrim', 'Ars Metallica', 'Skyforge Weapons', 'Lore Weapon Expansion', 'Royal Armory',
];
const metals = [
  'Iron', 'Steel', 'Dwarven', 'Elven', 'Orcish', 'Ebony', 'Glass', 'Daedric', 'Dragonbone', 'Stalhrim', 'Nordic Carved', 'Chitin', 'Bonemold',
  'Silver', 'Skyforge Steel', 'Ancient Nord',
];
const arms = [
  'Dagger', 'Sword', 'War Axe', 'Mace', 'Greatsword', 'Battleaxe', 'Warhammer', 'Bow', 'Crossbow', 'Halberd', 'Spear', 'Quarterstaff', 'Glaive',
  'Rapier', 'Scimitar', 'Katana', 'Tanto', 'Hatchet', 'Club', 'Maul', 'Arrow', 'Bolt', 'Throwing Knife', 'Pike',
];
const wear = [
  'Armor', 'Boots', 'Gauntlets', 'Helmet', 'Shield', 'Cuirass', 'Pauldrons', 'Greaves', 'Bracers', 'Hood', 'Cloak', 'Circlet', 'Bandolier',
  'Scaled Armor', 'Plate Armor', 'Kite Shield',
];
const materials = [
  iron, steel, strips, leather, corundum, dwarven, moonstone, quicksilver, gold, silver, firewood, 'Ebony Ingot', 'Orichalcum Ingot',
  'Refined Malachite', 'Dragon Bone', 'Dragon Scales', 'Daedra Heart', 'Stalhrim', 'Chitin Plate', 'Bone Meal', 'Netch Leather', 'Linen Wrap',
  'Charcoal', 'Flawless Ruby', 'Void Salts', 'Chaurus Chitin', 'Wolf Pelt', 'Tundra Cotton',
];

// The game's number for each metal's material; Skyforge Steel is a mod's own (one of the game's eight spare).
const metalMaterials = [3, 6, 8, 9, 11, 12, 13, 15, 14, 29, 28, 27, 26, 16, 18, 2];

const markup = (number) => `<font face='$EverywhereMediumFont' size='20' color='#FFFFFF'>${number}</font>`;

const modded = [];
for (const [m, metal] of metals.entries()) {
  for (const [p, part] of [...arms, ...wear].entries()) {
    const i = m * 40 + p;
    const armed = p < arms.length;
    let text = `${metal} ${part}`;
    if (i % 7 === 3) text = `[${mods[i % mods.length]}] ${text}`;
    if (i % 37 === 11) text += ' of the Eternal Wanderer Who Walked the Seven Thousand Steps to High Hrothgar in the Dead of Midwinter and Came Down Again';
    const kinds = i % 25 === 9 ? 8 + (i % 5) : 1 + (i % 4);
    const wanted = {};
    for (let k = 0; k < kinds; k++) wanted[materials[(i + k * 5) % materials.length]] = 1 + ((i + k) % 5);
    const made = part === 'Arrow' || part === 'Bolt' ? 24 : part === 'Throwing Knife' ? 6 : 0;
    const card = armed ? weapon(4 + m * 2 + (p % 9), 2 + (p % 20) + 0.5 * (i % 2), 10 + i * 7) : armor(10 + m * 3 + (p % 7), 1 + (p % 30), 25 + i * 11);
    if (i % 11 === 5) card.effects = `Burns the target for ${markup(5 + m)} points. Targets on fire take extra damage for ${markup(3)} seconds.`;
    modded.push({ ...recipe(text, wanted, card, made), material: metalMaterials[m] });
  }
}

// Names and numbers a page must not trip on.
const unkind = [
  recipe('Ætherial Crown of the Dwemer «Kagrenac»', { 'Aetherium Crystal Shard': 4, [dwarven]: 2, 'Flawless Sapphire': 2, [gold]: 2 }, armor(0, 2, 6000)),
  recipe('鋼鉄の剣 (Steel Sword)', { [steel]: 2, [iron]: 1, [strips]: 1 }, weapon(8, 10, 45)),
  recipe('Меч Довакина', { 'Dragon Bone': 1, 'Ebony Ingot': 1, [strips]: 1 }, weapon(15, 19, 1500)),
  recipe('Zweihänder des Jägers – Größe XL', { [steel]: 6, [strips]: 4 }, weapon(21, 22, 180)),
  recipe("<font color='#ff0000'>Crimson</font> Nightingale Blade", { 'Void Salts': 1, 'Ebony Ingot': 2 }, weapon(14, 15, 2248)),
  recipe('$IA_ITEM_NAME_0451', { [iron]: 1 }, misc(1, 1)),
  recipe('  Leading and trailing spaces  ', { [iron]: 1 }, misc(1, 1)),
  recipe('A name\twith a tab\nand a new line', { [iron]: 1 }, misc(1, 1)),
  recipe('&lt;Escaped&gt; &amp; "quoted" \'name\' 100% {0} %s', { [iron]: 1 }, misc(1, 1)),
  recipe('Dragonplate'.repeat(16), { 'Dragon Scales': 3, 'Dragon Bone': 2, [strips]: 3 }, armor(46, 40, 2125)),
  recipe('Nothing needed (a mod left the recipe empty)', {}, misc(0, 0)),
  recipe('Needs none of one and too many of another', { [iron]: 0, 'Dragon Bone': 9999999 }, misc(0.1 + 0.2, 4294967295)),
  recipe('Makes a great many', { [firewood]: 1 }, weapon(8, 0, 1), 5000),
  // Its description is long enough to be cut short beside twelve needs at any UI scale down to .8.
  recipe(
    'Needs every material there is',
    Object.fromEntries(materials.map((name, k) => [name, 1 + (k % 3)])),
    { ...armor(999, 0, 0), effects: `A very long description. ${`Increases armor rating by ${markup(250)} points, and ${markup('15%')} of every blow is turned aside. `.repeat(12)}` },
  ),
];
// The game gave these no name, or no card.
unkind.push({ needs: needs({ [iron]: 1 }), card: weapon(1, 1, 1) });
unkind.push({ text: 'No card and no needs from the game' });

const pack = Object.fromEntries(materials.map((name, k) => [name, [0, 1, 3, 12, 250, 4294967295][k % 6]]));

const stress = {
  label: `A modded forge: ${modded.length + unkind.length} recipes, up to ${materials.length} materials each, long and odd names, game markup`,
  data: {
    bench: 'createObject',
    title: 'Blacksmith Forge of the Companions of Jorrvaskr (Complete Crafting Overhaul Remastered - Skyforge Edition)',
    buttons: ['$Craft', '$Exit', '', ''],
    needsTitle: '$Requires',
    skill: { name: 'Smithing', level: 100, progress: 99.5 },
    carry: { weight: 4294967295, max: 300 },
    gold: 4294967295,
    pack,
    recipes: [...modded, ...unkind],
    arrives: { pack: Object.fromEntries(materials.map((name) => [name, 100])) },
  },
};

const sources = [
  'Glowing', 'Frost', 'Ashen', 'Crimson', 'Pale', 'Withered', 'Ancient', 'Bog', 'Cave', 'Ember', 'Gilded', 'Hollow', 'Ivory', 'Jade', 'Midnight',
  'Netch', 'Old', 'Spriggan', 'Thorned', 'Void',
];
const growths = ['Cap', 'Root', 'Petal', 'Moss', 'Spore', 'Bloom', 'Fang', 'Scale', 'Eye', 'Heart', 'Dust', 'Resin', 'Thistle', 'Lichen', 'Wing', 'Marrow'];
const effectNames = Object.keys(effects);

const grown = [];
for (const [s, source] of sources.entries()) {
  for (const [g, growth] of growths.entries()) {
    const i = s * growths.length + g;
    const names = [0, 1, 2, 3].map((k) => effectNames[(i * 7 + k * (1 + (i % 5))) % effectNames.length]);
    let text = `${source} ${growth}`;
    if (i % 9 === 4) text = `[${mods[i % mods.length]}] ${text}`;
    if (i % 41 === 17) text += ', Gathered by Moonlight from the Northern Slopes of the Throat of the World where the Greybeards Do Not Tread';
    const known = [i % 2 === 0, i % 3 === 0, i % 5 === 0, i % 7 === 0].map((yes) => (yes ? '1' : '0')).join('');
    grown.push(ingredient(text, [1, 2, 5, 13, 99, 1000, 4294967295][i % 7], 0.1 * (1 + (i % 10)), i * 3, names, known));
  }
}
grown.push(
  ingredient("<font color='#00ff00'>Glowing</font> Nirnroot &amp; Sons", 1, 0.2, 10, ['Damage Health', 'Damage Stamina', 'Invisibility', 'Resist Magic'], '1111'),
  ingredient('Two effects only (a mod made it so)', 3, 0.1, 1, ['Restore Health', 'Fortify Health'], '10'),
  ingredient('An effect no mod describes', 2, 0.1, 1, ['Restore Health', 'Summon Sweetroll', 'Fortify Health', 'Fear'], '1111'),
  ingredient('Кровь Дракона 龍の血 «Sang de dragon»', 4, 0.5, 5000, ['Fortify Health', 'Resist Fire', 'Fortify Two-handed', 'Regenerate Stamina'], '1111'),
  ingredient('Fungus'.repeat(30), 1, 0.1, 1, ['Paralysis', 'Slow', 'Frenzy', 'Fear'], '0000'),
);
grown.push({ count: 2, effects: ['Restore Magicka', 'Fortify Magicka', 'Regenerate Magicka', 'Resist Magic'], known: [true, true, true, true] });

const stressAlchemy = {
  label: `A modded alchemy lab: ${grown.length} ingredients, huge counts, long and odd names`,
  data: {
    bench: 'alchemy',
    title: 'Alchemy Lab',
    buttons: ['$Select', '$Exit', '$Clear', '$Craft'],
    skill: { name: 'Alchemy', level: 100, progress: 0 },
    effects: {
      ...effects,
      'Restore Health': effect(`Restore ${markup('<mag>')} points of Health.`, 5, 0),
      'Fortify Health': effect(`Health is increased by ${markup('<mag>')} points for ${markup('<dur>')} seconds.`, 4, 60),
    },
    ingredients: grown,
    arrives: { ingredients: [ingredient('Glowing Cap', 4294967295, 0.1, 0, [])] },
  },
};

const charms = [
  'Fire Damage', 'Frost Damage', 'Shock Damage', 'Absorb Health', 'Absorb Magicka', 'Absorb Stamina', 'Soul Trap', 'Paralyze', 'Banish', 'Turn Undead',
  'Chaos Damage', 'Fiery Soul Trap', 'Huntsman\'s Prowess', 'Silent Moons Enchant', 'Notched Pickaxe', 'Briarheart Geis', 'Stamina Damage', 'Magicka Damage',
  'Fear', 'Ebony Blade Leech',
];
const wards = [
  'Fortify Health', 'Fortify Magicka', 'Fortify Stamina', 'Fortify One-handed', 'Fortify Two-handed', 'Fortify Archery', 'Fortify Block',
  'Fortify Heavy Armor', 'Fortify Light Armor', 'Fortify Sneak', 'Fortify Lockpicking', 'Fortify Pickpocket', 'Fortify Smithing', 'Fortify Alchemy',
  'Fortify Barter', 'Fortify Carry Weight', 'Fortify Alteration', 'Fortify Conjuration', 'Fortify Destruction', 'Fortify Illusion',
  'Fortify Restoration', 'Fortify Healing Rate', 'Fortify Magicka Regen', 'Fortify Stamina Regen', 'Resist Fire', 'Resist Frost', 'Resist Shock',
  'Resist Magic', 'Resist Poison', 'Resist Disease', 'Muffle', 'Waterbreathing',
];
const known = [];
for (const [k, text] of [...charms, ...wards].entries()) {
  const on = k < charms.length ? 'weapon' : 'armor';
  for (const [t, tag] of ['', ' (Summermyst)', ' - Greater'].entries()) {
    const i = k * 3 + t;
    known.push(enchantment(`${text}${tag}`, on, `${text}: ${markup('<mag>')} points, for as long as the wearer or wielder ${i % 4 === 0 ? 'stands in Skyrim, by the grace of the Divines and the leave of the Jarl' : 'lives'}.`, 5 + (i % 40), i % 6 !== 5));
  }
}
known.push(enchantment("<b>Bold</b> &amp; «odd» enchantment 魔法", 'armor', 'No strength at all in its words.', 0));
known.push(enchantment('Enchant'.repeat(25), 'weapon', 'A very long name.', 4294967295));

const carried = [];
for (const [m, metal] of metals.entries()) {
  for (const [p, part] of ['Dagger', 'Sword', 'War Axe', 'Bow', 'Greatsword', 'Armor', 'Boots', 'Gauntlets', 'Helmet', 'Shield', 'Ring', 'Necklace'].entries()) {
    const i = m * 12 + p;
    const on = p < 5 ? 'weapon' : 'armor';
    const from = known.filter((one) => one.on === on);
    const worked = i % 2 === 0 ? from[i % from.length].text : '';
    let text = worked ? `${metal} ${part} of ${worked.replace(/^Fortify /, '')}` : `${metal} ${part}`;
    if (i % 29 === 7) text += ' (Legendary), Once Carried by a Champion of Boethiah Through Every Hold of Skyrim and Back';
    carried.push(piece(text, on, on === 'weapon' ? weapon(5 + m, 3 + p, 20 + i * 9) : armor(5 + m * 2, 1 + p, 20 + i * 13), { ...(worked ? { enchantment: worked } : {}), ...(i % 10 === 0 ? { count: 1 + i } : {}) }));
  }
}
carried.push({ on: 'armor' });

const gems = [];
for (const [s, size] of ['Petty', 'Lesser', 'Common', 'Greater', 'Grand', 'Black'].entries()) {
  for (const [f, filled] of ['Petty', 'Lesser', 'Common', 'Greater', 'Grand'].entries()) {
    if (f > Math.min(s, 4)) continue;
    gems.push(soulGem(`${size} Soul Gem (${filled})`, f + 1, [1, 7, 4294967295][(s + f) % 3], 40 * (s + 1) * (f + 1)));
  }
}
gems.push(soulGem("Azura's Star (Grand)", 5, 1, 1000), soulGem('The Black Star, Bound by Nelacar at the Frozen Hearth in Winterhold, Filled With a Soul Best Not Named (Grand)', 5, 1, 1000));

const stressEnchanting = {
  label: `A modded enchanter: ${carried.length} items, ${known.length} enchantments, ${gems.length} soul gems, two enchantments on an item`,
  data: {
    bench: 'enchanting',
    title: 'Arcane Enchanter',
    buttons: ['$Select', '$Exit', '$Rename Item', '$Craft'],
    skill: { name: 'Enchanting', level: 100, progress: 0 },
    enchantmentsAllowed: 2,
    enchantments: known,
    gear: carried,
    soulGems: gems,
    arrives: { soulGems: [soulGem('Grand Soul Gem (Grand)', 5, 99, 500)] },
  },
};

const fixture = {
  menu: 'crafting',
  invented: true,
  note:
    'Invented data, not captured from the game: written by fixtures/build/crafting.mjs, which is where to change it. ' +
    "The fields of each row's card and the game's button names are from memory of the game's own movie. Replace with a capture in phase 2.",
  scenarios: { typical, smelting, tempering, alchemy, enchanting, lacking, empty, emptyAlchemy, emptyEnchanting, stress, stressAlchemy, stressEnchanting },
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

writeFileSync(fileURLToPath(new URL('../crafting.json', import.meta.url)), `${format(fixture)}\n`);
