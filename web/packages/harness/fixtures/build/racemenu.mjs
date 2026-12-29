// Writes ../racemenu.json, the fixture of the character menu (RaceMenu's RaceSex Menu).
// Run from web/packages/harness: node fixtures/build/racemenu.mjs
//
// "typical" is built from a capture of RaceMenu's own lists in Heath's game (July 2026): ./racemenu-capture.json,
// copied from the RaceMenuPrisma dump (My Games\Skyrim Special Edition\SKSE\RaceMenuPrisma-data.json). It holds
// the film's categoryList, itemList and makeupList as the film had them: categories {text, flag, textFilter},
// entries {text, rawText, type, filterFlag, callbackName, sliderID, min, max, interval, position, textFilters,
// tintType, tintIndex, fillColor, raceID, texture, listType, glowColor}, makeup [5 lists of {text, texture}].
// They are turned into the contract's model (docs/contracts/racemenu.md) as the plugin would turn them.
// What the capture lacks is invented: the head-part lists, the presets, the race descriptions, OBody's presets,
// skee's sculpt editor. The other scenarios are made from typical, or invented.
// The same file every run: what varies comes from a seeded generator.
import { readFileSync, writeFileSync } from 'node:fs';

const capture = JSON.parse(readFileSync(new URL('./racemenu-capture.json', import.meta.url), 'utf8'));
const copy = (value) => JSON.parse(JSON.stringify(value));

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
const pick = (rand, list) => list[Math.floor(rand() * list.length)];
const pad = (n, width = 2) => String(n).padStart(width, '0');

// ---- The film's lists, as the plugin reads them ----

// The film's own categories, by flag. A category with a textFilter is a mod's: mod:<textFilter>.
const filmTabs = {
  2044: 'all',
  2: 'race',
  4: 'body',
  8: 'head',
  16: 'face',
  32: 'eyes',
  64: 'brow',
  128: 'mouth',
  256: 'hair',
  512: 'extra',
  1024: 'expressions',
  8192: 'colors',
  16384: 'makeup',
  32768: 'bodypaint',
  65536: 'handpaint',
  131072: 'feetpaint',
  262144: 'facepaint',
};
const paintArea = { makeup: 'warpaint', bodypaint: 'body', handpaint: 'hand', feetpaint: 'feet', facepaint: 'face' };
const listArea = ['warpaint', 'body', 'hand', 'feet', 'face']; // the film's listType, and makeupList's order
const areaType = { warpaint: 3, body: 4, hand: 5, feet: 6, face: 7 };

// A key with no translation is passed as it is, without its $.
const unkey = (text) => String(text ?? '').replace(/^\$/, '');
// The film's numbers are float32: 0.10000000149011612. The plugin sends them as it reads them; here they are
// rounded, except in stress.
const tidy = (n) => Number(Number(n).toPrecision(7));
// The film's colours are ARGB integers, sometimes signed: -7573141.
const argb = (n) => `#${(n >>> 0).toString(16).padStart(8, '0').toUpperCase()}`;
const rgb = (n) => `#${((n >>> 0) & 0xffffff).toString(16).padStart(6, '0').toUpperCase()}`;
// A texture "under textures\": the overlay entries name it with "textures\" in front, the catalogs without.
const underTextures = (path) => String(path ?? '').replace(/^textures\\/i, '');
const sameTexture = (a, b) => underTextures(a).toLowerCase() === underTextures(b).toLowerCase();
// RaceMenu's blank overlay. A layer showing it has no texture: -1.
const isBlank = (path) => /(^|\\)default\.dds$/i.test(underTextures(path));

function tabOf(category) {
  const id = category.textFilter ? `mod:${category.textFilter}` : filmTabs[category.flag];
  if (!id) throw new Error(`a category of the film's own with an unknown flag: ${JSON.stringify(category)}`);
  const kind = id === 'all' ? 'all' : id === 'race' ? 'race' : paintArea[id] ? 'paint' : 'controls';
  return { id, label: unkey(category.text), kind, ...(paintArea[id] && { area: paintArea[id] }), ...(category.textFilter && { mod: true }) };
}

// An entry is in a category when its filterFlag is undefined, filterFlag & flag is non-zero, or its textFilters
// holds the category's textFilter.
function inCategory(entry, category) {
  if (entry.filterFlag === undefined || entry.filterFlag === null) return true;
  if ((entry.filterFlag & category.flag) !== 0) return true;
  if (!category.textFilter) return false;
  return String(entry.textFilters ?? '')
    .split(',')
    .map((one) => one.trim())
    .includes(category.textFilter);
}

const tintCallbacks = ['ChangeTintingMask', 'ChangeMaskColor', 'ChangeHairColorPreset'];

// The colour a tint's fillColor stands for. The capture has 0x00FFFFFF ("none yet") for most of the face's tints:
// those get a colour of the kind (invented), as strong as the preset chosen.
const tintKindColor = { 2: 'C2706A', 8: '7A5246', 9: 'B8706A', 10: 'B86A60', 11: '9C6A5C', 12: '8C6A5A', 13: 'A07A66', 14: '5A4A36' };
function tintColor(entry) {
  const n = entry.fillColor >>> 0;
  if (n !== 0x00ffffff) return argb(entry.fillColor);
  const strength = entry.position > 0 ? '4D' : '00';
  return `#${strength}${tintKindColor[entry.tintType] ?? 'A0806A'}`;
}

