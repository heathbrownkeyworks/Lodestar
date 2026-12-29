// Writes ../uiext.json, the scenarios of UIExtensions' menus: node fixtures/build/uiext.mjs
// Invented data, built as the surveyed mods' scripts build their menus (build/uiext-survey/psc/): Phenderix
// Weather Changer's weathers, The New Gentleman's sizes, Poser Hotkeys' paged faces, AddItemMenu's mods, A
// Horse's Life's wheels and CBBE's preset name. Their $ keys are given made-up English in "translations".
// The same file every run: nothing random, no dates. What each field is for is said at the top of
// src/menus/uiext.js.
import { writeFileSync } from 'node:fs';

const file = new URL('../uiext.json', import.meta.url);

// ---- How a mod fills a list: UIListMenu.AddEntryItem, which numbers the entries from 0 as their ids ----

// [text, parent] pairs, or a text alone for the top level; the id of each is its place, as AddEntryItem gives.
function listCalls(items, sort = false) {
  const entries = items.map((item, id) => {
    const [text, parent = -1, callback = -1, children = false] = Array.isArray(item) ? item : [item];
    return `${text};;${parent};;${id};;${callback};;${children ? 1 : 0}`;
  });
  // The script sends the entries in calls of 32 at most, then the sorting.
  const calls = [];
  for (let i = 0; i < entries.length; i += 32) calls.push(['LM_AddTreeEntries', ...entries.slice(i, i + 32)]);
  calls.push(['LM_SetSortingEnabled', sort]);
  return calls;
}

// A list menu. more: entries the mod adds while it is up; then: the menu each answer leads to.
const list = (mod, items, { sort = false, more, then } = {}) => ({ mod, movie: 'listmenu', calls: listCalls(items, sort), ...(more ? { more } : {}), ...(then ? { then } : {}) });

// Entries added later, numbered on from `from`: [text, parent, children].
const moreEntries = (from, items) => [['LM_AddTreeEntries', ...items.map(([text, parent = -1, children = false], i) => `${text};;${parent};;${from + i};;-1;;${children ? 1 : 0}`)]];

// A tree: [{ text, children: [...] }], numbered depth first as a script adding a parent before its children does.
function tree(nodes) {
  const items = [];
  const add = (node, parent) => {
    const id = items.length;
    items.push([node.text, parent, -1, !!node.children?.length]);
    for (const child of node.children ?? []) add(typeof child === 'string' ? { text: child } : child, id);
  };
  for (const node of nodes) add(node, -1);
  return items;
}

// ---- The wheel: UIWheelMenu's eight places ----

const eight = (values, fill) => Array.from({ length: 8 }, (_, i) => values[i] ?? fill);

// options: [{ text, label, icon, iconColor, textColor, enabled }] for places 0 to 7; a missing one is empty.
function wheel(mod, options, selected = 0, form = null, extra = {}) {
  const at = (key, fill) => eight(options.map((option) => option?.[key]), fill);
  return {
    mod,
    movie: 'wheelmenu',
    calls: [
      ['setWheelOptionsEnabled', ...at('enabled', 0).map((on) => (on ? 1 : 0))],
      ['setWheelForm', form],
      ['setWheelOptions', ...at('text', '')],
      ['setWheelOptionLabels', ...eight(options.map((option) => option?.label ?? option?.text), '')],
      ['setWheelOptionIcons', ...at('icon', '')],
      ['setWheelOptionIconColors', ...at('iconColor', 0xffffff)],
      ['setWheelSelection', selected, false],
      ['setWheelOptionTextColors', ...at('textColor', 0xffffff)],
    ],
    ...extra,
  };
}

// A Horse's Life's createOption: the name as both text and label, grey and not enabled when it cannot be done.
const ahl = (text, enabled) => ({ text, label: text, enabled, ...(enabled ? {} : { textColor: 5855577 }) });

// A text entry, starting with `start`. more and then as for a list.
const text = (mod, start, extra = {}) => ({ mod, movie: 'textentrymenu', calls: [['setTextEntryMenuText', start]], ...extra });

// ---- The made-up English for the mods' $ keys ----

