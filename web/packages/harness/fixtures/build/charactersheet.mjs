// Writes ../charactersheet.json and ../charactersheetpanel.json, the scenarios of Skyrim Character Sheet's menus:
// node fixtures/build/charactersheet.mjs
//
// The structure is real: the rows, their names, their columns and their icon keys are read from the mod's own
// files in the "Lodestar Test" profile (D:\Nordic Souls\mods\Skyrim Character Sheet: _Player.json, _Faction.json,
// _Champion.json, _Thane.json, _Menu.json, _Input.json and the English translation). What is invented is the
// player: the numbers each row would have, who the character is and which factions they joined. The values are
// written as the mod writes them, with the endings it puts on (85%, 380 (300), 74% (80%)). The stand-ins hold
// what the plugin reads of the movies (what each movie's text fields and lists contain), not what the page is
// sent; see src/menus/charactersheet.js.
//
// The same file every run: nothing random, no dates. Set LODESTAR_GAME to move off D:\Nordic Souls.
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const game = process.env.LODESTAR_GAME ?? 'D:\\Nordic Souls';
const mod = join(game, 'mods', 'Skyrim Character Sheet');
const config = (name) => JSON.parse(readFileSync(join(mod, 'SKSE', 'Plugins', 'SkyrimCharacterSheet', `SkyrimCharacterSheet_${name}.json`), 'utf8').replace(/^\uFEFF/, ''));

// The mod's English, as the plugin's translator hands it to the movie.
const words = new Map();
for (const line of readFileSync(join(mod, 'Interface', 'Translations', 'SkyrimCharacterSheet_english.txt')).toString('utf16le').split(/\r?\n/)) {
  const [key, text] = line.replace(/^\uFEFF/, '').split('\t');
  if (key?.startsWith('$') && text !== undefined) words.set(key, text);
}
const say = (key) => (typeof key === 'string' && key.startsWith('$') ? (words.get(key) ?? key) : (key ?? ''));

const player = config('Player').player;
const menu = config('Menu').menu;
const input = config('Input');
const factions = config('Faction').faction;
const champions = config('Champion').champion;
const thanes = config('Thane').thane;

const headers = (key) => Object.fromEntries(menu.find((m) => m.key === key).columns.map((c) => [c.key, say(c.name)]));

// ---- The player's numbers ----
// Each in the form the mod writes it. A stat with no number here is 0: the mod hides it when its entry says
// hide_value_when_zero, and writes "0" when it does not.
const typical = {
  name: 'Dovahkiin', level: '34', race: 'Nord', perk_count: '3', beast: 'Vampire', xp: '412 / 760',
  skill_trainings_this_level: '3', speed_mult: '100', inventory_weight: '187.3', carry_weight: '300', shout_recovery_mult: '0.85',
  movement_noise_mult: '1', dragon_souls: '14', fall_damage_mod: '1',
  armor: '412', health: '380 (300)', health_rate_per: '0.7%', magicka: '260 (260)', magicka_rate_per: '3%', stamina: '340 (340)', stamina_rate_per: '1.6%',
  resist_damage: '78% (80%)', resist_disease: '100%', resist_poison: '50%', resist_fire: '50%', resist_shock: '25%', resist_frost: '25%', resist_magic: '10%',
  damage: '58.4', critical_chance: '12%', weapon_speed_mult: '1', arrow_damage: '34', weapon_reach: '0.7', weapon_stagger: '0.3',
  enchanting: '94', alteration: '45', conjuration: '38', destruction: '67', illusion: '41', restoration: '52',
  enchanting_mod: '12%', destruction_mod: '25%', restoration_mod: '5%',
  one_handed: '100', two_handed: '32', block: '50', smithing: '100', heavy_armor: '100', light_armor: '20',
  one_handed_mod: '20%', block_mod: '10%', smithing_mod: '30%', heavy_armor_mod: '15%',
  archery: '42', pickpocket: '28', lockpicking: '35', sneak: '40', alchemy: '63', speech: '58',
  sneaking_mod: '10%', alchemy_mod: '20%', speech_mod: '12%',
};
const fresh = {
  name: 'Dovahkiin', level: '1', race: 'Nord', perk_count: '0', xp: '0 / 25',
  skill_trainings_this_level: '0', speed_mult: '100', inventory_weight: '2', carry_weight: '300', shout_recovery_mult: '1', movement_noise_mult: '1',
  armor: '0', health: '100 (100)', health_rate_per: '0.7%', magicka: '100 (100)', magicka_rate_per: '3%', stamina: '100 (100)', stamina_rate_per: '1.6%',
  resist_damage: '0%', resist_disease: '25%', resist_poison: '0%', resist_fire: '0%', resist_shock: '0%', resist_frost: '50%', resist_magic: '0%',
  weapon_speed_mult: '1', one_handed: '15', two_handed: '15', block: '15', smithing: '15', heavy_armor: '15', light_armor: '15',
  archery: '15', pickpocket: '15', lockpicking: '15', sneak: '15', alchemy: '15', speech: '15',
  enchanting: '15', alteration: '15', conjuration: '15', destruction: '15', illusion: '15', restoration: '15',
};