// The source of a slider: mod sliders are 1000 and up; a $ key or a skee morph is skee's; the rest the game's.
const sourceOf = (entry) => (entry.sliderID >= 1000 ? 'mod' : String(entry.rawText ?? '').startsWith('$') ? 'skee' : 'game');

function controlOf(entry, categories, tabs, parts, { exact = false } = {}) {
  const num = exact ? (n) => n : tidy;
  const step = num(entry.interval);
  const control = {
    id: String(entry.sliderID),
    label: unkey(entry.text),
    tabs: tabs.filter((tab, at) => inCategory(entry, categories[at])).map((tab) => tab.id),
    kind: 'slider',
    value: num(entry.position),
    min: num(entry.min),
    max: num(entry.max),
    step,
    source: sourceOf(entry),
  };
  if (entry.callbackName === 'ChangeSex') control.kind = 'sex';
  else if (tintCallbacks.includes(entry.callbackName)) Object.assign(control, { kind: 'tint', color: tintColor(entry), tint: entry.tintType });
  else if (entry.callbackName === 'ChangeHeadPart') {
    control.kind = 'part';
    const name = parts?.[control.id]?.[Math.round(control.value)]?.name;
    if (name !== undefined) control.part = name;
  } else if (Math.abs(step - 1) < 1e-6) Object.assign(control, { kind: 'steps', none: control.min === -1 });
  return control;
}

function catalogOf(list) {
  return list.map((one) => ({ name: unkey(one.text), texture: underTextures(one.texture) }));
}

function layerOf(entry, catalogs) {
  const area = listArea[entry.listType] ?? listArea[entry.type - 3];
  const catalog = catalogs[area];
  const texture = isBlank(entry.texture) ? -1 : catalog.findIndex((one) => sameTexture(one.texture, entry.texture));
  const layer = { id: `${area}:${entry.tintIndex}`, area, slot: entry.tintIndex, texture };
  if (texture >= 0) layer.textureName = catalog[texture].name;
  // The capture's war paint layers mostly name a texture the catalog lacks (the race's own tint masks,
  // MaleHeadWarPaint_02.dds; FMS Male's Lid 2.dds where the catalog has FMS's): -1, with the film's name for it.
  else if (!isBlank(entry.texture) && entry.texture) layer.textureName = unkey(entry.text);
  layer.color = argb(entry.fillColor);
  if (area !== 'warpaint') {
    // The film keeps an overlay's emissive multiple in the glow's alpha, times ten: 0x0A000000 is 1.0.
    layer.glow = rgb(entry.glowColor);
    layer.glowStrength = Math.min(25, ((entry.glowColor >>> 24) & 0xff) / 10);
  }
  return layer;
}

// ---- What the capture does not hold (invented) ----

const raceText = {
  Argonian: 'Reptilian folk of Black Marsh. They breathe water and shrug off disease.',
  Breton: 'Mixed of man and mer, from High Rock. Born to magic, and hard for it to harm.',
  'Dark Elf': 'The Dunmer of Morrowind. Fire does them little harm, and their ancestors guard them.',
  'High Elf': 'The Altmer of the Summerset Isles. Their gift for magic outstrips every other race.',
  Imperial: 'Natives of Cyrodiil, at home in trade and in the legion. Gold seems to find them.',
  Khajiit: 'The cat folk of Elsweyr. They see in the dark and strike hard with their claws.',
  Nord: 'Tall, fair folk of Skyrim. Cold barely touches them, and their voice can turn a foe to flight.',
  Orc: 'The Orsimer of the Wrothgarian mountains. Fearsome smiths, and in battle a berserk fury.',
  Redguard: 'Warriors of Hammerfell. They fight long and hard, and fall into a burst of stamina.',
  'Wood Elf': 'The Bosmer of Valenwood. The best archers in Tamriel, and at ease among the beasts.',
};
const raceArt = (name) => (raceText[name] ? `race-${name.toLowerCase().replace(/ /g, '-')}` : undefined);
const raceEditor = (name) => name.replace(/ /g, '');