const translations = {
  $Group: 'Group',
  $TNG_ASS: 'Choose a size for',
  $TNG_SRS: 'Use a random size',
  $TNG_SDC: 'Use the default size',
  $TNG_XS: 'Extra Small',
  $TNG_S: 'Small',
  $TNG_M: 'Average',
  $TNG_L: 'Large',
  $TNG_XL: 'Extra Large',
  $PHK_M_REMOVEFACEMENU: '[ Face packs ]',
  $PHK_M_NEXTPAGEMENU: 'Next page >>',
  $PHK_M_PREVIOUSPAGEMENU: '<< Previous page',
  $PHK_M_SEARCHFACEMENU: 'Search for a face...',
  $PHK_M_CATEGORYMENU: 'Back to the categories',
};

// ---- Phenderix Weather Changer: every weather starts with a space, and Exit is the last ----

const weathers = [
  'Clear', 'Clear Variant 1', 'Clear Variant 2', 'Clear Variant 3', 'Cloudy', 'Cloudy Variant 1', 'Dark Clouds', 'Dark Blue Cloudy',
  'Fog', 'Fog Variant 1', 'Fog Variant 2', 'Storm Blowing Grass', 'Storm Rain', 'Storm Rain Overcast', 'Storm Snow', 'Aurora',
  'Volcanic Ash', 'Apocrypha', 'Eclipse', 'Blackreach', 'Sovngarde Clear', 'Sovngarde Dark', 'Sovngarde Fog', 'Exit',
].map((name) => ` ${name}`);

// ---- Poser Hotkeys Plus: a face pack's faces, a page at a time, with its own entries round them ----

const faces = [
  'Happy', 'Smile Wide', 'Smirk', 'Grin', 'Laugh', 'Shy Smile', 'Wink Left', 'Wink Right', 'Pout', 'Surprised', 'Shocked', 'Sad',
  'Crying', 'Angry', 'Furious', 'Disgust', 'Sleepy', 'Bored', 'Kiss', 'Tongue Out', 'Thinking', 'Worried',
];
const power = [60, 80, 45, 70, 100, 35, 50, 50, 40, 90, 100, 55, 85, 75, 100, 65, 30, 20, 60, 70, 40, 50];
const face = (i) => `${i === 1 ? '* ' : ''}${faces[i]} (PWR:${power[i]})`;
const posePage = (page) => {
  const first = (page - 1) * 12;
  const shown = faces.slice(first, first + 12).map((_, i) => face(first + i));
  return [
    '$PHK_M_REMOVEFACEMENU',
    ...shown,
    ...(first + 12 < faces.length ? ['$PHK_M_NEXTPAGEMENU'] : []),
    ...(page > 1 ? ['$PHK_M_PREVIOUSPAGEMENU'] : []),
    '$PHK_M_SEARCHFACEMENU',
    '$PHK_M_CATEGORYMENU',
  ];
};

// ---- AddItemMenu: mods, their kinds of thing, and the things ----

const addItemTree = tree([
  {
    text: 'Skyrim.esm',
    children: [
      { text: 'Weapons', children: ['Iron Sword', 'Steel Greatsword', 'Daedric Dagger', 'Ebony Bow', 'Glass Mace', 'Dragonbone War Axe'] },
      { text: 'Armor', children: ['Iron Helmet', 'Steel Plate Armor', 'Ebony Gauntlets', 'Dragonscale Boots', 'Glass Shield'] },
      { text: 'Potions', children: ['Potion of Healing', 'Potion of Ultimate Magicka', 'Draught of Resist Fire'] },
      { text: 'Books', children: ['The Lusty Argonian Maid, v1', 'The Book of the Dragonborn', 'Oghma Infinium'] },
    ],
  },
  {
    text: 'Dawnguard.esm',
    children: [
      { text: 'Weapons', children: ['Auriel\'s Bow', 'Dawnguard Rune Axe', 'Crossbow'] },
      { text: 'Armor', children: ['Vampire Royal Armor', 'Dawnguard Heavy Armor'] },
    ],
  },
  { text: 'Dragonborn.esm', children: [{ text: 'Weapons', children: ['Bloodskal Blade', 'Nordic Sword', 'Stalhrim Dagger'] }, { text: 'Misc', children: ['Ash Hopper Jelly'] }] },
  { text: 'CS_Visions.esp', children: [{ text: 'Apparel', children: ['Visions Circlet', 'Visions Travel Cloak'] }] },
]);