const columnsOf = ['player', 'defence', 'attack', 'magic', 'warrior', 'thief'];

// The movie's six lists, as the plugin fills them: [{ displayName, displayValue, iconKey }] in _Player.json's order.
function statLists(values) {
  const lists = Object.fromEntries(columnsOf.map((c) => [c, []]));
  for (const entry of player) {
    if (!columnsOf.includes(entry.stats_column)) continue;
    const value = values[entry.key];
    if (value === undefined && entry.hide_value_when_zero) continue;
    lists[entry.stats_column].push({ displayName: say(entry.display_name), displayValue: value ?? '0', iconKey: entry.icon_string ?? '' });
  }
  return lists;
}

// The six text fields under the columns: [name, value] each, [] when the mod writes nothing there.
function factsOf(values) {
  const fact = (key, label) => (values[key] ? [say(label), values[key]] : ['', '']);
  return {
    name: fact('name', '$ShowName'), level: fact('level', '$ShowLevel'), race: fact('race', '$ShowRace'),
    perks: fact('perk_count', '$ShowPerkCount'), beast: fact('beast', '$ShowBeast'), xp: fact('xp', '$ShowXp'),
  };
}

const statsHeaders = headers('stats');
const factionHeaders = headers('faction');
const panelHeaders = headers('stats_inventory');

// ---- The factions screen ----
const joined = {
  companions: 'Member', college_of_winterhold: 'Arch-Mage', thiefs_guild: 'Guildmaster', dark_brotherhood: 'Listener', greybeard: 'Ysmir',
  volkihar_vampire_clan: 'Vampire Lord', bard_college: 'Bard',
};
const holds = ['windhelm', 'whiterun', 'solitude', 'riften', 'markarth'];
const favour = { azura: 'In Favor', mephala: 'In Favor', boethiah: 'Alternative', hircine: 'In Favor', mehrunes_dagon: 'Alternative', sanguine: 'In Favor', hermaeus_mora: 'In Favor' };

function factionLists(who) {
  return {
    faction: factions.filter((f) => who.factions[f.key]).map((f) => ({ displayName: say(f.name), displayValue: who.factions[f.key], iconKey: '' })),
    thane: thanes.filter((t) => who.holds.includes(t.key)).map((t) => ({ displayName: say(t.name), displayValue: say(t.thane_name), iconKey: '' })),
    champion: champions.filter((c) => who.favour[c.key]).map((c) => ({ displayName: say(c.name), displayValue: who.favour[c.key], iconKey: '' })),
  };
}