// Head-part lists, as CharGen.GetSliderPartData gives them: in the slider's order, the value is the place.
// Vanilla first, then the load order's mods. Each source: [plugin, editorId prefix, name prefix, how many].
const partSources = {
  Hair: [
    ['Skyrim.esm', 'HairMaleNord', 'Hair Male Nord', 20],
    ['Skyrim.esm', 'HairMaleImperial', 'Hair Male Imperial', 8],
    ['Skyrim.esm', 'HairMaleRedguard', 'Hair Male Redguard', 8],
    ['Skyrim.esm', 'HairMaleElder', 'Hair Male Elder', 6],
    ['Dawnguard.esm', 'DLC1HairMaleVampire', 'Hair Male Vampire', 4],
    ['Dragonborn.esm', 'DLC2HairMaleDunmer', 'Hair Male Dunmer', 6],
    ['HDT-SMP Racemenu Hairs and Wigs.esp', 'HDTWarriorBraid', 'HDT Warrior Braid', 24],
    ['HDT-SMP Racemenu Hairs and Wigs.esp', 'HDTLongLoose', 'HDT Long Loose', 24],
    ['HDT-SMP Racemenu Hairs and Wigs.esp', 'HDTTopknot', 'HDT Topknot', 16],
    ['KS Hairdo\'s.esp', 'KSHairMaleViking', 'KS Viking', 40],
    ['KS Hairdo\'s.esp', 'KSHairMaleRagnar', 'KS Ragnar', 24],
    ['Apachii Sky Hair Male.esp', 'ApachiiHairM', 'Apachii Male', 60],
    ['Salt and Wind.esp', 'SnWHairM', 'Salt and Wind Male', 48],
    ['ManeHair.esp', 'ManeHairMale', 'Mane Male', 64],
    ['Visions Hair Pack.esp', 'VIS2_FDN_HairM', 'Visions Male', 200],
  ],
  'Facial Hair': [
    ['Skyrim.esm', 'BeardMaleNord', 'Beard Male Nord', 18],
    ['Skyrim.esm', 'GoateeMale', 'Goatee Male', 6],
    ['Skyrim.esm', 'MustacheMale', 'Mustache Male', 6],
    ['Dragonborn.esm', 'DLC2BeardMaleRiekling', 'Beard Male Skaal', 4],
    ['Beards.esp', 'BeardsM', 'Beard', 80],
    ['Northborn Beards.esp', 'NBBeard', 'Northborn Beard', 96],
    ['Facial Hair Pack HDT.esp', 'FHPBeardHDT', 'HDT Beard', 120],
  ],
  Scars: [
    ['Skyrim.esm', 'MaleHeadScar', 'Male Head Scar', 12],
    ['Dawnguard.esm', 'DLC1MaleScar', 'Male Scar Vampire Bite', 2],
    ['Battle Scars.esp', 'BScarM', 'Battle Scar', 26],
  ],
  'Eye Color': [
    ['Skyrim.esm', 'MaleEyesHuman', 'Eyes Male Human', 12],
    ['Skyrim.esm', 'MaleEyesHumanBlind', 'Eyes Male Human Blind', 2],
    ['Dawnguard.esm', 'DLC1EyesVampire', 'Eyes Vampire', 4],
    ['The Eyes of Beauty.esp', 'TEOBHumanEyes', 'TEOB Human Eyes', 240],
    ['The Eyes of Beauty - Elves.esp', 'TEOBElfEyes', 'TEOB Elf Eyes', 120],
    ['Mature Skin Eyes.esp', 'MSEyes', 'Mature Skin Eyes', 150],
  ],
  'Brow Type': [
    ['Skyrim.esm', 'MaleBrowsHuman', 'Brows Male Human', 10],
    ['Skyrim.esm', 'MaleBrowsElf', 'Brows Male Elf', 6],
    ['Brows.esp', 'Brows', 'Brows', 150],
    ['Kalilies Brows.esp', 'KaliliesBrowM', 'Kalilies Brows Male', 131],
  ],
};
const eyeColors = ['Brown', 'Blue', 'Grey', 'Green', 'Hazel', 'Amber', 'Ice', 'Dark Brown', 'Light Blue', 'Steel', 'Violet', 'Gold'];

function partList(kind, length, rand, { weird = false } = {}) {
  const items = [];
  const sources = partSources[kind] ?? partSources.Hair;
  for (let round = 0; items.length < length; round++) {
    for (const [plugin, editorPrefix, namePrefix, count] of sources) {
      for (let n = 1; n <= count && items.length < length; n++) {
        const at = n + round * count;
        let name = `${namePrefix} ${pad(at)}`;
        if (kind === 'Eye Color') name = `${namePrefix} ${pick(rand, eyeColors)} ${pad(at)}`;
        if (weird && rand() < 0.3) name = `${name} — ${pick(rand, weirdBits)}`;
        if (weird && rand() < 0.08) name = name.repeat(3);
        items.push({ name, editorId: `${editorPrefix}${pad(at)}`, plugin: weird && rand() < 0.1 ? `${pick(rand, weirdPlugins)}` : plugin });
      }
      if (items.length >= length) break;
    }
  }
  return items;
}

const weirdBits = [
  'Ærwyn\'s Ölgård',
  '<font color="#ff0000">Red</font>',
  'Fish & Chips',
  'Ýmir-Þórr',
  '50% off $5',
  '"quoted"',
  'Ŝkåld',
  'a | pipe',
  'Long name to see whether a picker row wraps or cuts the text it is given',
];
const weirdPlugins = ['Ærwyn\'s Ölgård Hairs & Wigs [SMP] - Patched for Sexy Physics, Version 2.3.esp', '<b>Bold</b>.esp', 'Hair.esl'];

// OBody's presets (invented, HIMBO's own names and a few made by hand).
const bodyPresets = {
  names: ['HIMBO Default', 'HIMBO Hugh', 'HIMBO Hideo', 'HIMBO Hassan', 'HIMBO Samuel', 'HIMBO Lean Hunter', 'HIMBO Brawler', 'HIMBO Old Soldier', 'HIMBO Smith', 'HIMBO Scholar', 'HIMBO Chubby Innkeeper', 'Heath - Nordic Warrior'],
  current: 'HIMBO Default',
};