// Generated the same each run: two lists of words, walked with fixed steps.
const first = ['Immersive', 'Lanterns of', 'Better', 'Simple', 'Dynamic', 'Ordinator -', 'Legacy of', 'Cutting Room', 'Realistic', 'True', 'Static', 'Missives -', 'Animated', 'Unofficial', 'Hearthfire', 'Wildcat -', 'Sounds of', 'Obsidian', 'Frostfall', 'Campfire'];
const second = ['Armors', 'Skyrim', 'Weapons', 'Dialogue', 'Followers', 'Horses', 'Patrols', 'Citizens', 'Interiors', 'Lighting', 'Weathers', 'Combat', 'Sounds', 'Water', 'Trees', 'Dragons', 'Mounts', 'Clothing', 'Jewelry', 'Kitchens'];
const plugins = Array.from({ length: 150 }, (_, i) => `${first[(i * 7) % first.length]} ${second[(i * 13 + Math.floor(i / 20)) % second.length]}${i % 3 === 0 ? '.esp' : i % 3 === 1 ? '.esl' : '.esm'}`);
// The few made twice by the steps are numbered, as a load order has no plugin twice.
const counted = {};
const mods = plugins.map((name) => {
  counted[name] = (counted[name] ?? 0) + 1;
  return counted[name] > 1 ? name.replace(/\.(es[plm])$/, ` ${counted[name]}.$1`) : name;
});

// ---- The scenarios ----