// ---- The panel: equipment, and the same stats by their inventory column ----
function panelLists(values, equipment) {
  const lists = { equip: [], armor: [], weapon: [], effect: [] };
  for (const entry of player) {
    const column = entry.stats_inventory_column;
    if (!(column in lists) || column === 'equip') continue;
    const value = values[entry.key];
    if (value === undefined && entry.hide_value_when_zero) continue;
    lists[column].push({ displayName: say(entry.display_name), displayValue: value ?? '0', iconKey: entry.icon_string ?? '' });
  }
  lists.equip = equipment.map(([slot, item]) => ({ displayName: slot, displayValue: item, iconKey: '' }));
  return lists;
}

const equipment = [
  ['Head', 'Steel Helmet'], ['Body', 'Dragonplate Armor'], ['Hands', 'Dragonplate Gauntlets'], ['Feet', 'Dragonplate Boots'],
  ['Amulet', 'Amulet of Talos'], ['Ring', 'Ring of Namira'], ['Right hand', 'Dawnbreaker'], ['Left hand', 'Dragonplate Shield'],
];

// ---- Mods the plugin detects: rows it adds (Hand to Hand, Skyrim Unbound, Blade and Blunt, Armor Rating Rescaled) ----
const detected = [
  ['Hand to Hand', '46', 'av_unarmed'], ['Hand to Hand Mod', '15%', 'av_unarmed'], ['Security', '39', 'av_lockpicking'], ['Security Mod', '10%', 'av_lockpicking'],
  ['Armor rating multiplier', '1.35', 'default_misc'], ['Blade and Blunt: Bleed Chance', '8%', 'default_misc'], ['Blade and Blunt: Stun Chance', '6%', 'default_misc'],
  ['Skyrim Unbound: Weight Class', 'Heavy (3 of 5)', 'default_misc'], ['Skyrim Souls: Pause', 'Off', 'default_misc'],
];

const long = [
  'Armor rating multiplier of the ancestral Dragonborn plate harness with every Matching Set and Juggernaut bonus counted in',
  'Magicka regeneration while standing in the light of the Mountain of Winterhold on a clear night with a ward up',
  'Resist Fire from the Ring of the Flame-Touched, the Dragonscale Armor and the Blessing of Dibella taken together',
];

// 60 or more rows to a column, long names, an empty name and an empty value, an icon key the page has no picture
// for, and the rows of every mod the plugin detects.
function stress() {
  const values = { ...typical };
  const lists = statLists(values);
  for (const [at, column] of columnsOf.entries()) {
    for (let i = 0; i < 64; i += 1) {
      const filler = `${say(statsHeaders[column])} extra stat ${i + 1}`;
      lists[column].push({ displayName: i % 9 === 0 ? long[(i / 9 + at) % long.length | 0] : filler, displayValue: i % 7 === 0 ? `${100 + i * 3} (${100 + i}) (${200 + i}%)` : String(i * 13), iconKey: i % 5 === 0 ? 'av_made_up_icon' : '' });
    }
    // Rows the mod can write with nothing in them.
    lists[column].push({ displayName: '', displayValue: '17', iconKey: 'av_health' }, { displayName: 'A stat with no figure', displayValue: '', iconKey: 'av_armor' });
  }
  lists.defence.push(...detected.map(([name, value, iconKey]) => ({ displayName: name, displayValue: value, iconKey })));
  return lists;
}

function stressFactions() {
  const lists = factionLists({ factions: Object.fromEntries(factions.map((f) => [f.key, 'Member'])), holds: thanes.map((t) => t.key), favour: Object.fromEntries(champions.map((c, i) => [c.key, i % 2 ? 'In Favor' : 'Alternative'])) });
  for (let i = 0; i < 64; i += 1) {
    lists.faction.push({ displayName: i % 8 === 0 ? 'The Honourable and Ancient Order of the Wardens of the Eastern Marches and the Reach' : `Added Faction ${i + 1}`, displayValue: i % 8 === 0 ? 'Second Lieutenant of the Third Company, Left Wing' : `Rank ${i % 6}`, iconKey: '' });
    lists.thane.push({ displayName: `Hold of Somewhere ${i + 1}`, displayValue: i % 5 === 0 ? 'Thane of the Very Remote Hold of Somewhere in the Far Reaches' : `Thane Of ${i + 1}`, iconKey: '' });
  }
  return lists;
}