// Presets in Data\SKSE\Plugins\CharGen\Presets (invented). modified is seconds since 1970, newest first.
function presetsOf(names, rand, { from = 1784000000, mods = typicalMods, races = ['Nord'] } = {}) {
  let when = from;
  return names.map((name, at) => {
    when -= Math.floor(3600 + rand() * 86400 * 6);
    const needs = mods.filter(() => rand() < 0.35);
    // A few need plugins the load order lacks.
    if (at % 7 === 3) needs.push({ name: pick(rand, missingMods), loaded: false });
    return {
      file: `${name}.jslot`,
      name,
      modified: when,
      details: {
        race: at % 5 === 4 ? pick(rand, races) : races[0],
        sex: at % 9 === 8 ? 1 : 0,
        parts: [`HairMaleNord${pad(1 + (at % 20))}`, `BeardMaleNord${pad(1 + (at % 18))}`, `MaleEyesHuman${pad(1 + (at % 12))}`, `MaleBrowsHuman${pad(1 + (at % 10))}`],
        tints: 8 + Math.floor(rand() * 20),
        morphs: 40 + Math.floor(rand() * 180),
        sculpt: rand() < 0.4,
        mods: needs,
      },
    };
  });
}
const typicalMods = [
  { name: 'Skyrim.esm', loaded: true },
  { name: 'HDT-SMP Racemenu Hairs and Wigs.esp', loaded: true },
  { name: 'KS Hairdo\'s.esp', loaded: true },
  { name: 'The Eyes of Beauty.esp', loaded: true },
  { name: 'Northborn Beards.esp', loaded: true },
  { name: 'Brows.esp', loaded: true },
];
const missingMods = ['Kalilies Brows.esp', 'Beards by Northborn Old.esp', 'SG Hair Pack 2017.esp', 'Elves Remastered.esp'];
const typicalPresetNames = [
  'Heath - Nord Warrior',
  'Heath - Grey Beard',
  'Visions - Aldric',
  'Visions - Torvald',
  'Foundation - Brandr',
  'Foundation - Hroki',
  'Ulfric Lookalike',
  'Bandit Chief',
  'Old Hunter of the Pale',
  'Scarred Mercenary',
  'Young Farmhand',
  'Companion Recruit',
  'Stormcloak Veteran',
  'Imperial Deserter',
  'Clean Shaven',
  'Wild Mountain Man',
  'Skaal Elder',
  'Dawnguard Hunter',
  'Thalmor Prisoner',
  'Smith from Riverwood',
  'Bard College Dropout',
  'Default Nord Male',
  'Test - Sculpt Only',
  'Test - Big Head',
  'backup 3',
];

// skee's sculpt editor (invented): its brushes, the head's meshes, its history.
const range = (value, min, max, step) => ({ value, min, max, step });
const unused = () => range(0, 0, 0, 0);
function brushes() {
  return [0, 1, 2, 3, 4, 5].map((type) => ({
    type,
    radius: range(0.5, 0.01, 2, 0.01),
    strength: type < 2 ? unused() : range(type === 5 ? 0.05 : 0.01, 0.001, 1, 0.001),
    falloff: type < 2 ? unused() : range(1, 0, 1, 0.001),
    mirror: true,
  }));
}
function editorOf(model, parts, { meshes, history, limit = 512 } = {}) {
  const raceName = model.races.find((race) => race.id === model.race)?.name ?? 'Nord';
  const sex = model.sex ? 'Female' : 'Male';
  const chosen = (label) => {
    const control = model.controls.find((one) => one.label === label && one.kind === 'part');
    return control ? parts[control.id]?.[Math.round(control.value)]?.editorId : undefined;
  };
  const mesh = (name, vertices, more) => ({ name, visible: true, wireframe: false, locked: true, morphable: true, vertices, ...more });
  const list = meshes ?? [
    mesh(`${sex}Head${raceEditor(raceName)}`, 1906, { locked: false }),
    mesh(chosen('Eye Color') ?? `${sex}EyesHumanBrown`, 384),
    mesh(chosen('Brow Type') ?? `${sex}BrowsHuman01`, 160),
    mesh(`${sex}MouthHumanoidDefault`, 1146),
    mesh(chosen('Hair') ?? `Hair${sex}Nord01`, 4212, { morphable: false }),
    mesh(chosen('Facial Hair') ?? 'BeardMaleNord01', 2388, { morphable: false }),
    mesh(chosen('Scars') ?? `${sex}HeadScar01`, 96),
  ];
  return {
    on: false,
    width: 768,
    height: 768,
    brush: 2,
    brushes: brushes(),
    meshes: list.map((one, index) => ({ index, ...one })),
    history: { at: history ? history.length - 41 : -1, limit, items: history ?? [] },
  };
}