const scenarios = {
  typical: {
    label: "Phenderix Weather Changer: 24 weathers, from its MCM",
    data: { translations, menus: [list('Phenderix Weather Changer', weathers, { more: moreEntries(weathers.length, [[' Snow Storm Variant 1'], [' Rain Variant 1']]) })] },
  },
  tng: {
    label: 'The New Gentleman: the size list for an actor, from its MCM ($ keys translated)',
    data: {
      translations,
      menus: [list('The New Gentleman', ['$TNG_ASS', 'Ulfric Stormcloak', '$TNG_SRS', '$TNG_SDC', '$TNG_XS', '$TNG_S', '$TNG_M', '$TNG_L', '$TNG_XL'])],
    },
  },
  poser: {
    label: 'Poser Hotkeys Plus: a paged list of faces with its own Next page, Search and Back entries',
    data: {
      translations,
      menus: [
        list('Poser Hotkeys Plus', posePage(1), { then: { 13: 1, 14: 2 } }),
        list('Poser Hotkeys Plus', posePage(2), { then: { 11: 0, 12: 2 } }),
        text('Poser Hotkeys Plus', '', { then: { 1: 3, 0: 0 } }),
        list('Poser Hotkeys Plus', ['$PHK_M_REMOVEFACEMENU', face(0), face(1), face(5), '$PHK_M_SEARCHFACEMENU', '$PHK_M_CATEGORYMENU'], { then: { 4: 2 } }),
      ],
    },
  },
  tree: {
    label: "AddItemMenu: mods, their kinds of thing, and the things, two levels down",
    data: {
      translations,
      menus: [
        list('AddItemMenu', addItemTree, {
          more: moreEntries(addItemTree.length, [['Update.esm', -1, true], ['Misc', addItemTree.length, true], ['Dwemer Cog', addItemTree.length + 1]]),
        }),
      ],
    },
  },
  long: {
    label: "AddItemMenu: 150 mods in load order, for the filter",
    data: { translations, menus: [list('AddItemMenu', mods)] },
  },
  'long-sorted': {
    label: 'The same 150, with the mod asking for them sorted',
    data: { translations, menus: [list('AddItemMenu', mods, { sort: true })] },
  },
  wheel: {
    label: "A Horse's Life: the horse's wheel, with what it cannot do now greyed out",
    data: {
      translations,
      menus: [
        wheel("A Horse's Life", [ahl('Follow', false), ahl('Wait', true), ahl('Trade', true), ahl('Pet ', true), ahl('Feed', false), ahl('Stats', true), ahl('Send Home', true), ahl('Ride', true)], 0, null, {
          more: [['setWheelOptionsEnabled', 1, 1, 1, 1, 0, 1, 1, 1], ['setWheelOptionTextColors', 0xffffff, 0xffffff, 0xffffff, 0xffffff, 5855577, 0xffffff, 0xffffff, 0xffffff]],
        }),
      ],
    },
  },
  'wheel-commands': {
    label: "A Horse's Life: the commands for every horse, four places of eight",
    data: { translations, menus: [wheel("A Horse's Life", [ahl('Follow', true), ahl('Wait', true), ahl('Send Home', true), ahl('Recall', true)])] },
  },
  'wheel-actor': {
    label: 'A follower wheel with an actor: icons, longer labels, and her health, magicka and stamina',
    data: {
      translations,
      menus: [
        wheel(
          'A follower framework',
          [
            { text: 'Talk', label: 'Talk to Lydia', icon: 'talk', enabled: true },
            { text: 'Follow', label: 'Lydia follows you', icon: 'follow', enabled: true },
            { text: 'Wait', label: 'Lydia waits here until you come back', icon: 'wait', enabled: true },
            { text: 'Trade', label: 'Trade items with Lydia', icon: 'trade', enabled: true },
            { text: 'Outfit', label: 'Choose what Lydia wears in town and on the road', icon: 'armor', enabled: true },
            { text: 'Combat', label: 'How Lydia fights: sword and shield', icon: 'weapon_sword', enabled: true, textColor: 0xf2c46b },
            { text: 'Relax', label: 'Lydia sits down and rests', icon: 'rest', enabled: false },
            { text: 'Dismiss', label: 'Part ways with Lydia', icon: 'home', enabled: true, textColor: 0xff8a7a },
          ],
          2,
          { name: 'Lydia', actors: [{ name: 'Lydia', health: 0.82, magicka: 0.35, stamina: 0.64 }] },
        ),
      ],
    },
  },
  'wheel-group': {
    label: 'A follower wheel with a group: four actors, and one place left empty',
    data: {
      translations,
      menus: [
        wheel(
          'A follower framework',
          [
            { text: 'Follow', label: 'Everyone follows you', icon: 'follow', enabled: true },
            { text: 'Wait', label: 'Everyone waits here', icon: 'wait', enabled: true },
            { text: 'Relax', label: 'Everyone sits down and rests', enabled: true },
            { text: 'Spread out', label: 'Keep your distance in a fight', enabled: true },
            { text: 'Stay close', label: 'Stay at your side in a fight', enabled: true },
            { text: 'Trade', label: 'Trade with each in turn', icon: 'trade', enabled: true },
            null,
            { text: 'Dismiss all', label: 'Part ways with everyone', icon: 'home', enabled: true },
          ],
          -1,
          {
            list: true,
            actors: [
              { name: 'Lydia', health: 0.82, magicka: 0.35, stamina: 0.64 },
              { name: 'Serana', health: 1, magicka: 0.91, stamina: 0.48 },
              { name: 'Inigo', health: 0.27, magicka: 0.5, stamina: 0.12 },
              { name: 'Meeko', health: 0.66, magicka: 0, stamina: 1 },
            ],
          },
        ),
      ],
    },
  },
  text: {
    label: "CBBE 3BA: naming a preset, inside RaceMenu (the field starts empty)",
    data: { translations, menus: [text('CBBE 3BA', '', { more: [['setTextEntryMenuText', 'Visions Athletic']] })] },
  },
  search: {
    label: "AddItemMenu's search, with the last search in the field",
    data: { translations, menus: [text('AddItemMenu', 'Daedric')] },
  },
  empty: {
    label: 'A list whose entries all had no text: the movie left them all out',
    data: { translations, menus: [list('A mod', ['', '', ''])] },
  },
  none: {
    label: 'No menu waits: the page draws nothing',
    data: { translations, menus: [] },
  },
  stress: {
    label: 'Unkind list: very long texts, markup and tokens as written, ids that repeat, a deep tree',
    data: {
      translations,
      menus: [
        list('A mod', [
          "<font color='#ff0000' size='28'>Red text</font> written as markup",
          '$Untranslated_Key_That_The_Game_Does_Not_Know',
          'A very long entry: Sovngarde Clear with the aurora at full strength and the Hall of Valor in the distance, as the Nords tell it',
          '&nbsp;&amp; entities stay as they are &lt;b&gt; here',
          '    ',
          ['Deep: Weathers of Solstheim, Blackreach, Apocrypha and the Soul Cairn', -1, -1, true],
          ['Solstheim, with the ash storms that come off Red Mountain and cover Raven Rock for days at a time', 5, -1, true],
          ['Ash storm, heavy', 6],
          ['Ash storm, light, with the sun coming through the haze over the Bulwark', 6],
          ['Blackreach', 5],
          'Iron Sword',
          'Iron Sword',
          ...Array.from({ length: 28 }, (_, i) => `Entry ${String(i + 1).padStart(2, '0')}: ${['Breezehome', 'Honeyside', 'Vlindrel Hall', 'Hjerim', 'Proudspire Manor', 'Lakeview Manor', 'Windstad Manor'][i % 7]} in the Hold of ${['Whiterun', 'the Rift', 'the Reach', 'Eastmarch', 'Haafingar', 'Falkreath', 'Hjaalmarch'][i % 7]}`),
        ]),
      ],
    },
  },
  'stress-wheel': {
    label: 'Unkind wheel: eight places with very long names and labels, markup as written, a bright colour',
    data: {
      translations,
      menus: [
        wheel(
          'A mod',
          [
            { text: 'Summon the Spectral Steed of the Soul Cairn', label: 'Arvak answers from the Soul Cairn and stays until the next dawn, or until he falls in battle', enabled: true },
            { text: "<font color='#ff0000'>Red</font> written as markup", label: '<b>Bold</b> is drawn as written, never run', enabled: true },
            { text: 'Recall every horse you own to the nearest stable in the Hold', enabled: true, textColor: 0x7fdcc0 },
            { text: 'Rename', label: 'Give your horse a new name, up to forty characters, which shows above it', icon: 'horse', enabled: true },
            { text: 'Feed with apples, carrots and a little salt from your pack', enabled: false },
            { text: 'Brush', label: 'Brush your horse down', enabled: true, textColor: 0x101010 },
            { text: 'A name with no spaces at all: Supercalifragilisticexpialidocious_and_more', enabled: true },
            { text: 'Ride', label: 'Mount up', icon: 'horse', enabled: true },
          ],
          7,
          { name: 'Arvak, the Spectral Steed of the Soul Cairn, Bound by the Ideal Masters', actors: [{ name: 'Arvak, the Spectral Steed of the Soul Cairn, Bound by the Ideal Masters', health: 0, magicka: 1, stamina: 0.03 }] },
        ),
      ],
    },
  },
  'stress-text': {
    label: 'Unkind text entry: a very long start text with markup in it',
    data: {
      translations,
      menus: [text('A mod', "<font color='#ff0000'>Visions</font> Athletic preset for the third body, with the weights at seventy and the breasts at forty, as the mod's author made it for the tall Nord women of the Pale")],
    },
  },
  ...papyrusMods(),
};