const key = (codes) => codes.map(Number);
const keys = { open: [key(input.open_key_combination)], close: [key(input.close_key_combination)] };

const sheet = (statValues, who, extra = {}) => ({
  open: 'stats',
  input: keys,
  stats: { headers: statsHeaders, facts: factsOf(statValues), lists: statLists(statValues) },
  factions: { headers: factionHeaders, lists: factionLists(who) },
  ...extra,
});

const dovahkiin = { factions: joined, holds, favour };
const nobody = { factions: {}, holds: [], favour: {} };

const sheetFile = {
  menu: 'charactersheet',
  invented: true,
  note: "The rows, names, columns and icon keys are the mod's own, read from its config and English translation in the Lodestar Test profile; the numbers and who the character is are invented. Replace with a capture in phase 2.",
  scenarios: {
    typical: { label: 'A level 34 vampire Nord: the stats screen', data: sheet(typical, dovahkiin) },
    factions: { label: 'The same character: the factions screen', data: sheet(typical, dovahkiin, { open: 'factions' }) },
    empty: { label: 'A new character: no perks, no beast, no faction, no thane, no favour', data: sheet(fresh, nobody) },
    nofactions: { label: 'The factions screen of a character who joined nothing', data: sheet(fresh, nobody, { open: 'factions' }) },
    stress: {
      label: 'Every mod detected, 64 extra rows a column, very long names, an empty name, an empty value, an unknown icon, an empty fact',
      data: {
        open: 'stats',
        input: { open: [[29, 22]], close: [[29, 22]] },
        stats: { headers: { ...statsHeaders, magic: '' }, facts: { ...factsOf({ ...typical, race: 'Dunmer Dragonborn of the Ashlands and the Houses of the Seven Lesser Clans', beast: 'Werewolf (Beast Form, Lycanthrope Level 7 of 7)' }), xp: ['', ''] }, lists: stress() },
        factions: { headers: factionHeaders, lists: stressFactions() },
      },
    },
    stressFactions: {
      label: 'The factions screen of the stress character',
      data: { open: 'factions', input: keys, stats: { headers: statsHeaders, facts: factsOf(typical), lists: statLists(typical) }, factions: { headers: factionHeaders, lists: stressFactions() } },
    },
  },
};

const panelFile = {
  menu: 'charactersheetpanel',
  invented: true,
  note: sheetFile.note,
  scenarios: {
    typical: { label: 'Over the inventory: equipment, armor, weapon, effect', data: { headers: panelHeaders, lists: panelLists(typical, equipment) } },
    empty: { label: 'A new character with nothing on', data: { headers: panelHeaders, lists: panelLists(fresh, []) } },
    stress: {
      label: 'Twenty-eight effect rows and more, long names and values, a made-up icon',
      data: {
        headers: panelHeaders,
        lists: (() => {
          const lists = panelLists({ ...typical, ...Object.fromEntries(player.filter((e) => e.stats_inventory_column === 'effect').map((e) => [e.key, '12%'])) }, [...equipment, ['A slot with a very long name indeed', 'Helm of the Ancient Nords of the Northern Reaches (Legendary, Tempered, Enchanted)']]);
          for (let i = 0; i < 20; i += 1) lists.effect.push({ displayName: `Added effect ${i + 1}`, displayValue: `${i}%`, iconKey: 'av_made_up_icon' });
          lists.armor.push({ displayName: long[0], displayValue: '1.35 (1.5) (2.0)', iconKey: '' });
          return lists;
        })(),
      },
    },
  },
};

writeFileSync(new URL('../charactersheet.json', import.meta.url), `${JSON.stringify(sheetFile, null, 1)}\n`);
writeFileSync(new URL('../charactersheetpanel.json', import.meta.url), `${JSON.stringify(panelFile, null, 1)}\n`);
console.log('wrote charactersheet.json and charactersheetpanel.json');