// Head .nif files under Data\SKSE\Plugins\CharGen\, with the shapes each holds (invented).
const importsOf = (face) => ({
  'SKSE\\Plugins\\CharGen\\Head_2026-07-14_21-08-55.nif': [
    { index: 0, name: face, vertices: 1906 },
    { index: 1, name: 'MaleEyesHumanBrown', vertices: 384 },
    { index: 2, name: 'MaleMouthHumanoidDefault', vertices: 1146 },
  ],
  'SKSE\\Plugins\\CharGen\\Exported\\Torvald.nif': [
    { index: 0, name: 'MaleHeadNord', vertices: 1906 },
    { index: 1, name: 'BrowsTorvald', vertices: 160 },
  ],
  'SKSE\\Plugins\\CharGen\\HighPolyHead_Aldric.nif': [{ index: 0, name: 'HighPolyHead', vertices: 7268 }],
});
const importFilesOf = (imports) => Object.keys(imports).map((path) => ({ path, name: path.split('\\').pop() }));

// ---- typical: the capture ----

function fromCapture({ sex = 0, raceName = 'Nord', name = 'Prisoner', rand }) {
  const categories = capture.categories;
  const tabs = categories.map(tabOf);
  const catalogs = Object.fromEntries(listArea.map((area, at) => [area, catalogOf(capture.makeup[at])]));

  // The head-part lists first, as long as each part control's range.
  const parts = {};
  for (const entry of capture.entries) {
    if (entry.type === 2 && entry.callbackName === 'ChangeHeadPart') parts[String(entry.sliderID)] = partList(entry.text, entry.max + 1, rand);
  }

  const races = capture.entries
    .filter((entry) => entry.type === 1)
    .map((entry) => ({ id: entry.raceID, name: unkey(entry.text), description: raceText[unkey(entry.text)], art: raceArt(unkey(entry.text)) }));
  const controls = capture.entries.filter((entry) => entry.type === 2).map((entry) => controlOf(entry, categories, tabs, parts));
  const layers = capture.entries.filter((entry) => entry.type >= 3 && entry.type <= 7).map((entry) => layerOf(entry, catalogs));

  const model = {
    serial: 1,
    name,
    newGame: true,
    limited: false,
    sex,
    race: races.find((race) => race.name === raceName).id,
    races,
    tabs,
    controls,
    layers,
    catalogs: Object.fromEntries(Object.entries(catalogs).map(([area, list]) => [area, list.length])),
    bodyPresets: copy(bodyPresets),
    sculpt: { available: true, export: true },
    stage: { light: false, undressed: false, frozen: false, zoomed: false, compare: false },
    pending: false,
  };
  return { model, catalogs, parts };
}

function typicalScenario() {
  const rand = seeded(1187);
  const { model, catalogs, parts } = fromCapture({ rand });
  const imports = importsOf('MaleHeadNord');
  return {
    model,
    catalogs,
    parts,
    presets: presetsOf(typicalPresetNames, rand),
    editor: editorOf(model, parts),
    imports,
    importFiles: importFilesOf(imports),
    // What the "Mod sliders arrive" event adds: a mod's category and its sliders (invented).
    lateMods: {
      tabs: [{ id: 'mod:rsm_ears', label: 'EARS', kind: 'controls', mod: true }],
      controls: ['Ear Size', 'Ear Point', 'Ear Tilt', 'Ear Lobe', 'Ear Height', 'Ear Depth'].map((label, at) => ({
        id: String(1141 + at),
        label,
        tabs: ['mod:rsm_ears'],
        kind: 'slider',
        value: 0,
        min: -1,
        max: 1,
        step: 0.01,
        source: 'mod',
      })),
    },
  };
}

// ---- vanilla: RaceMenu alone ----

function vanillaScenario() {
  const data = typicalScenario();
  const { model } = data;
  // Only the game's categories, and the game's controls with RaceMenu's own (its expressions and part pickers):
  // no morph packs, no body scales, no HIMBO.
  model.tabs = model.tabs.filter((tab) => !tab.mod);
  const rawOf = new Map(capture.entries.filter((entry) => entry.type === 2).map((entry) => [String(entry.sliderID), entry.rawText]));
  model.controls = model.controls.filter((control) => control.source === 'game' || /^\$(EXPR|RM)_/.test(rawOf.get(control.id)));
  // The game's own head parts: far fewer.
  const vanillaParts = { 6: 13, 9: 36, 10: 30, 13: 14, 20: 16 };
  for (const [id, length] of Object.entries(vanillaParts)) {
    data.parts[id] = data.parts[id].slice(0, length);
    const control = model.controls.find((one) => one.id === id);
    control.max = length - 1;
    control.value = Math.min(control.value, length - 1) % length;
    control.part = data.parts[id][control.value].name;
  }
  // The war paints: RaceMenu's own four, and the race's tint masks the capture's layers name. RaceMenu's blank
  // overlay in each overlay catalog.
  const masks = capture.entries.filter((entry) => entry.type === 3 && /Character Assets\\TintMasks/i.test(entry.texture));
  data.catalogs.warpaint = [
    ...data.catalogs.warpaint.filter((one) => /Character Assets\\TintMasks\\(BeautyMark|DragonTattoo)/i.test(one.texture)),
    ...['MaleHeadWarPaint_01', ...masks.map((entry) => entry.text)].map((name) => ({ name, texture: `Actors\\Character\\Character Assets\\TintMasks\\${name}.dds` })),
  ];
  for (const area of ['body', 'hand', 'feet', 'face']) data.catalogs[area] = data.catalogs[area].filter((one) => isBlank(one.texture));
  for (const layer of model.layers) {
    if (layer.area !== 'warpaint') continue;
    let at = data.catalogs.warpaint.findIndex((one) => one.name === layer.textureName);
    if (at < 0) {
      // A mod's paint in the capture: the vanilla mask of that slot instead, unseen.
      at = data.catalogs.warpaint.findIndex((one) => one.name === `MaleHeadWarPaint_${pad(layer.slot + 1)}`);
      layer.color = '#00FFFFFF';
    }
    layer.texture = at;
    if (at >= 0) layer.textureName = data.catalogs.warpaint[at].name;
    else delete layer.textureName;
  }
  model.catalogs = Object.fromEntries(Object.entries(data.catalogs).map(([area, list]) => [area, list.length]));
  delete model.bodyPresets; // OBody is not installed
  data.presets = [];
  data.imports = {};
  data.importFiles = [];
  data.editor = editorOf(model, data.parts);
  delete data.lateMods;
  return data;
}