// ---- The Papyrus mods' CustomMenu screens (docs/design/13-custom-menus.md), as their scripts call their movies ----

function papyrusMods() {
  const homes = {
    ...translations,
    $BIGTRAIT_HOME1: 'Breezehome, Whiterun',
    $BIGTRAIT_HOME1_DESC: 'A small house under Dragonsreach, with a hearth, a bed and a cellar for the cold. The cheapest house in Skyrim, and one that is always warm.',
    $BIGTRAIT_HOME2: 'Honeyside, Riften',
    $BIGTRAIT_HOME2_DESC: 'A cramped house in the Ragged Flagon quarter. It has a good alchemy bench, and the Guild next door is quiet if you are not on their list.',
    $BIGTRAIT_HOME3: 'Vlindrel Hall, Markarth',
    $BIGTRAIT_HOME3_DESC: 'A stone house cut into the rock of the city of the Reach, with a forge at the back.',
    $BIGTRAIT_HOME4: 'Proudspire Manor, Solitude',
    $BIGTRAIT_HOME4_DESC: 'A grand house with three floors and a view of the harbour. It costs what a grand house costs.',
  };
  // QFC: "Name,FormID,Name,FormID,...": every follower, then the ones switched off.
  const roster = (names, off = []) => [
    'getFollowersFromString',
    `${names.map(([name, id]) => `${name},${id}`).join(',')},`,
    off.length ? `${off.map(([name, id]) => `${name},${id}`).join(',')},` : '',
  ];
  const lydia = ['Lydia', 100663296 + 4];
  const serana = ['Serana', 2341234];
  const inigo = ['Inigo', 3912345];
  const squad = (names, off, extra = {}) => ({ mod: 'Swiftly Order Squad', movie: 'mfc_menu', calls: [roster(names, off)], ...extra });

  // Streamlined Fishing: one PushEntry for each, then the sender and Ready.
  const quick = (entries, extra = {}) => ({
    mod: 'Streamlined Fishing',
    movie: 'quickitemmenu',
    calls: [...entries.map(([name, id, equip = 0], i) => ['PushEntry', name, id ?? 0x2000 + i, 'ccBGSSSE001-Fish.esm', equip]), ['SetSenderID', 0x0b000812], ['Ready']],
    ...extra,
  });

  // B612's trait pick, as Traits_QuestScript makes it: <b> around what the description marks.
  const traitNames = ['Addict', 'Adrenaline Rush', 'Angler', 'Au Naturel', 'Bad Natured', 'Bane of the Wicked', 'Bulwark', 'Defiler', 'Disbeliever', 'Disciplined', 'Dovah Tinvaak', 'Druid'];
  const traitTexts = [
    'Potions and poisons work <b>twice as long</b>, and you want them. Without one, your <b>Stamina</b> regenerates slowly.',
    'After you are hit, your <b>Stamina</b> comes back at once for a short while.',
    'You are at home on the water: <b>fish bite sooner</b>, and you swim without tiring.',
    'You fight <b>unarmoured</b>: every piece you wear takes away from the bonus.',
    'People <b>dislike</b> you on sight. <b>Intimidation</b> comes easily.',
    'Your weapons do <b>more damage to the undead</b> and to Daedra.',
    'Your shield and your resolve hold: <b>blocking</b> costs less.',
    'You pay with your life for your power.',
    'You do not pray. <b>Divine</b> blessings find you less often.',
    'You learn every skill <b>a little faster</b>.',
    'The dragon tongue: <b>Shouts</b> recover sooner.',
    'You walk with the wild: animals are <b>not hostile</b>.',
  ];
  const traitItems = (names, texts) => names.map((name, i) => ['addItem', name, texts[i % texts.length], `TraitPics/Traits_${name.replace(/ /g, '')}Ab.dds`]);
  const traits = (items, min, max, extra = {}) => ({ mod: 'Biggie Traits', movie: 'b612_traitsmenut', calls: [...items, ['setMaxSelection', max], ['setMinSelection', min], ['render']], ...extra });

  // Homeowner's purchase screen: setupButtons(ready weapon, activate), then the prices.
  const homeowner = (houses, extra = {}) => ({
    mod: 'Biggie Traits',
    movie: 'homeowner',
    calls: [['setupButtons', 0x13, 0x12], ['setData', houses.map(([price, weekly]) => `|${price},${weekly}`).join('')]],
    ...extra,
  });
  const papers = (figures, extra = {}) => ({ mod: 'Biggie Traits', movie: 'homeownerpapers', calls: [['setData', ...figures]], ...extra });

  // UILib 1: the options as a Papyrus array of 128, which ends in empty strings, then the title and the places.
  const uiList = (mod, title, options, start, dflt, extra = {}) => ({
    mod,
    movie: 'uilib_1_listmenu',
    calls: [['initListData', ...options, ...Array.from({ length: 128 - options.length }, () => '')], ['initListParams', title, start, dflt]],
    ...extra,
  });
  const uiText = (mod, title, initial, extra = {}) => ({ mod, movie: 'uilib_1_textinputmenu', calls: [['initData', title, initial]], ...extra });

  const longTrait = 'Of the many things the old tales say about the Hero who walks out of the cold with nothing but a name that is not hers, one is that her ' + 'footsteps wake what lies beneath. '.repeat(3);

  return {
    squad: {
      label: 'Swiftly Order Squad: Lydia and Inigo on, Serana switched off',
      data: { translations, menus: [squad([lydia, serana, inigo], [serana])] },
    },
    'squad-one': { label: 'Swiftly Order Squad: one follower', data: { translations, menus: [squad([lydia], [])] } },
    'squad-empty': { label: 'Swiftly Order Squad: no follower (the movie showed an empty cross)', data: { translations, menus: [squad([], [])] } },
    'squad-stress': {
      label: 'Swiftly Order Squad: 16 followers, long names, markup as written, a name the movie cut at its comma',
      data: {
        translations,
        menus: [
          squad(
            [
              ['Aela the Huntress, Harbinger of the Companions of Whiterun and Last of the Wolf Blood', 1001],
              ["<font color='#ff0000'>Red</font> &amp; <b>bold</b> Follower", 1002],
              ['Lydia, the Housecarl of Whiterun', 1003],
              ['A', 1004],
              ...Array.from({ length: 12 }, (_, i) => [`Companion number ${i + 5} of the Greybeards' Order`, 1005 + i]),
            ],
            [['A', 1004], ['Companion number 7 of the Greybeards' + "' Order", 1007]]
          ),
        ],
      },
    },

    fishing: {
      label: 'Streamlined Fishing: five rods, the second worn',
      data: { translations, menus: [quick([['Fishing Rod', 0x2a10], ['Master Fishing Rod', 0x2a11, 1], ['Apprentice Fishing Rod', 0x2a12], ['Angler’s Rod of the Rift', 0x2a13], ['Telescopic Rod', 0x2a14]])] },
    },
    'fishing-hands': {
      label: 'Streamlined Fishing: every equip state',
      data: { translations, menus: [quick([['Left hand rod', 1, 2], ['Right hand rod', 2, 3], ['Both hands rod', 3, 4], ['Worn rod', 4, 1], ['A rod in the pack', 5, 0]])] },
    },
    'fishing-empty': { label: 'Streamlined Fishing: nothing (the script does not open the menu for none; shown as it is)', data: { translations, menus: [quick([])] } },
    'fishing-stress': {
      label: 'Streamlined Fishing: 60 rods with very long names, markup as written, equal names',
      data: {
        translations,
        menus: [
          quick([
            ["<font color='#ff0000'>Red</font> rod written as markup", 1, 1],
            ['The Rod of a Thousand Fish, made by the Nords of the Rift for the one who would fish the Sea of Ghosts at dawn', 2, 3],
            ['Rod', 3],
            ['Rod', 4],
            ...Array.from({ length: 56 }, (_, i) => [`${['Bamboo', 'Willow', 'Ash', 'Yew', 'Iron', 'Steel', 'Ebony'][i % 7]} rod, number ${i + 1}`, 10 + i, i % 9 === 0 ? 2 : 0]),
          ]),
        ],
      },
    },

    traits: {
      label: 'Biggie Traits: twelve traits, one or two to choose',
      data: { translations, menus: [traits(traitItems(traitNames, traitTexts), 1, 2)] },
    },
    'traits-none': {
      label: 'Biggie Traits: pick up to three, none required (backing out answers none)',
      data: { translations, menus: [traits(traitItems(traitNames, traitTexts), 0, 3)] },
    },
    'traits-empty': { label: 'Biggie Traits: no traits were sent', data: { translations, menus: [traits([], 0, 1)] } },
    'traits-stress': {
      label: 'Biggie Traits: 60 traits, long names and texts, markup as written, a picture that will not load',
      data: {
        translations,
        menus: [
          traits(
            [
              ['addItem', 'The Hero Who Walks Out of the Cold and Wakes What Lies Beneath the Stones of Skyrim', longTrait.repeat(2), 'TraitPics/Missing.dds'],
              ['addItem', "<font color='#ff0000'>Red</font> trait", 'Written as <b>markup</b> in an <font color=red>odd</font> tag & an unclosed <b>bold, and a ' + '<'.repeat(3), 'TraitPics/Traits_Red.dds'],
              ['addItem', 'No picture, no text', '', ''],
              ...Array.from({ length: 57 }, (_, i) => ['addItem', `${traitNames[i % traitNames.length]} ${Math.floor(i / traitNames.length) + 1}`, traitTexts[i % traitTexts.length], `TraitPics/Traits_${i}.dds`]),
            ],
            3,
            5,
            { missing: ['TraitPics/Missing.dds'] }
          ),
        ],
      },
    },

    homeowner: { label: 'Biggie Traits: Homeowner, four houses to visit or buy', data: { translations: homes, menus: [homeowner([[5000, 250], [4200, 210], [8000, 400], [25000, 1250]])] } },
    'homeowner-stress': {
      label: 'Biggie Traits: Homeowner with prices as large as a game can write, a key that is not named, and a house the mod has no text for',
      data: { translations: homes, menus: [homeowner([[2147483647, 107374182], [1, 0], [123456789, 6172839], [0, 0], [99999, 4999]])] },
    },
    mortgage: {
      label: 'Biggie Traits: the mortgage papers, time to pay (Pay sends the figures again)',
      data: {
        translations: homes,
        menus: [papers([10, 500, 5000, 1500, 3500, 0x24, 0x01], { paid: [['setData', 10, 500, 5000, 2000, 3000, 0x24, 0x01]] })],
      },
    },
    'mortgage-paid': { label: 'Biggie Traits: the papers when the debt is paid off (no Pay)', data: { translations: homes, menus: [papers([10, 500, 5000, 5000, 0, 0, 0x01])] } },
    'mortgage-stress': { label: 'Biggie Traits: the papers with very large figures', data: { translations: homes, menus: [papers([2147483647, 2147483647, 2147483647, 2147483647, 2147483647, 0x24, 0x01])] } },

    'uilib-list': {
      label: 'VioLens: a list of kill-move modes from its config, the second active and the first the default',
      data: { translations, menus: [uiList('VioLens', 'Kill move chance', ['Always', 'Often (75%)', 'Sometimes (50%)', 'Rarely (25%)', 'Never'], 1, 0)] },
    },
    'uilib-nostart': { label: 'Fertility Mode: a list with no active entry and no default (the mod gave -1 and -1)', data: { translations, menus: [uiList('Fertility Mode', '$Cycle length', ['21 days', '28 days', '35 days'], -1, -1)] } },
    'uilib-empty': { label: 'UILib: a list the mod sent no options for', data: { translations, menus: [uiList('A mod', 'Nothing to choose', [], -1, -1)] } },
    'uilib-stress': {
      label: 'UILib: 120 options, long ones, a title as long as a sentence, the start far down',
      data: {
        translations,
        menus: [
          uiList(
            'A mod',
            'A very long title that a mod author wrote to explain what the player is being asked, in words that would fit a sentence and not a heading',
            [
              'An option so long that it does not fit its row at any width: choose it if you want the whole of this text to be read out in full beneath the list',
              ...Array.from({ length: 119 }, (_, i) => `Option ${i + 1}${i % 7 === 0 ? ` with a longer name ${'x'.repeat(i % 30)}` : ''}`),
            ],
            90,
            3
          ),
        ],
      },
    },
    'uilib-text': { label: 'UILib: the text prompt of a config page, with a title and a start text', data: { translations, menus: [uiText('VioLens', 'Name this preset', 'My preset')] } },
    'uilib-text-empty': { label: 'UILib: the same, empty (Accept is allowed empty)', data: { translations, menus: [uiText('Fertility Mode', '$Enter_Name', '')] } },
    'uilib-text-stress': { label: 'UILib: a very long title and start text', data: { translations, menus: [uiText('A mod', 'A very long title that a mod author wrote to explain what the player is being asked for in this field, and then some more', "<font color='#ff0000'>Visions</font> ".repeat(8))] } },
  };
}

const fixture = {
  menu: 'uiext',
  invented: true,
  note: "Invented data, built as the surveyed mods' scripts build their menus (build/uiext-survey/psc/), with made-up English for their $ keys. Replace with a capture in phase 2.",
  scenarios,
};

writeFileSync(file, `${JSON.stringify(fixture, null, 2)}\n`);
console.log(`wrote ${Object.keys(scenarios).length} scenarios to ${file.pathname}`);
