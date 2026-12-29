// Writes ../cheats.json, the scenarios of the Cheat Menu: node fixtures/build/cheats.mjs
//
// Invented, not captured from the game. The data is what the plugin's index holds (src/surfaces/cheats/Index.cpp):
// every loaded plugin in load order, full and light, with the items it defines as the contract has an item
// (docs/contracts/cheats.md). The item names are made from word lists, so the lists are as long as a real load
// order's: Skyrim.esm has as many weapons and armor as the contract's example says. Each item has the fields an
// inventory row has (type, art, armorClass, tint, filter), read from what the word lists make of it as the plugin
// reads them from the form. The typical load order has the game's card for the first items of each list, and
// what the player has equipped in hand and on the body. What each field is for is said at the top of
// src/menus/cheats.js.
//
// The same file every run: the only chance is a seeded generator.
import { writeFileSync } from 'node:fs';

const file = new URL('../cheats.json', import.meta.url);

// A seeded generator (mulberry32), so every run writes the same file.
function seeded(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

const round = (n, places = 1) => Math.round(n * 10 ** places) / 10 ** places;

// The game's form types (RE::FormType), the inventory's filter flags, and the kinds of card the game's movie
// draws ("type" on a card), as docs/contracts/items-shared.md has them.
const T = { scroll: 23, armor: 26, book: 27, ingredient: 30, light: 31, misc: 32, weapon: 41, ammo: 42, key: 45, alchemy: 46, soulGem: 52 };
const F = { weapons: 0x2, apparel: 0x4, potions: 0x8, scrolls: 0x10, food: 0x20, ingredients: 0x40, books: 0x80, keys: 0x100, misc: 0x200 };
const C = { armor: 1, weapon: 2, misc: 3, book: 4, food: 5, potion: 6, spell: 7, ingredient: 8, key: 9, soulGem: 12 };

// Each category's form type, filter flag and kind of card. A food is a potion the inventory files as food.
const forms = {
  weapons: [T.weapon, F.weapons, C.weapon],
  armor: [T.armor, F.apparel, C.armor],
  ammo: [T.ammo, F.weapons, C.weapon],
  potions: [T.alchemy, F.potions, C.potion],
  ingredients: [T.ingredient, F.ingredients, C.ingredient],
  scrolls: [T.scroll, F.scrolls, C.spell],
  books: [T.book, F.books, C.book],
  spelltomes: [T.book, F.books, C.book],
  keys: [T.key, F.keys, C.key],
  lights: [T.light, F.misc, C.misc],
  soulgems: [T.soulGem, F.misc, C.soulGem],
  ingots: [T.misc, F.misc, C.misc],
  misc: [T.misc, F.misc, C.misc],
};

// ---- Names ----

const weaponMaterials = ['Iron', 'Steel', 'Orcish', 'Dwarven', 'Elven', 'Glass', 'Ebony', 'Daedric', 'Dragonbone', 'Stalhrim', 'Nordic', 'Silver', 'Ancient Nord', 'Falmer', 'Skyforge Steel', 'Imperial', 'Forsworn', 'Dawnguard'];
const weaponTypes = ['Sword', 'Greatsword', 'War Axe', 'Battleaxe', 'Mace', 'Warhammer', 'Dagger', 'Bow'];
const weaponEnchantments = ['', ' of Burning', ' of Frost', ' of Shocks', ' of Fear', ' of Draining', ' of Banishing', ' of Absorption', ' of Souls', ' of Embers', ' of Chills', ' of Scorching', ' of the Inferno', ' of Freezing', ' of the Blizzard', ' of Sparks', ' of Torture', ' of Gleaning', ' of Harvesting', ' of Depletion', ' of Exhaustion', ' of Weariness', ' of Debilitation', ' of Garnering', ' of Reaping', ' of Immobilizing', ' of Stunning', ' of Annihilating', ' of Dismay', ' of Despair', ' of Malediction', ' of Winnowing', ' of the Vampire', ' of Evoking', ' of Leeching', ' of Consuming', ' of Thunderbolts', ' of Storms', ' of Ice', ' of Cowardice', ' of Siphoning', ' of Enervating', ' of the Sorcerer', ' of Lightning', ' of Terror', ' of Dread', ' of Sapping', ' of Fire', ' of Blizzards', ' of Jolts', ' of Wounding', ' of Paralysis', ' of the Sun', ' of Silence', ' of Lethargy', ' of Hindering', ' of Shocking', ' of Burns', ' of Haunting', ' of Ruin'];
const weaponDamage = { Sword: 7, Greatsword: 15, 'War Axe': 8, Battleaxe: 16, Mace: 9, Warhammer: 18, Dagger: 4, Bow: 6 };
const weaponWeight = { Sword: 9, Greatsword: 17, 'War Axe': 11, Battleaxe: 20, Mace: 13, Warhammer: 21, Dagger: 2, Bow: 5 };
// The icon the plugin names for each kind of weapon (HudArt::ObjectArt).
const weaponArt = { Sword: 'sword', Greatsword: 'greatsword', 'War Axe': 'war-axe', Battleaxe: 'battleaxe', Mace: 'mace', Warhammer: 'warhammer', Dagger: 'dagger', Bow: 'bow' };

const armorMaterials = ['Iron', 'Steel', 'Leather', 'Hide', 'Fur', 'Elven', 'Glass', 'Ebony', 'Daedric', 'Dwarven', 'Orcish', 'Scaled', 'Steel Plate', 'Dragonscale', 'Dragonplate', 'Stormcloak', 'Imperial', 'Studded', 'Banded Iron', 'Chitin', 'Nordic Carved', 'Stalhrim', 'Forsworn', 'Thieves Guild', 'Nightingale', 'Dawnguard'];
const armorParts = ['Armor', 'Helmet', 'Gauntlets', 'Boots', 'Shield', 'Bracers'];
const armorEnchantments = ['', ' of Health', ' of Major Health', ' of Extreme Health', ' of Peerless Health', ' of Magicka', ' of Major Magicka', ' of Stamina', ' of the Knight', ' of the Major Knight', ' of Archery', ' of Major Archery', ' of Peerless Archery', ' of Wielding', ' of Major Wielding', ' of Blocking', ' of Major Blocking', ' of Fire Abatement', ' of Frost Abatement', ' of Shock Abatement', ' of Resist Fire', ' of Resist Frost', ' of Resist Shock', ' of Dampening', ' of Major Dampening', ' of Sneaking', ' of Major Sneaking', ' of Haggling', ' of Eminent Haggling', ' of the Squire', ' of Lockpicking', ' of Recovery', ' of Major Recovery', ' of Strength', ' of Smithing', ' of Major Smithing', ' of Alchemy', ' of Conjuring', ' of Destruction', ' of Alteration', ' of Illusion', ' of Restoration', ' of Peerless Magicka', ' of Eminent Magicka', ' of Lifeblood', ' of Vitality', ' of Respite', ' of Waning Fire', ' of Waning Frost', ' of Waning Shock', ' of Resist Poison', ' of Resist Disease', ' of the Mammoth', ' of Wielding Mastery', ' of the Expert', ' of Plunder', ' of Light Feet', ' of Deft Hands', ' of Pickpocketing', ' of Eminent Sneaking', ' of Extreme Blocking', ' of Extreme Archery', ' of Extreme Wielding', ' of Eminent Archery', ' of the Eminent Knight', ' of the Extreme Knight', ' of Major Stamina', ' of Extreme Stamina', ' of Extreme Magicka', ' of Peerless Stamina', ' of Extreme Recovery', ' of Peerless Recovery', ' of Major Fire Abatement', ' of Major Frost Abatement', ' of Major Shock Abatement'];
const armorRating = { Armor: 26, Helmet: 15, Gauntlets: 10, Boots: 10, Shield: 20, Bracers: 8 };
const armorWeight = { Armor: 30, Helmet: 5, Gauntlets: 5, Boots: 6, Shield: 12, Bracers: 3 };
// Where each part is worn, for its icon, and the materials made as heavy armor: the rest are light.
const armorSlot = { Armor: 'body', Helmet: 'head', Gauntlets: 'hands', Boots: 'feet', Shield: 'shield', Bracers: 'hands' };
const heavyMaterials = ['Iron', 'Steel', 'Dwarven', 'Orcish', 'Ebony', 'Daedric', 'Steel Plate', 'Dragonplate', 'Imperial', 'Banded Iron', 'Nordic Carved', 'Stalhrim', 'Dawnguard'];
// A piece of clothing's icon, by its name.
const clothingArt = (name) =>
  /\bRing\b/.test(name) ? 'ring' : /Necklace|Amulet/.test(name) ? 'amulet' : /Circlet/.test(name) ? 'circlet' : /Boots/.test(name) ? 'armor-clothing-feet' : /Hat\b/.test(name) ? 'armor-clothing-head' : 'armor-clothing-body';
const clothes = ['Fine Clothes', 'Fine Boots', 'Fine Hat', 'Farm Clothes', 'Mage Robes', 'Novice Robes', 'Apprentice Robes', 'Adept Robes', 'Expert Robes', 'Master Robes', 'Hooded Robes', 'Necromancer Robes', 'Monk Robes', 'Blue Dress', 'Red Dress', 'Tavern Clothes', 'Miner\'s Clothes', 'Jester\'s Clothes', 'Radiant Raiment Fine Clothes', 'Gold Ring', 'Silver Ring', 'Gold Necklace', 'Silver Necklace', 'Gold Diamond Necklace', 'Silver Ruby Ring', 'Gold Emerald Ring', 'Silver Sapphire Necklace', 'Circlet', 'Jeweled Gold Circlet', 'Amulet of Talos', 'Amulet of Mara', 'Amulet of Akatosh', 'Amulet of Arkay', 'Amulet of Dibella', 'Amulet of Julianos', 'Amulet of Kynareth', 'Amulet of Stendarr', 'Amulet of Zenithar'];

const arrowMaterials = ['Iron', 'Steel', 'Orcish', 'Dwarven', 'Elven', 'Glass', 'Ebony', 'Daedric', 'Dragonbone', 'Stalhrim', 'Falmer', 'Nordic', 'Forsworn', 'Ancient Nord', 'Dawnguard', 'Riekling'];
const arrowKinds = [' Arrow', ' Bolt'];
const arrowSuffixes = ['', ' of Fire', ' of Ice', ' of Shock', ' (Explosive)'];

const potionWords = ['Potion', 'Draught', 'Philter', 'Elixir', 'Solution', 'Tincture', 'Poison', 'Weak Poison'];
const potionStrengths = ['Minor', 'Plentiful', 'Vigorous', 'Extreme', 'Ultimate'];
const potionEffects = ['Healing', 'Magicka', 'Stamina', 'Fire Resistance', 'Frost Resistance', 'Shock Resistance', 'Strength', 'the Warrior', 'the Knight', 'the Defender', 'Regeneration', 'Lasting Potency', 'True Shot', 'Escape', 'Glibness', 'Haggling', 'Light Feet', 'Keenshot', 'the Healer', 'Blacksmith\'s', 'Enhanced Stamina', 'Resist Poison', 'Plunder', 'Illusion', 'Destruction', 'Conjuring', 'Alteration', 'Restoration', 'Waterbreathing', 'Invisibility'];
const foods = ['Apple Pie', 'Sweetroll', 'Venison Stew', 'Horker Loaf', 'Honey Nut Treat', 'Cabbage Soup', 'Potato Soup', 'Vegetable Soup', 'Beef Stew', 'Elsweyr Fondue', 'Apple Cabbage Stew', 'Clam Chowder', 'Salmon Steak', 'Grilled Chicken Breast', 'Cooked Beef', 'Leg of Goat Roast', 'Mammoth Steak', 'Horker Stew', 'Bread', 'Eidar Cheese Wedge', 'Goat Cheese Wedge', 'Mead', 'Black-Briar Mead', 'Honningbrew Mead', 'Alto Wine', 'Spiced Wine', 'Nord Mead', 'Ale', 'Firebrand Wine', 'Colovian Brandy', 'Skooma', 'Sujamma', 'Matze', 'Flin', 'Shein', 'Garlic Bread', 'Steamed Mudcrab Legs', 'Baked Potatoes', 'Braided Bread', 'Jazbay Crostata', 'Juniper Berry Crostata', 'Snowberry Crostata', 'Lavender Dumpling', 'Mudcrab Legs', 'Chicken Dumpling', 'Potato Bread', 'Venison Chop', 'Horse Haunch', 'Pheasant Roast', 'Dog Meat'];
const ingredients = ['Abecean Longfin', 'Ancestor Moth Wing', 'Ash Creep Cluster', 'Ash Hopper Jelly', 'Ashen Grass Pod', 'Bear Claws', 'Bee', 'Beehive Husk', 'Berit\'s Ashes', 'Bleeding Crown', 'Blisterwort', 'Blue Butterfly Wing', 'Blue Dartwing', 'Blue Mountain Flower', 'Boar Tusk', 'Bone Meal', 'Briar Heart', 'Burnt Spriggan Wood', 'Butterfly Wing', 'Canis Root', 'Charred Skeever Hide', 'Chaurus Eggs', 'Chaurus Hunter Antennae', 'Chicken\'s Egg', 'Creep Cluster', 'Crimson Nirnroot', 'Cyrodilic Spadetail', 'Daedra Heart', 'Deathbell', 'Dragon\'s Tongue', 'Dwarven Oil', 'Ectoplasm', 'Elves Ear', 'Emperor Parasol Moss', 'Eye of Sabre Cat', 'Falmer Ear', 'Felsaad Tern Feathers', 'Fire Salts', 'Fly Amanita', 'Frost Mirriam', 'Frost Salts', 'Garlic', 'Giant Lichen', 'Giant\'s Toe', 'Gleamblossom', 'Glossy Dart Leaf', 'Glow Dust', 'Glowing Mushroom', 'Grass Pod', 'Hagraven Claw', 'Hagraven Feathers', 'Hanging Moss', 'Hawk Beak', 'Hawk Feathers', 'Hawk\'s Egg', 'Histcarp', 'Honeycomb', 'Human Flesh', 'Human Heart', 'Ice Wraith Teeth', 'Imp Stool', 'Jazbay Grapes', 'Juniper Berries', 'Large Antlers', 'Lavender', 'Luna Moth Wing', 'Moon Sugar', 'Mora Tapinella', 'Mudcrab Chitin', 'Namira\'s Rot', 'Netch Jelly', 'Nightshade', 'Nirnroot', 'Nordic Barnacle', 'Orange Dartwing', 'Pearl', 'Pine Thrush Egg', 'Poison Bloom', 'Powdered Mammoth Tusk', 'Purple Mountain Flower', 'Red Mountain Flower', 'River Betty', 'Rock Warbler Egg', 'Sabre Cat Tooth', 'Salmon Roe', 'Salt Pile', 'Scaly Pholiota', 'Scathecraw', 'Silverside Perch', 'Skeever Tail', 'Slaughterfish Egg', 'Slaughterfish Scales', 'Small Antlers', 'Small Pearl', 'Snowberries', 'Spawn Ash', 'Spider Egg', 'Spriggan Sap', 'Swamp Fungal Pod', 'Taproot', 'Thistle Branch', 'Torchbug Thorax', 'Trama Root', 'Troll Fat', 'Tundra Cotton', 'Vampire Dust', 'Void Salts', 'Wheat', 'White Cap', 'Wisp Wrappings', 'Yellow Mountain Flower'];
const spells = ['Flames', 'Frostbite', 'Sparks', 'Healing', 'Fireball', 'Ice Storm', 'Chain Lightning', 'Incinerate', 'Icy Spear', 'Thunderbolt', 'Fire Storm', 'Blizzard', 'Lightning Storm', 'Wall of Flames', 'Wall of Frost', 'Wall of Storms', 'Fire Rune', 'Frost Rune', 'Lightning Rune', 'Conjure Familiar', 'Conjure Flame Atronach', 'Conjure Frost Atronach', 'Conjure Storm Atronach', 'Conjure Dremora Lord', 'Raise Zombie', 'Reanimate Corpse', 'Revenant', 'Dread Zombie', 'Bound Sword', 'Bound Bow', 'Bound Battleaxe', 'Soul Trap', 'Banish Daedra', 'Command Daedra', 'Candlelight', 'Magelight', 'Oakflesh', 'Stoneflesh', 'Ironflesh', 'Ebonyflesh', 'Dragonhide', 'Detect Life', 'Detect Dead', 'Telekinesis', 'Transmute', 'Paralyze', 'Mass Paralysis', 'Waterbreathing', 'Equilibrium', 'Clairvoyance', 'Calm', 'Fear', 'Fury', 'Courage', 'Rally', 'Muffle', 'Invisibility', 'Pacify', 'Rout', 'Frenzy', 'Call to Arms', 'Mayhem', 'Harmony', 'Hysteria', 'Fast Healing', 'Heal Other', 'Close Wounds', 'Grand Healing', 'Heal Undead', 'Lesser Ward', 'Steadfast Ward', 'Greater Ward', 'Sun Fire', 'Vampire\'s Bane', 'Stendarr\'s Aura', 'Guardian Circle', 'Bane of the Undead', 'Repel Lesser Undead', 'Turn Undead', 'Circle of Protection'];
const bookTitles = ['The Lusty Argonian Maid', 'The Book of the Dragonborn', 'The Wolf Queen, v1', 'The Wolf Queen, v2', 'The Wolf Queen, v3', 'The Real Barenziah, v1', 'The Real Barenziah, v2', 'The Real Barenziah, v3', 'The Real Barenziah, v4', 'The Real Barenziah, v5', '2920, Morning Star', '2920, Sun\'s Dawn', '2920, First Seed', '2920, Rain\'s Hand', '2920, Second Seed', '2920, Mid Year', '2920, Sun\'s Height', '2920, Last Seed', '2920, Hearthfire', '2920, Frostfall', '2920, Sun\'s Dusk', '2920, Evening Star', 'A Dance in Fire, v1', 'A Dance in Fire, v2', 'The Black Arrow, v1', 'The Black Arrow, v2', 'The Doors of Oblivion', 'Ruins of Kemel-Ze', 'Night Falls on Sentinel', 'Mystery of Talara, v1', 'The Song of Pelinal, v1', 'Biography of Barenziah, v1', 'Lost Legends', 'Songs of Skyrim', 'Children of the Sky', 'Fall from Glory', 'The Pig Children', 'The Rise and Fall of the Blades', 'Dragon Language: Myth no More', 'The Annotated Anuad', 'Varieties of Faith in the Empire', 'The Talos Mistake', 'On Oblivion', 'The Lunar Lorkhan', 'Herbalist\'s Guide to Skyrim', 'The Exodus', 'Hallgerd\'s Tale', 'The Legend of Red Eagle', 'Sacred Witness', 'Sithis', 'Kolb and the Dragon', 'The Old Ways', 'Notes on Racial Phylogeny', 'Shezarr and the Divines', 'A Kiss, Sweet Mother', 'Beggar Prince', 'Brief History of the Empire, v1', 'Brief History of the Empire, v2', 'Brief History of the Empire, v3', 'Brief History of the Empire, v4', 'The Arcturian Heresy', 'The Holds of Skyrim', 'Atlas of Dragons', 'Dwemer History and Culture', 'Ancient Tales of the Dwemer, Part I', 'The Aetherium Wars', 'Chance\'s Folly', 'Ice and Chitin', 'Last Scabbard of Akrash', 'Mace Etiquette', 'Battle of Sancre Tor', 'The Mirror', 'Words and Philosophy', 'Night Falls on Sentinel', 'Withershins', 'Vernaccus and Bourlor', 'Warrior', 'The Gold Ribbon of Merit', 'Racial Phylogeny', 'Death Blow of Abernanit', 'The Locked Room', 'Sacred Witness', 'The Lay of Firsthold', 'The Red Kitchen Reader', 'Fire and Darkness', 'The Firmament', 'Rislav the Righteous', 'Thief', 'Breathing Water', 'The Doors of the Spirit', 'Hanging Gardens', 'Trap', 'Purloined Shadows', 'Remanada', 'Song of Hrormir', 'A Game at Dinner', 'Feyfolken', 'Incident at Necrom', 'The Marksmanship Lesson', 'Light Armor Repair'];
const noteWords = ['Note', 'Letter', 'Journal', 'Diary', 'Map', 'Bounty', 'Orders', 'Contract', 'Recipe', 'Plans'];
const places = ['Whiterun', 'Riften', 'Windhelm', 'Solitude', 'Markarth', 'Dawnstar', 'Falkreath', 'Morthal', 'Winterhold', 'Riverwood', 'Rorikstead', 'Ivarstead', 'Helgen', 'Dragon Bridge', 'Shor\'s Stone', 'Kynesgrove', 'Karthwasten', 'Bleak Falls Barrow', 'Ustengrav', 'Labyrinthian', 'Blackreach', 'Saarthal', 'Mzinchaleft', 'Nchuand-Zel', 'Alftand', 'Fort Dawnguard', 'Castle Volkihar', 'Raven Rock', 'Tel Mithryn', 'Skaal Village'];
const keyWords = ['Key', 'House Key', 'Chest Key', 'Cell Key', 'Room Key', 'Strongbox Key', 'Cabinet Key', 'Gate Key'];
const lights = ['Torch', 'Lantern', 'Candle Lantern', 'Dwarven Lantern', 'Paper Lantern', 'Iron Lantern', 'Steel Lantern', 'Bug in a Jar', 'Torchbug in a Jar', 'Luna Moth in a Jar', 'Glowing Mushroom Lantern', 'Candle', 'Wax Candle', 'Torch (Unlit)', 'Hanging Lantern', 'Oil Lamp', 'Blue Torch', 'Fire Lantern'];
const soulgems = ['Petty Soul Gem', 'Lesser Soul Gem', 'Common Soul Gem', 'Greater Soul Gem', 'Grand Soul Gem', 'Black Soul Gem', 'Petty Soul Gem (Filled)', 'Lesser Soul Gem (Filled)', 'Common Soul Gem (Filled)', 'Greater Soul Gem (Filled)', 'Grand Soul Gem (Filled)', 'Black Soul Gem (Filled)', 'Azura\'s Star', 'The Black Star'];
const metals = ['Iron', 'Steel', 'Corundum', 'Dwarven Metal', 'Ebony', 'Gold', 'Malachite', 'Moonstone', 'Orichalcum', 'Quicksilver', 'Silver', 'Stalhrim', 'Glass', 'Refined Malachite', 'Refined Moonstone', 'Daedra Silver', 'Netch Leather', 'Bone Meal', 'Dragon Bone', 'Dragon Scales'];
const metalShapes = [' Ingot', ' Ore'];
const clutter = ['Basket', 'Broom', 'Bucket', 'Cast Iron Pot', 'Clay Pot', 'Copper Pitcher', 'Dwarven Gyro', 'Dwarven Lever', 'Dwarven Plate Metal', 'Embalming Tool', 'Firewood', 'Garnet', 'Amethyst', 'Diamond', 'Emerald', 'Ruby', 'Sapphire', 'Flawless Garnet', 'Flawless Amethyst', 'Flawless Diamond', 'Flawless Emerald', 'Flawless Ruby', 'Flawless Sapphire', 'Gold Coin', 'Hammer', 'Hide', 'Leather', 'Leather Strips', 'Linen Wrap', 'Lockpick', 'Lute', 'Drum', 'Flute', 'Mammoth Tusk', 'Pickaxe', 'Woodcutter\'s Axe', 'Pewter Bowl', 'Silver Candlestick', 'Silver Goblet', 'Gold Goblet', 'Jeweled Flagon', 'Silver Pitcher', 'Wooden Bowl', 'Wooden Plate', 'Tankard', 'Tongs', 'Troll Skull', 'Unusual Gem', 'Wolf Pelt', 'Bear Pelt', 'Cave Bear Pelt', 'Snow Bear Pelt', 'Sabre Cat Pelt', 'Fox Pelt', 'Deer Hide', 'Goat Hide', 'Horse Hide', 'Cow Hide', 'Dragon Claw', 'Iron Claw', 'Golden Claw', 'Coral Dragon Claw', 'Diamond Claw', 'Ebony Claw', 'Emerald Dragon Claw', 'Glass Claw', 'Ivory Dragon Claw', 'Ruby Dragon Claw', 'Sapphire Dragon Claw'];

// The name of the n-th item of a list made by putting every base with every ending, the bases first.
const combined = (bases, endings) => (n) => bases[n % bases.length] + endings[Math.floor(n / bases.length) % endings.length];

// What each category's n-th item is called, and its figures. Each returns { name, weight, value, damage, armor }
// and what the plugin reads of the form for its row: art, armorClass, tint, and food for a potion filed as food.
// A weapon or a piece of armor has its enchantment's words, and a potion its effect's, for its card.
const makers = {
  weapons(n, random) {
    const type = weaponTypes[n % weaponTypes.length];
    const material = weaponMaterials[Math.floor(n / weaponTypes.length) % weaponMaterials.length];
    const rank = weaponMaterials.indexOf(material);
    const enchantment = weaponEnchantments[Math.floor(n / (weaponTypes.length * weaponMaterials.length)) % weaponEnchantments.length];
    return {
      name: `${material} ${type}${enchantment}`,
      weight: weaponWeight[type] + Math.floor(rank / 3),
      value: Math.round((25 + rank * 60) * (enchantment ? 3 + random() * 4 : 1)),
      damage: weaponDamage[type] + Math.floor(rank / 2),
      art: weaponArt[type],
      tint: enchantment ? 'enchanted' : undefined,
      enchantment,
    };
  },
  armor(n, random) {
    if (n % 9 === 8) {
      const name = clothes[Math.floor(n / 9) % clothes.length];
      return { name, weight: round(0.5 + random() * 2), value: Math.round(5 + random() * 400), armor: 0, art: clothingArt(name), armorClass: 'Clothing' };
    }
    const part = armorParts[n % armorParts.length];
    const material = armorMaterials[Math.floor(n / armorParts.length) % armorMaterials.length];
    const rank = armorMaterials.indexOf(material);
    const enchantment = armorEnchantments[Math.floor(n / (armorParts.length * armorMaterials.length)) % armorEnchantments.length];
    const heavy = heavyMaterials.includes(material);
    const slot = armorSlot[part];
    return {
      name: `${material} ${part}${enchantment}`,
      weight: Math.round(armorWeight[part] * (0.6 + rank / 25)),
      value: Math.round((40 + rank * 45) * (enchantment ? 2 + random() * 4 : 1)),
      armor: Math.round(armorRating[part] * (0.5 + rank / 20)),
      art: slot === 'shield' ? 'shield' : `armor-${heavy ? 'heavy' : 'light'}-${slot}`,
      armorClass: heavy ? 'Heavy armor' : 'Light armor',
      tint: enchantment ? 'enchanted' : undefined,
      enchantment,
    };
  },
  ammo(n) {
    const name = combined(arrowMaterials.flatMap((m) => arrowKinds.map((k) => m + k)), arrowSuffixes)(n);
    return { name, weight: 0, value: 1 + (n % 20), damage: 8 + (n % 16), art: 'arrow' };
  },
  potions(n, random) {
    if (n % 4 === 3) return { name: foods[Math.floor(n / 4) % foods.length], weight: round(0.1 + random() * 0.9), value: Math.round(2 + random() * 20), art: 'food-meat', food: true };
    const effect = potionEffects[n % potionEffects.length];
    const strength = potionStrengths[Math.floor(n / potionEffects.length) % potionStrengths.length];
    const word = potionWords[Math.floor(n / (potionEffects.length * potionStrengths.length)) % potionWords.length];
    const poison = word.includes('Poison');
    return { name: `${word} of ${strength} ${effect}`, weight: 0.5, value: Math.round(17 + random() * 300), art: poison ? 'poison' : 'potion-health', tint: 'consumable', effects: `${poison ? 'Saps' : 'Restores'} ${strength.toLowerCase()} ${effect}.` };
  },
  ingredients(n, random) {
    return { name: ingredients[n % ingredients.length], weight: round(0.1 + random() * 0.4), value: Math.round(1 + random() * 60) };
  },
  scrolls(n) {
    return { name: `Scroll of ${spells[n % spells.length]}`, weight: 0.5, value: 50 + (n % 30) * 12, tint: 'consumable' };
  },
  books(n, random) {
    const name = n < bookTitles.length * 4 ? bookTitles[n % bookTitles.length] : `${places[n % places.length]} ${noteWords[Math.floor(n / places.length) % noteWords.length]}`;
    return { name, weight: 1, value: Math.round(5 + random() * 100) };
  },
  spelltomes(n) {
    return { name: `Spell Tome: ${spells[n % spells.length]}`, weight: 1, value: 45 + (n % 40) * 20, tint: 'consumable' };
  },
  keys(n) {
    return { name: `${places[n % places.length]} ${keyWords[Math.floor(n / places.length) % keyWords.length]}`, weight: 0, value: 0 };
  },
  lights(n) {
    return { name: lights[n % lights.length], weight: 1, value: 2 + (n % 6), art: 'torch' };
  },
  soulgems(n) {
    return { name: soulgems[n % soulgems.length], weight: round(0.1 + (n % 6) * 0.3), value: 10 + (n % 6) * 90, art: 'soul-gem' };
  },
  ingots(n) {
    return { name: combined(metals, metalShapes)(n), weight: 1, value: 7 + (n % 20) * 9 };
  },
  misc(n, random) {
    const name = clutter[n % clutter.length];
    return { name, weight: round(random() * 6), value: Math.round(random() * 900), art: name === 'Lockpick' ? 'lockpick' : undefined };
  },
};

const categoryIds = Object.keys(makers);

// What the word lists made of each item, kept beside it unlisted, for its card (cardOf).
const made = new WeakMap();

// A plugin's items: so many of each category, from the n-th of that category's list on, with form IDs from
// `base`. A form ID's first byte (or a light plugin's FE and three digits) names the plugin, as in the game.
// look: what the plugin reads of every item's form in place of what the word lists make of it ({ art,
// armorClass, tint }), for a plugin whose items are renamed into something else.
function itemsOf(counts, base, seed, { from = 0, rename, look } = {}) {
  const random = seeded(seed);
  const items = [];
  let local = 0x800;
  for (const category of categoryIds) {
    const [type, filter] = forms[category];
    for (let n = 0; n < (counts[category] ?? 0); n++) {
      const what = { ...makers[category](from + n, random), ...look };
      local += 1 + Math.floor(random() * 6);
      const item = { formId: (base + local) >>> 0, name: rename ? rename(what.name, n) : what.name, category, type };
      if (what.art) item.art = what.art;
      if (what.armorClass) item.armorClass = what.armorClass;
      if (what.tint) item.tint = what.tint;
      item.filter = what.food ? F.food : filter;
      item.weight = what.weight;
      item.value = what.value;
      if (what.damage !== undefined) item.damage = what.damage;
      if (what.armor !== undefined && category === 'armor') item.armor = what.armor;
      made.set(item, what);
      items.push(item);
    }
  }
  return items;
}

// A number in an effect's text, in the game's markup.
const n = (value) => `<font face='$EverywhereBoldFont' size='20' color='#FFFFFF'>${value}</font>`;

// What the game puts on an item's card (ItemCard::SetItem, then every plain value of it): the plugin's answer
// to card|, its fields in the order the plugin writes them.
function cardOf(item) {
  const what = made.get(item);
  const card = { name: item.name, type: what.food ? C.food : forms[item.category][2], value: item.value, weight: item.weight };
  if (item.damage !== undefined) card.damage = item.damage;
  if (item.armor !== undefined) card.armor = item.armor;
  if (item.armorClass === 'Heavy armor' || item.armorClass === 'Light armor') card.skillText = item.armorClass === 'Heavy armor' ? 'Heavy Armor' : 'Light Armor';
  if (['weapons', 'armor', 'ammo'].includes(item.category)) {
    const words = what.enchantment?.slice(4);
    const whom = item.category === 'armor' ? 'the wearer' : 'the target';
    card.effects = words ? `Enchanted with ${words}: ${n(10 + (item.value % 30))} points to ${whom}.` : '';
  }
  if (what.effects) card.effects = what.effects;
  return Object.fromEntries(Object.entries(card).sort(([a], [b]) => (a < b ? -1 : 1)));
}

// The cards of the first items of every list (each category of each plugin, by name), as many as a player looks
// at before going further, by form ID. The rest have none in the fixture: the stand-in answers {} for them.
const CARDED = 24;
function cardsOf(plugins) {
  const cards = {};
  for (const plugin of plugins) {
    for (const category of categoryIds) {
      const listed = plugin.items.filter((item) => item.category === category).sort((a, b) => a.name.localeCompare(b.name));
      for (const item of listed.slice(0, CARDED)) cards[item.formId] = cardOf(item);
    }
  }
  return cards;
}

// A plugin in load order: its file name, whether it is light, and the counts of its items by category.
// Full plugins take the next load index, light ones the next light slot.
function loadOrder(list) {
  let full = 0;
  let light = 0;
  return list.map(([plugin, isLight, counts, options], at) => {
    const base = isLight ? 0xfe000000 + light++ * 0x1000 : full++ * 0x1000000;
    return { file: plugin, light: isLight, items: counts ? itemsOf(counts, base, 1000 + at, options) : [] };
  });
}

// ---- The typical load order ----

const typicalPlugins = loadOrder([
  ['Skyrim.esm', false, { weapons: 1204, armor: 1890, ammo: 120, potions: 460, ingredients: 110, scrolls: 60, books: 820, spelltomes: 120, keys: 290, lights: 18, soulgems: 14, ingots: 40, misc: 620 }],
  ['Update.esm', false, { armor: 4, misc: 2 }, { from: 40 }],
  ['Dawnguard.esm', false, { weapons: 96, armor: 140, ammo: 24, potions: 22, ingredients: 8, books: 41, spelltomes: 6, keys: 18, soulgems: 2, misc: 35 }, { from: 300 }],
  ['HearthFires.esm', false, { armor: 3, potions: 14, books: 6, keys: 6, ingots: 4, misc: 88 }, { from: 500 }],
  ['Dragonborn.esm', false, { weapons: 142, armor: 210, ammo: 26, potions: 30, ingredients: 12, scrolls: 8, books: 70, spelltomes: 20, keys: 36, ingots: 6, misc: 61 }, { from: 700 }],
  ['ccBGSSSE001-Fish.esm', true, { weapons: 1, potions: 18, ingredients: 22, books: 6, misc: 31 }, { from: 60 }],
  ['ccBGSSSE025-AdvDSGS.esm', true, { weapons: 18, armor: 24, potions: 4, books: 9, keys: 3, misc: 6 }, { from: 900 }],
  ['ccQDRSSE001-SurvivalMode.esl', true, null],
  ['_ResourcePack.esl', true, null],
  ['unofficial skyrim special edition patch.esp', false, { weapons: 4, armor: 9, books: 6, keys: 3, misc: 3 }, { from: 1100 }],
  ['BSAssets.esm', false, { weapons: 64, armor: 96, ammo: 12, potions: 16, ingredients: 9, books: 22, keys: 6, misc: 30 }, { from: 1300 }],
  ['BSHeartlands.esm', false, { weapons: 22, armor: 40, potions: 12, books: 31, keys: 14, misc: 18 }, { from: 1500 }],
  ['SkyUI_SE.esp', false, null],
  ['Immersive Weapons.esp', false, { weapons: 230 }, { from: 1700 }],
  ['Immersive Armors.esp', false, { armor: 560 }, { from: 1900 }],
  ['IronWorks.esp', false, { weapons: 22, armor: 14, ingots: 5 }, { from: 0 }],
  ['Ironbound Armory.esp', false, { weapons: 10, armor: 18 }, { from: 16 }],
  ['Cloaks.esp', false, { armor: 118 }, { look: { art: 'armor-light-misc', armorClass: 'Light armor', tint: undefined, enchantment: '' }, rename: (name, n) => `${['Fur', 'Linen', 'Hide', 'Black', 'Grey', 'Blue', 'Red', 'Stormcloak', 'Imperial', 'Wolf', 'Bear', 'Thieves Guild'][n % 12]} Cloak${n >= 12 ? ` of ${places[n % places.length]}` : ''}` }],
  ['Wintersun - Faiths of Skyrim.esp', false, { armor: 16, books: 22, misc: 7 }, { from: 2300 }],
  ['Complete Alchemy & Cooking Overhaul.esp', false, { potions: 280, ingredients: 96, books: 4 }, { from: 2500 }],
  ['CSV_Inalion.esp', false, { armor: 11, weapons: 1 }, { from: 2700 }],
  ['ccBGSSSE037-Curios.esl', true, { potions: 6, ingredients: 22 }, { from: 2900 }],
  ['ColdSun_Visions.esl', true, null],
]);

// ---- The unkind load order ----

// Words for the stress scenario's plugin names, which run long.
const modWords = ['Immersive', 'Realistic', 'Enhanced', 'Legendary', 'Ultimate', 'Complete', 'Overhaul', 'Armory', 'Armors', 'Weapons', 'Patch', 'Compatibility', 'Addon', 'Expansion', 'Collection', 'Remastered', 'Revisited', 'Redux', 'Lore Friendly', 'Northern', 'Nordic', 'Dwemer', 'Daedric', 'Falmer', 'Thalmor', 'Stormcloak', 'Imperial', 'Dragonborn', 'Dawnguard', 'Wilderness', 'Survival', 'Cooking', 'Alchemy', 'Smithing', 'Jewelry', 'Clothing', 'Hairdos', 'Followers', 'Homes', 'Treasure'];
const unkind = [
  'Pipes | and; "quotes" - the worst file name.esp',
  'Ünïcödé Æsir — Ðrængr Ármor.esp',
  'Скайрим: Оружие Севера.esp',
  '日本語の鎧と武器.esp',
  'Tabs\tand\\backslashes\\.esp',
  'A.esp',
  '<b>Markup</b> & Ampersands &amp; Co.esp',
  '%s %d {0} ${name}.esp',
];

function stressPlugins() {
  const random = seeded(99);
  const list = [
    ['Skyrim.esm', false, { weapons: 40, armor: 60, ammo: 12, potions: 30, ingredients: 20, scrolls: 8, books: 40, spelltomes: 12, keys: 20, lights: 4, soulgems: 6, ingots: 10, misc: 40 }],
    ['Update.esm', false, { armor: 1 }],
    ['Dawnguard.esm', false, { weapons: 8, books: 3 }, { from: 300 }],
    ['HearthFires.esm', false, null],
    ['Dragonborn.esm', false, { misc: 1 }, { from: 700 }],
    ['Everything Bagel - Twelve Thousand Things of Every Kind.esp', false, { weapons: 2400, armor: 3200, ammo: 300, potions: 1400, ingredients: 500, scrolls: 300, books: 1700, spelltomes: 300, keys: 600, lights: 100, soulgems: 100, ingots: 200, misc: 900 }, { from: 37 }],
  ];
  for (let n = 0; n < 294; n++) {
    let name;
    if (n < unkind.length) name = unkind[n];
    else if (n % 37 === 5) {
      // As long as a name the game loads gets: 200 characters, the extension included.
      let words = '';
      while (words.length < 196) words += `${modWords[Math.floor(random() * modWords.length)]} `;
      name = `${words.slice(0, 196).trimEnd().padEnd(196, 'x')}.esp`;
    } else {
      const count = 1 + Math.floor(random() * 6);
      const words = Array.from({ length: count }, () => modWords[Math.floor(random() * modWords.length)]).join(' ');
      name = `${words} ${String(n).padStart(3, '0')}.${n % 5 === 0 ? 'esl' : n % 7 === 0 ? 'esm' : 'esp'}`;
    }
    const light = name.endsWith('.esl') || n % 11 === 3;
    const counts = {};
    for (let c = 0; c < 1 + Math.floor(random() * 3); c++) counts[categoryIds[Math.floor(random() * categoryIds.length)]] = 1 + Math.floor(random() * 14);
    // Unkind item names on the unkind plugins: none at all, as long as the plugin's name, and odd characters.
    const rename = n < unkind.length ? (made, i) => ['', made.padEnd(200, ' of the Long Name'), `${made} | "${i}" ; <i>`, `Ébène ${made} — ✦`][i % 4] : undefined;
    list.push([name, light, counts, { from: n * 13, rename }]);
  }
  return loadOrder(list);
}

// What the player of the typical load order has equipped, for the Currently Equipped card (items/Equipped.h, as
// items-shared.md's `equipped`): a sword in the right hand and heavy armor on the body. Nothing else is worn
// where an item of the fixture would go.
const equipped = {
  weapon: {
    text: 'Skyforge Steel Sword',
    type: T.weapon,
    art: 'sword',
    value: 70,
    weight: 12,
    stolen: false,
    card: { damage: 11, effects: '', name: 'Skyforge Steel Sword', type: C.weapon, value: 70, weight: 12 },
  },
  body: {
    text: 'Steel Plate Armor',
    type: T.armor,
    art: 'armor-heavy-body',
    value: 625,
    weight: 38,
    stolen: false,
    card: { armor: 40, effects: '', name: 'Steel Plate Armor', skillText: 'Heavy Armor', type: C.armor, value: 625, weight: 38 },
  },
};
const typicalCards = cardsOf(typicalPlugins);

const fixture = {
  menu: 'cheats',
  invented: true,
  note: 'Invented data, not captured from the game: written by fixtures/build/cheats.mjs. Replace with a capture in phase 2.',
  scenarios: {
    typical: {
      label: 'Mod Search, a typical load order',
      data: { search: 'mod', order: 'load', lastSearch: '', clipboard: 'Daedric Sword', plugins: typicalPlugins, cards: typicalCards, equipped },
    },
    item: {
      label: 'Item Search, opened by its key, the last search "iron"',
      data: { search: 'item', order: 'load', lastSearch: 'iron', clipboard: 'Glass Dagger', plugins: typicalPlugins, cards: typicalCards },
    },
    empty: {
      label: 'No plugin holds an item',
      data: { search: 'mod', order: 'load', lastSearch: '', clipboard: '', plugins: [] },
    },
    stress: {
      label: '300 plugins, 200-character names, one of 12,000 items, unkind names',
      data: { search: 'mod', order: 'load', lastSearch: '', clipboard: 'Pipes | and; "quotes"', plugins: stressPlugins() },
    },
  },
};

writeFileSync(file, `${JSON.stringify(fixture)}\n`);
const sizes = Object.entries(fixture.scenarios).map(([id, s]) => `${id}: ${s.data.plugins.length} plugins, ${s.data.plugins.reduce((n, p) => n + p.items.length, 0)} items`);
console.log(`wrote ${file.pathname}\n  ${sizes.join('\n  ')}`);