// ---- empty: the mod sliders are not there yet ----

function emptyScenario() {
  const data = typicalScenario();
  const { model } = data;
  // What arrives 1.5 s after the page is shown: the model's tabs and controls as in typical.
  data.late = { tabs: copy(model.tabs), controls: copy(model.controls) };
  model.tabs = model.tabs.filter((tab) => !tab.mod);
  model.controls = model.controls.filter((control) => control.source !== 'mod');
  model.pending = true;
  return data;
}

// ---- limited: opened again later in the game, without race change ----

function limitedScenario() {
  const data = typicalScenario();
  const { model } = data;
  model.limited = true;
  model.newGame = false;
  model.name = "Ysolda's Friend";
  model.tabs = model.tabs.filter((tab) => tab.id !== 'race');
  return data;
}

// ---- stress: the unkind case ----

const longWords = [
  'Superior Extended Upper Eyelid Crease Depth',
  'Asymmetric Left Cheekbone Prominence Adjustment',
  'Nasolabial Fold Intensity (High Poly Head Only)',
  'Ærwyn\'s Ölgård Jawline Sharpness',
  '<font color="#ff0000">Red Morph</font>',
  'Fish & Chips Belly',
  '$RSM_UNTRANSLATED_KEY',
  'Ýmir-Þórr Brow Ridge',
  'Costs $5 | Pipe In Label',
  'Breast Size',
  'Thigh Gap',
];
const modNames = [
  'Bijin Skin Body Morphs',
  'High Poly Head Expanded Sliders',
  'Expressive Facegen Morphs',
  'Ærwyn\'s Ölgård Racemenu Addon',
  '<b>Markup</b> & Friends',
  'RSM_UNTRANSLATED_CATEGORY',
  'A Very Long Category Name From A Mod That Did Not Think About How Wide A Tab Can Be',
];

