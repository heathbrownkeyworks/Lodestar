// Writes ../bestiary.json, the scenarios of The Dragonborn's Bestiary's menu: node fixtures/build/bestiary.mjs
//
// The creatures' files are real: read from the mods enabled in the "Lodestar Test" profile (D:\Nordic Souls), the
// base mod and its add-ons, the one nearer the top of modlist.txt winning as in MO2. They are kept as their text,
// trailing commas and all, because the plugin reads them as text too. What is invented is the player's side: which
// creatures are unlocked, and the kill, summon and transformation counts. The DLL hands its menu those as one
// string (getAllCreaturesLists), which the scenarios carry as the DLL writes it. Pictures are only named here:
// tools/bestiary/art.py converts them into ../../bestiary-art/, which git ignores.
//
// The same file every run: nothing random, no dates. What each field is for is said at the top of
// src/menus/bestiary.js.
import { existsSync, readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const file = new URL('../bestiary.json', import.meta.url);
const game = process.env.LODESTAR_GAME ?? 'D:\\Nordic Souls';
const profile = process.env.LODESTAR_PROFILE ?? 'Lodestar Test';

// ---- The winning files ----

// A child folder by name, whatever the case of its letters.
function child(folder, name) {
  if (!existsSync(folder)) return null;
  const found = readdirSync(folder).find((entry) => entry.toLowerCase() === name);
  return found ? join(folder, found) : null;
}

function walk(folder, base = '', out = []) {
  for (const entry of readdirSync(folder).sort()) {
    const path = join(folder, entry);
    const rel = base ? `${base}/${entry}` : entry;
    if (statSync(path).isDirectory()) walk(path, rel, out);
    else out.push([rel.toLowerCase(), path]);
  }
  return out;
}

// { 'beasts/bear/bear.json': path } over interface\creatures of every enabled mod, the top one winning.
const enabled = readFileSync(join(game, 'profiles', profile, 'modlist.txt'), 'utf8')
  .split(/\r?\n/)
  .filter((line) => line.startsWith('+'))
  .map((line) => line.slice(1));
const winners = new Map();
for (const mod of [...enabled].reverse()) {
  const creatures = child(child(join(game, 'mods', mod), 'interface') ?? '', 'creatures');
  if (!creatures) continue;
  for (const [rel, path] of walk(creatures)) winners.set(rel, path);
}

const text = (rel) => (winners.has(rel) ? readFileSync(winners.get(rel), 'utf8').replace(/^\uFEFF/, '') : null);

// The variants the DLL knows: every <category>/<creature>/<variant>.json that is not a _LOOT or _RESIST file,
// named as its VariantMap names them (the file's name in capitals).
const variants = [];
for (const rel of [...winners.keys()].sort()) {
  const parts = rel.split('/');
  if (parts.length !== 3 || !rel.endsWith('.json')) continue;
  const stem = parts[2].slice(0, -5);
  if (/_(loot|resist)\s*$/.test(stem)) continue;
  variants.push({ category: parts[0], creature: parts[1], id: stem.toUpperCase(), rel });
}

// ---- The player's side (invented) ----

// A number from a name, the same every run.
function seed(name) {
  let h = 2166136261;
  for (const ch of name) h = Math.imul(h ^ ch.charCodeAt(0), 16777619) >>> 0;
  return h;
}

// What a mid-game character has met: by variant name, with the counters the DLL keeps. kills, then summons and
// transformations where the character has those.
const met = {
  WOLF: [23], 'ICE WOLF': [6], BEAR: [4], 'CAVE BEAR': [2], 'SNOW BEAR': [1], SKEEVER: [41], MUDCRAB: [17],
  'HORKER': [3], DEER: [9], ELK: [5], RABBIT: [0], FOX: [2], 'SABRE CAT': [5], 'SNOWY SABRE CAT': [1],
  CHICKEN: [0], COW: [0], HORSE: [0], DOG: [0], 'FROSTBITE SPIDER': [14], CHAURUS: [8], 'CHAURUS HUNTER': [1],
  'DWARVEN SPIDER': [11], 'DWARVEN SPHERE': [6], 'DWARVEN CENTURION': [1], DRAUGR: [57], SKELETON: [19],
  ZOMBIE: [0, 7], GHOST: [2], VAMPIRE: [9], 'VAMPIRE LORD': [0, 0, 3], 'WEREWOLF': [3, 0, 5], TROLL: [3],
  'FROST TROLL': [2], GIANT: [1], MAMMOTH: [2], DRAGON: [4], 'BLOOD DRAGON': [2], 'FROST DRAGON': [1],
  'FLAME ATRONACH': [2, 12], 'FROST ATRONACH': [1, 6], 'STORM ATRONACH': [0, 2], DREMORA: [3, 4], SPRIGGAN: [4],
  HAGRAVEN: [2], WISPMOTHER: [1], 'ICE WRAITH': [5], SLAUGHTERFISH: [6], FALMER: [12],
};

// The DLL's string for its menu: category:creature_VARIANT#kills#summons#transforms[#unread]@...,creature_...&...
// (Utility.cpp GetCreaturesLists). Version 1.6 adds the #unread field; 1.5 has none.
function listOf(picked, { unread = () => false, version = '1.5' } = {}) {
  const byCategory = new Map();
  for (const v of picked) {
    if (!byCategory.has(v.category)) byCategory.set(v.category, new Map());
    const creatures = byCategory.get(v.category);
    if (!creatures.has(v.creature)) creatures.set(v.creature, []);
    const [kills = 0, summons = 0, transforms = 0] = v.counts;
    creatures.get(v.creature).push(`${v.id}#${kills}#${summons}#${transforms}${version === '1.6' ? `#${unread(v) ? 1 : 0}` : ''}`);
  }
  return [...byCategory]
    .map(([category, creatures]) => `${category}:${[...creatures].map(([creature, list]) => `${creature}_${list.join('@')}`).join(',')}`)
    .join('&');
}

// The files the plugin would read for these variants: categories.json, each creature's own <creature>.json (its
// name), and each variant's .json, _LOOT.json and _RESIST.json. As text, missing ones left out.
function filesOf(picked) {
  const files = { 'categories.json': text('categories.json') };
  const want = (rel) => {
    const found = text(rel);
    if (found !== null) files[rel] = found;
  };
  for (const v of picked) {
    const stem = `${v.category}/${v.creature}/${v.id.toLowerCase()}`;
    want(`${v.category}/${v.creature}/${v.creature}.json`);
    want(`${stem}.json`);
    want(`${stem}_loot.json`);
    want(`${stem}_resist.json`);
  }
  return files;
}

// The pictures the game has for these variants: <category>/<creature>/<variant>, as tools/bestiary/art.py names
// its PNGs.
const picturesOf = (picked) => picked.map((v) => `${v.category}/${v.creature}/${v.id.toLowerCase()}`).filter((key) => winners.has(`${key}.dds`));

const typical = variants.filter((v) => met[v.id]).map((v) => ({ ...v, counts: met[v.id] }));
// Everything, as the DLL's dev mode lists it, with counters from the name: a few in the thousands.
const everything = variants.map((v) => {
  const h = seed(v.id);
  return { ...v, counts: [h % 7 === 0 ? 1000 + (h % 9000) : h % 60, h % 11 === 0 ? h % 40 : 0, h % 23 === 0 ? h % 9 : 0] };
});

function scenario(label, picked, { last = '', resistance = 'vanilla', version = '1.5', unread, hotkey = 37 } = {}) {
  return {
    label,
    data: {
      version,
      resistance,
      hotkey,
      last,
      list: listOf(picked, { unread, version }),
      files: filesOf(picked),
      pictures: picturesOf(picked),
    },
  };
}

const fixture = {
  menu: 'bestiary',
  invented: true,
  note:
    "The creatures' files are the installed Bestiary's and its add-ons' (Lodestar Test profile). Which are unlocked, and the counters, are invented. Pictures: run tools/bestiary/art.py.",
  scenarios: {
    typical: scenario('A mid-game hunter, version 1.5', typical, { last: 'BEASTS,BEAR,BEAR,1' }),
    new: scenario('Version 1.6: new entries unread, Resistances and Weaknesses', typical, {
      version: '1.6',
      resistance: 'r&w',
      unread: (v) => ['TROLL', 'FROST TROLL', 'DRAGON', 'SPRIGGAN', 'WISPMOTHER', 'FALMER'].includes(v.id),
    }),
    empty: scenario('Nothing unlocked yet', [], {}),
    stress: scenario(`Everything (${everything.length} entries, dev mode), Requiem, some unread`, everything, {
      version: '1.6',
      resistance: 'req',
      unread: (v) => seed(v.id) % 5 === 0,
      last: 'UNDEAD,DRAGON PRIEST,DRAGON PRIEST,0',
    }),
  },
};

writeFileSync(file, `${JSON.stringify(fixture, null, 2)}\n`);
console.log(`bestiary.json: ${variants.length} variants known, ${typical.length} in typical, ${winners.size} files won`);