function stressScenario() {
  const rand = seeded(9001);
  const base = fromCapture({ rand, sex: 1, name: 'Ærwyn Ölgård-Stormcloak, Thane of Every Hold & Then Some <b>Bold</b> | Pipe' });
  const { model, catalogs, parts } = base;
  const categories = capture.categories;

  // Float32 noise, as the film really sends its numbers.
  const exactOf = new Map(capture.entries.filter((entry) => entry.type === 2).map((entry) => [String(entry.sliderID), entry]));
  for (const control of model.controls) {
    const entry = exactOf.get(control.id);
    if (entry && control.kind === 'slider') Object.assign(control, { value: entry.position, step: entry.interval });
  }

  // 40 races: the ten, and 30 a mod adds, with no art and some with no description.
  const modRaces = [
    'Ohmes-Raht (Elsweyr\'s Desert Cats, Playable, Vampire-Compatible Edition)',
    'Dremora',
    'Snow Elf',
    'Lykaios',
    'Vaermina\'s Chosen — Ærwyn Variant',
    'Kygarra',
    '<i>Italic</i> Race',
    'Fish & Chips Folk',
  ];
  for (let at = 0; at < 30; at++) {
    const name = at < modRaces.length ? modRaces[at] : `Custom Race ${pad(at)} ${at % 3 ? 'Plus' : 'From A Mod With A Very Long Name Indeed'}`;
    const race = { id: 100 + at, name };
    if (at % 4) race.description = at % 6 === 1 ? 'A race a mod adds. '.repeat(12).trim() : 'A race a mod adds.';
    model.races.push(race);
  }

  // 63 mod tabs.
  const modTabs = [];
  for (let at = 0; at < 63; at++) {
    const label = at < modNames.length ? modNames[at] : `${pick(rand, ['RSM', 'MORPHS', 'Body', 'Face', 'Skee'])} ${pick(rand, ['Extra', 'Sliders', 'Expanded', 'Plus'])} ${pad(at)}`;
    modTabs.push({ id: `mod:rsm_stress_${pad(at)}`, label, kind: 'controls', mod: true });
  }
  model.tabs.push(...modTabs);

  // ~1500 controls: the capture's 404, and 1100 more from mods.
  let id = 2000;
  for (let at = 0; at < 1100; at++) {
    const words = `${pick(rand, longWords)} ${pick(rand, longWords)} ${pick(rand, longWords)}`;
    const label = at % 50 === 7 ? 'Breast Size' : at % 50 === 8 ? 'Height' : words.length < 80 ? `${words} ${pick(rand, longWords)}` : words;
    const inTabs = at % 25 === 3 ? [] : modTabs.filter(() => rand() < 0.03).map((tab) => tab.id);
    if (!inTabs.length && at % 25 !== 3) inTabs.push(modTabs[at % modTabs.length].id);
    const roll = rand();
    const control = { id: String(id++), label, tabs: inTabs, kind: 'slider', value: 0, min: -1, max: 1, step: 0.01, source: 'mod' };
    if (roll < 0.08) {
      const min = rand() < 0.5 ? -1 : 0;
      Object.assign(control, { kind: 'steps', none: min === -1, min, max: 1 + Math.floor(rand() * 40), value: min, step: 1 });
    }
    else if (at % 300 === 5) Object.assign(control, { kind: 'part', min: 0, max: 599, value: Math.floor(rand() * 600), step: 1 });
    else if (roll < 0.14) Object.assign(control, { kind: 'tint', min: 0, max: 30, value: 3, step: 1, color: `#${pad(Math.floor(rand() * 256).toString(16).toUpperCase())}A0806A`, tint: roll < 0.12 ? 128 : 7 });
    else Object.assign(control, { value: rand() * 2 - 1, min: -100000, max: 100000, step: 0.0001 });
    model.controls.push(control);
  }

  // Every part control's list is 600 long.
  for (const control of model.controls) {
    if (control.kind !== 'part') continue;
    control.max = 599;
    control.value = Math.min(control.value, 599);
    parts[control.id] = partList(control.label in partSources ? control.label : 'Hair', 600, rand, { weird: true });
    control.part = parts[control.id][control.value].name;
  }

  // 3000 war paints, and more overlay slots with long texture names.
  const paints = [];
  for (let at = 0; at < 3000; at++) {
    const name = at % 13 === 0 ? `${pick(rand, longWords)} ${pick(rand, longWords)} War Paint ${at}` : at % 41 === 0 ? `$WP_UNTRANSLATED_${at}` : `War Paint ${pad(at, 4)} ${pick(rand, weirdBits)}`;
    paints.push({ name: name.replace(/^\$/, ''), texture: `Actors\\Character\\Overlays\\Stress\\${pad(Math.floor(at / 100))}\\paint_${pad(at, 4)}.dds` });
  }
  catalogs.warpaint = paints;
  for (let slot = 3; slot < 12; slot++) {
    const texture = slot % 2 ? -1 : 100 + slot;
    const layer = { id: `body:${slot}`, area: 'body', slot, texture, color: '#FF336699', glow: '#33CCFF', glowStrength: slot * 2 };
    if (texture >= 0) layer.textureName = `${catalogs.body[texture % catalogs.body.length].name} ${'with a very long name '.repeat(3)}`;
    if (texture >= 0) layer.texture = texture % catalogs.body.length;
    model.layers.push(layer);
  }
  for (const layer of model.layers) {
    if (layer.area === 'warpaint' && layer.texture >= 0) {
      layer.texture = (layer.slot * 199) % paints.length;
      layer.textureName = paints[layer.texture].name;
    }
  }
  model.catalogs = Object.fromEntries(Object.entries(catalogs).map(([area, list]) => [area, list.length]));

  delete model.bodyPresets;
  delete model.stage.compare;

  // 400 presets with long names.
  const presetNames = [];
  for (let at = 0; at < 400; at++) {
    presetNames.push(
      at % 10 === 0
        ? `${pick(rand, longWords)} - ${pick(rand, longWords)} - final FINAL v${at}`
        : `${pick(rand, ['Nord', 'Breton', 'Dunmer', 'Altmer', 'Khajiit'])} ${pick(rand, ['Warrior', 'Mage', 'Thief', 'Bard', 'Hunter'])} ${pad(at, 3)}${at % 7 === 0 ? ' & ' + pick(rand, weirdBits) : ''}`,
    );
  }
  const presets = presetsOf(presetNames, rand, { races: ['Nord', 'Ohmes-Raht (Elsweyr\'s Desert Cats, Playable, Vampire-Compatible Edition)', 'Dremora'] });

  // 12 meshes, 300 history items (the last 40 undone).
  const meshNames = ['FemaleHeadNord', 'FemaleEyesHumanBrown', 'FemaleBrowsHuman03', 'FemaleMouthHumanoidDefault', 'HDTWarriorBraid12', 'FemaleHeadScar04', 'Ærwyn\'s Ölgård Circlet & Veil (SMP)', 'HighPolyHead_Teeth', 'HighPolyHead_Tongue', 'EyelashesFemale', 'Earrings <b>Gold</b>', 'A Very Long Mesh Name From A Mod That Packs Every Detail Into Its Editor ID'];
  const meshes = meshNames.map((name, at) => ({ name, visible: at !== 9, wireframe: at === 1, locked: at !== 0 && at !== 7, morphable: at !== 4 && at !== 6, vertices: [7268, 384, 160, 1146, 9812, 96, 3120, 2210, 880, 640, 412, 15][at] }));
  const kinds = ['stroke', 'stroke', 'stroke', 'mask', 'clear', 'import'];
  const history = [];
  for (let at = 0; at < 300; at++) {
    const kind = at % 37 === 36 ? 'clear' : at % 53 === 52 ? 'import' : pick(rand, kinds.slice(0, 4));
    const brush = kind === 'mask' ? (rand() < 0.7 ? 0 : 1) : kind === 'stroke' ? 2 + Math.floor(rand() * 4) : 2;
    history.push({ brush, vertices: Math.floor(rand() * 2000), mirror: rand() < 0.6, part: kind === 'clear' ? 'all' : pick(rand, meshNames), kind });
  }
  const imports = {};
  for (let at = 0; at < 30; at++) {
    imports[`SKSE\\Plugins\\CharGen\\Exported\\${at % 4 ? '' : 'A Folder With A Long Name\\'}Head_${pad(at)}${at % 5 ? '' : ' Ærwyn & <b>'}.nif`] = Array.from({ length: 1 + (at % 6) }, (_, index) => ({
      index,
      name: index ? meshNames[index % meshNames.length] : 'FemaleHeadNord',
      vertices: index ? meshes[index % meshes.length].vertices : at % 2 ? 7268 : 1906,
    }));
  }

  return {
    model,
    catalogs,
    parts,
    presets,
    editor: editorOf(model, parts, { meshes, history, limit: 512 }),
    imports,
    importFiles: importFilesOf(imports),
  };
}

const fixture = {
  menu: 'racemenu',
  invented: true,
  note:
    "Typical's tabs, controls, layers and paint catalogs are a capture of RaceMenu's own lists in Heath's game (July 2026, fixtures/build/racemenu-capture.json); the head-part lists, presets, race descriptions, OBody presets and sculpt editor are invented. Written by fixtures/build/racemenu.mjs, which is where to change it.",
  scenarios: {
    typical: { label: "Heath's load order (July capture)", data: typicalScenario() },
    vanilla: { label: 'Vanilla game, no mods', data: vanillaScenario() },
    empty: { label: 'Mod sliders still loading', data: emptyScenario() },
    limited: { label: 'Opened without race change', data: limitedScenario() },
    stress: { label: '1500 sliders, 63 mod tabs, 3000 paints, long names, odd characters', data: stressScenario() },
  },
};

// Every control has a kind the contract knows, a part list as long as its range, and no tab the model lacks.
for (const [id, { data }] of Object.entries(fixture.scenarios)) {
  const tabIds = new Set(data.model.tabs.map((tab) => tab.id));
  const ids = new Set();
  for (const control of data.model.controls) {
    if (!['sex', 'slider', 'steps', 'part', 'tint'].includes(control.kind)) throw new Error(`${id}: ${control.id} has the kind ${control.kind}`);
    if (ids.has(control.id)) throw new Error(`${id}: two controls are ${control.id}`);
    ids.add(control.id);
    const unknown = control.tabs.filter((tab) => !tabIds.has(tab) && !(id === 'limited' && tab === 'race'));
    if (unknown.length) throw new Error(`${id}: ${control.id} is in ${unknown}, which the model lacks`);
    if (control.kind === 'part' && data.parts[control.id]?.length !== control.max + 1) throw new Error(`${id}: ${control.id}'s list is not max + 1 long`);
  }
  for (const layer of data.model.layers) {
    if (layer.texture >= (data.catalogs[layer.area]?.length ?? 0)) throw new Error(`${id}: ${layer.id}'s texture is past its catalog`);
  }
}

// Short values on one line, long ones a member to a line: the file can be read and compared.
function written(value, indent = '') {
  const flat = JSON.stringify(value);
  if (flat.length <= 150 || typeof value !== 'object' || value === null) return flat;
  const inner = `${indent} `;
  if (Array.isArray(value)) return `[\n${value.map((item) => inner + written(item, inner)).join(',\n')}\n${indent}]`;
  return `{\n${Object.entries(value)
    .map(([name, member]) => `${inner}${JSON.stringify(name)}: ${written(member, inner)}`)
    .join(',\n')}\n${indent}}`;
}

const text = `${written(fixture)}\n`;
if (JSON.stringify(JSON.parse(text)) !== JSON.stringify(fixture)) throw new Error('the file as laid out does not read back as the fixture');
writeFileSync(new URL('../racemenu.json', import.meta.url), text);
for (const [id, { data }] of Object.entries(fixture.scenarios)) {
  const { model } = data;
  console.log(
    `${id}: ${model.tabs.length} tabs (${model.tabs.filter((tab) => tab.mod).length} mod), ${model.controls.length} controls, ${model.layers.length} layers, ` +
      `catalogs ${JSON.stringify(model.catalogs)}, ${data.presets.length} presets, ${model.races.length} races`,
  );
}
console.log(`racemenu.json: ${(text.length / 1024 / 1024).toFixed(2)} MB`);
