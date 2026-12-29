// Writes ../hub.json, dialogue.json, message.json, training.json and levelup.json: node fixtures/build/small.mjs
// Invented data. The same files every run.
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

const out = fileURLToPath(new URL('../', import.meta.url));
const note = 'Invented data, not captured from the game. Replace with a capture in phase 2.';

// JSON as the hand-written fixtures have it: a value on one line when it fits, else one member a line.
function fmt(value, indent = '') {
  const flat = JSON.stringify(value);
  if (value === null || typeof value !== 'object' || flat.length + indent.length <= 150) return spaced(value);
  const inner = indent + '  ';
  if (Array.isArray(value)) return `[\n${value.map((v) => inner + fmt(v, inner)).join(',\n')}\n${indent}]`;
  return `{\n${Object.entries(value)
    .map(([k, v]) => `${inner}${JSON.stringify(k)}: ${fmt(v, inner)}`)
    .join(',\n')}\n${indent}}`;
}
function spaced(value) {
  if (value === null || typeof value !== 'object') return JSON.stringify(value);
  if (Array.isArray(value)) return `[${value.map(spaced).join(', ')}]`;
  const members = Object.entries(value).map(([k, v]) => `${JSON.stringify(k)}: ${spaced(v)}`);
  return members.length ? `{ ${members.join(', ')} }` : '{}';
}
function write(menu, scenarios) {
  const file = { menu, invented: true, note, scenarios };
  const text = `{\n  "menu": ${JSON.stringify(menu)},\n  "invented": true,\n  "note": ${JSON.stringify(note)},\n  "scenarios": ${fmt(scenarios, '  ')}\n}\n`;
  JSON.parse(text);
  writeFileSync(join(out, `${menu}.json`), text);
  return file;
}

// ---- hub ----

const enabled = () => ({ key: 'enabled', label: 'Enabled', value: true });
const ms = (key, label, value, min, max, step) => ({ key, label, min, max, step, unit: 'ms', value });
// The settings panel as the plugin describes it (main.cpp, in the order the sections are described).
const panel = () => [
  { section: 'core', title: 'Lodestar', fields: [{ key: 'theme', label: 'Theme', choices: [{ value: 'skyrim', label: 'Skyrim' }], value: 'skyrim' }] },
  {
    section: 'notifications',
    title: 'Notifications',
    fields: [
      enabled(),
      ms('holdMs', 'A line stays', 5000, 500, 60000, 250),
      ms('openMs', 'Window opening', 620, 0, 3000, 20),
      ms('closeMs', 'Window closing', 560, 0, 3000, 20),
      ms('rowInMs', 'A line arriving', 240, 0, 2000, 20),
      ms('rowOutMs', 'A line leaving', 200, 0, 2000, 20),
      ms('moveMs', 'Lines closing up', 240, 0, 2000, 20),
      { key: 'maxRows', label: 'Most lines at once', min: 1, max: 3, step: 1, unit: '', value: 3 },
    ],
  },
  { section: 'subtitles', title: 'Subtitles', fields: [enabled()] },
  { section: 'banners', title: 'Banners', fields: [enabled()] },
  {
    section: 'effects',
    title: 'Active effects',
    fields: [enabled(), { key: 'showBelow', label: 'Show once this little is left (0: always)', min: 0, max: 3600, step: 10, unit: 's', value: 180 }],
  },
  ...[
    ['favorites', 'Favorites menu'],
    ['inventory', 'Inventory'],
    ['magic', 'Magic'],
    ['container', 'Container'],
    ['barter', 'Barter'],
    ['gift', 'Gift'],
    ['crafting', 'Crafting'],
    ['message', 'Message boxes'],
    ['sleep', 'Waiting and sleeping'],
    ['training', 'Training'],
    ['levelup', 'Level up'],
    ['dialogue', 'Dialogue'],
    ['journal', 'Journal'],
    ['map', 'Map'],
  ].map(([section, title]) => ({ section, title, fields: [enabled()] })),
];
// The first sections only: a panel that fits a 1080-line screen.
const shortPanel = () => panel().slice(0, 3);

const day = 'Morndas';
const history = [
  { text: 'Autosaving...', when: `${day}, 8:02 AM, 17th of Last Seed` },
  { text: 'Iron Dagger Added', when: `${day}, 8:14 AM, 17th of Last Seed` },
  { text: 'Lockpick (3) Added', when: `${day}, 8:14 AM, 17th of Last Seed` },
  { text: 'Gold (57) Added', when: `${day}, 8:15 AM, 17th of Last Seed` },
  { text: 'You cannot fast travel when enemies are nearby.', when: `${day}, 8:31 AM, 17th of Last Seed` },
  { text: 'Lydia is carrying too much to take that.', when: `${day}, 8:40 AM, 17th of Last Seed` },
  { text: 'Potion of Minor Healing Removed', when: `${day}, 8:47 AM, 17th of Last Seed` },
  { text: 'Your Iron Sword has been sharpened.', when: `${day}, 9:20 AM, 17th of Last Seed` },
  { text: 'Quicksaving...', when: `${day}, 9:41 AM, 17th of Last Seed` },
];
const arriving = [
  { text: 'Quicksaving...', when: `${day}, 9:42 AM, 17th of Last Seed` },
  { text: 'Steel Arrow (12) Added', when: `${day}, 9:42 AM, 17th of Last Seed` },
];
const fileChange = { section: 'notifications', key: 'holdMs', value: 8000 };

const oddLines = [
  'Quicksaving...',
  "Ancient Nord Greatsword of the Blessed and Thrice-Tempered Northern Winds <font color='#C0392B'>(Stolen)</font> Added",
  '$Lodestar_ItemAdded{Ebony Ingot}{24}',
  'You&nbsp;cannot&nbsp;wait&nbsp;while&nbsp;enemies&nbsp;are&nbsp;nearby.',
  'Þórr’s Hǫrgr — “Æsir-blessed” amulet ✦ 龍の骨 ✦ Довакин Added',
  "<font face='$EverywhereBoldFont' size='20'>Skyrim Script Extender</font> has finished loading every one of the plugins it found.",
  'Gold (2147483647) Removed',
  'A very long line that a quest mod wrote without thinking how wide a notification can be: you have found the fourth of the seventeen fragments of the Shattered Aetherium Lexicon of Arkngthamz-Phng, and the remaining thirteen are marked on your map.',
  'Supercalifragilisticexpialidocious_NoSpacesAtAll_ModdedItemEditorID_0x05FE01A2_ThatCannotBreakAnywhereOnTheLine_Added',
  '$SKILL_INCREASED',
];
const stressHistory = Array.from({ length: 200 }, (_, i) => {
  const hour = 1 + (Math.floor(i / 17) % 12);
  const minute = String((i * 7) % 60).padStart(2, '0');
  return {
    text: `${oddLines[i % oddLines.length]}${i % oddLines.length === 0 ? '' : ` [${i + 1}]`}`,
    when: i % 23 === 5 ? '' : `Loredas, ${hour}:${minute} ${i < 100 ? 'AM' : 'PM'}, 30th of Evening Star`,
  };
});
const stressPanel = () => {
  const groups = panel();
  groups[0].fields[0].choices = [
    { value: 'skyrim', label: 'Skyrim' },
    { value: 'nordic-souls', label: 'Nordic Souls: Ancient Stone & Weathered Bronze (high contrast)' },
    { value: 'dwemer', label: '$LodestarThemeDwemer' },
  ];
  groups[1].title = 'Notifications, banners & the corner window <font color="#ffffff">(Lodestar)</font>';
  groups[1].fields[1].value = 59999; // not on a step
  groups[1].fields[2].value = 2147483647; // above its range: a value typed into the file
  groups[1].fields.push({ key: 'veryLong', label: 'How long, in thousandths of a second, a line that tells of an item added or removed stays in the window before it leaves', min: -1000000, max: 1000000, step: 0.25, unit: 'thousandths of a second', value: -999999.75 });
  groups[1].fields.push({ key: 'noValue', label: 'A setting the store has no value for', min: 0, max: 10, step: 1, unit: '' });
  groups.push({ section: 'modded', title: '$Lodestar_Section_Modded', fields: [enabled(), { key: 'mode', label: 'Mode&nbsp;of&nbsp;operation', choices: [{ value: 1, label: 'One' }, { value: 2, label: 'Two' }, { value: 3, label: 'Three, which has by far the longest name of the three' }], value: 2 }] });
  return groups;
};

write('hub', {
  typical: {
    label: 'Level 14, partway to the next',
    data: {
      player: { level: 14, xp: 263, levelThreshold: 425 },
      date: `${day}, 9:42 AM, 17th of Last Seed, 4E 201`,
      settings: panel(),
      history,
      arriving,
      fileChange,
    },
  },
  levelUp: {
    label: 'A level waits to be taken',
    data: {
      player: { level: 27, xp: 771.5, levelThreshold: 750 },
      date: 'Fredas, 11:08 PM, 3rd of Frostfall, 4E 201',
      settings: panel(),
      history,
      arriving,
      fileChange,
    },
  },
  shortSettings: {
    label: 'A settings panel that fits the screen',
    data: {
      player: { level: 3, xp: 40, levelThreshold: 150 },
      date: 'Tirdas, 2:30 PM, 19th of Last Seed, 4E 201',
      settings: shortPanel(),
      history: history.slice(0, 3),
      arriving,
      fileChange,
    },
  },
  empty: {
    label: 'The level alone: no skill data, no date, no settings, no notifications',
    data: { player: { level: 1 } },
  },
  stress: {
    label: 'Huge numbers, a long date, 200 odd notifications, a panel with odd settings',
    data: {
      player: { level: 65535, xp: 987654321098.5, levelThreshold: 1638450 },
      date: 'Middas, 12:59 AM, 28th of Evening Star (The Old Life Festival, by the reckoning of the Imperial Geographic Society), 4E 1201',
      settings: stressPanel(),
      history: stressHistory,
      arriving: [{ text: '', when: 'never kept: a line without text' }, { text: '$Lodestar_NewestLine', when: '' }],
      fileChange: { section: 'core', key: 'theme', value: 'dwemer' },
    },
  },
});

// ---- dialogue ----

const hulda = {
  speaker: 'Hulda',
  greeting: 'Come on in. Just stoked the fire. Take a seat and get the cold out.',
  lists: { top: ['room', 'rumors', 'sale', 'work', 'mare'] },
  topics: {
    room: { text: "I'd like to rent a room. (10 gold)", index: 4, says: ["Sure thing. It's yours for a day.", "I'll show you to your room. Right this way."], ends: true },
    rumors: {
      text: 'Heard any rumors lately?',
      index: 3,
      says: [
        "You know the big tree up in the Wind District? The Gildergreen. It's been dying for a while now.",
        'Danica, the priestess of Kynareth, would be glad of any help. Pilgrims used to come from all over to see it.',
      ],
      adds: ['danica'],
    },
    sale: { text: 'What have you got for sale?', index: 2, says: ['Take a look.'], opens: 'Barter' },
    work: {
      text: "I'm looking for work. Have you heard of anything?",
      index: 1,
      says: ["The Jarl's men left this. Bandits, up at Halted Stream Camp. There's a bounty in it for you."],
    },
    mare: {
      text: 'How long have you owned the Bannered Mare?',
      index: 0,
      said: true,
      says: ["Longer than I care to say. Ysolda's had her eye on the place, and one day I'll let her have it."],
    },
    danica: { text: 'Where can I find Danica?', index: 5, says: ['At the temple, most days, tending the sick. Up the steps past the market.'] },
    courier: { text: 'A courier said you were holding a letter for me.', index: 6, says: ['So he did. Here you are.'] },
  },
  arriving: ['courier'],
};

const belethor = {
  speaker: 'Belethor',
  greeting: "Everything's for sale, my friend. Everything. If I had a sister, I'd sell her in a second.",
  lists: { top: ['sale', 'invest', 'buy', 'business'] },
  selects: { top: 'sale' },
  topics: {
    sale: { text: 'What have you got for sale?', says: ['Take a look.'], opens: 'Barter' },
    invest: {
      text: "I'd like to invest in your business. (500 gold)",
      says: ['Ooh. A partner. I do so enjoy company. Here, let me show you how the extra coin will be spent.'],
    },
    buy: {
      text: "So you'll buy anything?",
      says: ["Oh, absolutely. Anything you care to sell. Trinkets, odds and ends, that sort of thing. And if it's stolen, well, I never said that."],
    },
    business: { text: "How's business?", said: true, says: ['Some may call this junk. Me, I call them treasures.'] },
  },
};

const guard = {
  speaker: 'Riften Guard',
  greeting: ['Hold there.', "Before I let you into Riften, you need to pay the visitor's tax."],
  forced: true,
  exit: false,
  lists: { top: ['what', 'persuade', 'intimidate', 'pay'] },
  topics: {
    what: { text: "What's the tax for?", says: ['For the privilege of entering the city. What does it matter?'] },
    persuade: {
      text: 'This is obviously a shakedown. (Persuade)',
      says: ['All right, keep your voice down! You want everyone to hear you?', "I'll let you in. Just let me unlock the gate."],
      ends: true,
    },
    intimidate: {
      text: "You're going to let me in, or you'll wish you had. (Intimidate)",
      says: ["No need for that. I was only following orders. I'll unlock the gate."],
      ends: true,
    },
    pay: { text: "Fine. Here's your tax. (Bribe)", says: ['A wise choice. Welcome to Riften.'], ends: true },
  },
};

const faendal = {
  speaker: 'Faendal',
  greeting: 'I walk the Greenpath, and my arrows fly true.',
  lists: {
    top: ['follow', 'command', 'trade', 'wait', 'part', 'train', 'camilla', 'sven', 'letter', 'mill', 'riverwood', 'bow', 'valenwood', 'dragon', 'helgen', 'barrow'],
  },
  topics: {
    follow: { text: 'Follow me. I need your help.', says: ['Lead on. My bow is yours.'], ends: true },
    command: { text: 'I need you to do something.', says: ['What do you need?'], ends: true },
    trade: { text: 'I need to trade some things with you.', says: ["Of course. Here's what I'm carrying."], opens: 'Container' },
    wait: { text: 'Wait here.', says: ["I'll be here if you need me."], ends: true },
    part: { text: "It's time for us to part ways.", says: ["Then I'll head back to Riverwood. Walk with the green."], ends: true },
    train: { text: "I'd like training in Archery.", says: ["Let's see how you hold that bow."], opens: 'Training' },
    camilla: { text: 'How do you know Camilla Valerius?', said: true, says: ["She's the fairest thing in Riverwood. I'd give a season's hunting for one smile."] },
    sven: { text: "What's between you and Sven?", said: true, says: ['That bard thinks a few songs will win her. He is wrong.'] },
    letter: { text: "I have a letter for Camilla. It's meant to be from Sven.", says: ['Ha! Let her read that, and see what she thinks of her songbird then.'] },
    mill: { text: 'Do you work at the mill?', says: ["Most days. Hod pays fair, and the logs don't argue."] },
    riverwood: { text: 'Tell me about Riverwood.', says: ['A quiet village. The mill, the Trader, the Sleeping Giant. Little happens here, and we like it so.'] },
    bow: { text: 'Where did you learn to shoot?', says: ['In Valenwood, a child learns the bow before he learns to walk.'] },
    valenwood: { text: 'What brought you to Skyrim from Valenwood?', says: ['The hunting. And then, well. I stayed for other reasons.'] },
    dragon: { text: 'A dragon has burned Helgen.', says: ['A dragon? Y’ffre preserve us. Someone should tell the Jarl.'] },
    helgen: { text: 'Is there another road to Whiterun?', says: ['Follow the river north, past the falls. You cannot miss Dragonsreach.'] },
    barrow: { text: 'What do you know about Bleak Falls Barrow?', says: ['Old Nord dead, and draugr that will not stay that way. Bring fire.'] },
    hunt: { text: 'I found the elk you were tracking.', says: ['Then the hide is yours. Well hunted.'] },
  },
  arriving: ['hunt'],
};

const longText =
  'Tell me again, slowly and leaving nothing out, everything you know about the Dwemer lockbox, the lexicon, the blackreach elevator, the attunement sphere, the Tower of Mzark and whatever it is that waits for me at the bottom of it';
const oddTopics = [
  "<font color='#C0392B'>(Intimidate)</font> Tell me what is in the box, old man.",
  'Farewell,&nbsp;Septimus.&nbsp;I&nbsp;will&nbsp;return&nbsp;with&nbsp;the&nbsp;blood.',
  '$DialogueTopicGoodbye_Generic',
  'Þú ert brjálaður — “dig, Dwemer, in the beyond” ✦ 古の巻物 ✦ Древний свиток?',
  'Hermaeus-Mora-Herma-Mora-the-Woodland-Man-the-Gardener-of-Men-the-Abyssal-Cephaliarch-whose-name-no-line-can-break',
  '',
  '(Persuade) Surely the Daedric Prince of Fate and Knowledge would not mind if I had a look first. <Alias=Player>',
  "What is the \"Oghma Infinium\"? (25,000 gold) <img src='img://gold.png'>",
];
const stressTopics = {};
const stressList = [];
for (let i = 0; i < 64; i += 1) {
  const id = `t${i}`;
  const odd = i % 8 === 3 ? oddTopics[Math.floor(i / 8) % oddTopics.length] : null;
  const text = odd ?? (i % 5 === 0 ? `${longText}, part ${i + 1} of 64.` : `Tell me about the ${['lockbox', 'lexicon', 'Elder Scroll', 'Dwemer', 'ice', 'blood', 'cube'][i % 7]}. (${i + 1})`);
  stressTopics[id] = { text, index: 1000 - i * 7, said: i % 3 === 1, says: [`The answer to the question numbered ${i + 1}. Dig, Dwemer, in the beyond.`] };
  stressList.push(id);
}
stressTopics.t63.ends = true;
stressTopics.t63.text = 'Enough. I am leaving.';
stressTopics.late = { text: 'A topic that came up while the list was open, and is as long as the others: what does the inscription on the lockbox say?', index: 5000, says: ['It says what it has always said.'] };
const septimus = {
  speaker: 'Septimus Signus, Keeper of the Lexicon & Scholar of the Ælder Scrolls <Alias=Title>',
  greeting:
    "When the top level was built, no more could be placed. It was and is the maximal apex. Dig, Dwemer, in the beyond. I'll know your lost unknown and rise to your depths. " +
    'The ice entombs the heart. The bane of Kagrenac and Dagoth Ur. To harness it is to know. The fundaments. The Dwemer lockbox hides it from me. The Elder Scroll gives insight deeper than the deep ones, though. ' +
    "To bring about the opening. <font color='#8B0000'>The blood of the Altmer, the Bosmer, the Dunmer, the Falmer and the Orsimer</font> must be mixed&nbsp;and&nbsp;brought to me in the essence extractor, $SeptimusExtractorName, " +
    'which I shall give you presently, if you will only stand still long enough for an old man to finish the sentence that he began before you were born and may well finish after you have died. ' +
    'Ooooh, an ingenuity! The Dwemer were the only ones who could ever open it, and they are gone, all gone, vanished in an instant, and yet the lock remembers them. One block lifts the other. Septimus will show you, mind-ful ones.',
  lists: { top: stressList },
  selects: { top: 't2' },
  topics: stressTopics,
  arriving: ['late'],
};

write('dialogue', {
  typical: { label: 'An innkeeper: rumors, a room, things for sale', data: hulda },
  merchant: { label: 'A merchant, with the game selecting his wares', data: belethor },
  speechChecks: { label: 'A guard who began it: the greeting first, persuade, intimidate, bribe, no way out', data: guard },
  follower: { label: 'A follower who also trains: sixteen topics', data: faendal },
  empty: { label: 'The menu has just been built: nobody has spoken, no topics', data: {} },
  stress: { label: '64 topics, long and odd text, a very long line, a long name', data: septimus },
});

// ---- message ----

const stone = {
  bodyText: 'The Warrior Stone\n\nThose under the sign of The Warrior will learn all combat skills 20% faster.\n\nAccept the blessing of the Warrior Stone?',
  buttonText: ['Yes', 'No'],
  isCancellable: true,
};
const tooHeavy = { bodyText: 'You are carrying too much to be able to run.', buttonText: ['OK'] };
const paragraph = [
  'Survival Mode makes Skyrim a harsher land. You will need to eat to keep up your strength, sleep to stay rested and keep warm in the cold reaches of the north.',
  'Hunger, fatigue and cold lower your health, magicka and stamina the longer they are ignored. Warm food, a fire and a bed put them right again.',
  'Fast travel is disabled. Your carry weight is much lower, and arrows and lockpicks have weight. Levelling up and health do not restore themselves: you must sleep in a bed to gain a level.',
  'Shrines no longer cure diseases for free, and diseases grow worse if they are left untreated. Vampires and werewolves must feed.',
  'You can turn Survival Mode off again at any time in the Gameplay settings.',
];
const houses = ['Breezehome, in Whiterun', 'Honeyside, in Riften', 'Vlindrel Hall, in Markarth', 'Hjerim, in Windhelm', 'Proudspire Manor, in Solitude', 'Lakeview Manor, in Falkreath Hold'];

write('message', {
  typical: {
    label: 'A standing stone: a question, yes or no',
    data: { messages: [stone], arriving: [tooHeavy, { bodyText: 'You have contracted Rockjoint.', buttonText: ['OK'] }] },
  },
  one: {
    label: 'One button',
    data: { messages: [{ bodyText: 'You cannot fast travel when enemies are nearby.', buttonText: ['OK'], isCancellable: true }], arriving: [tooHeavy] },
  },
  two: {
    label: 'Two buttons, the game naming the one that backs out, and an "are you sure?" behind the other',
    data: {
      messages: [
        {
          bodyText: 'Read the Elder Scroll?',
          buttonText: ['Not yet', 'Read it'],
          cancelButtonIndex: 0,
          isCancellable: true,
          answers: { 1: { bodyText: 'The Scroll will blind you for a time. Are you sure?', buttonText: ['Yes', 'No'], isCancellable: true } },
        },
      ],
      arriving: [tooHeavy],
    },
  },
  many: {
    label: 'Seven buttons, under one another',
    data: {
      messages: [{ bodyText: 'Where should your family live?', buttonText: [...houses, 'Never mind'], cancelButtonIndex: 6, isCancellable: true, verticalButtons: true }],
      arriving: [tooHeavy],
    },
  },
  long: {
    label: 'A very long text, two buttons',
    data: { messages: [{ bodyText: paragraph.join('\n\n'), buttonText: ['Enable Survival Mode', 'Not now'], cancelButtonIndex: 1, isCancellable: true }], arriving: [tooHeavy] },
  },
  queued: {
    label: 'Two messages waiting: the second shows when the first is answered',
    data: { messages: [{ bodyText: 'Your horse has been stabled at the Whiterun Stables.', buttonText: ['OK'] }, { bodyText: 'You have been released from Dragonsreach Dungeon. Your stolen goods have been confiscated.', buttonText: ['OK'] }], arriving: [tooHeavy] },
  },
  empty: {
    label: 'No text, one button, nothing else said',
    data: { messages: [{ buttonText: ['OK'] }] },
  },
  stress: {
    label: 'Many paragraphs, 12 buttons with long labels, markup, tokens, no way to back out',
    data: {
      messages: [
        {
          bodyText:
            `<font color='#C0392B' size='24'>$LodestarStressTitle</font>\n\n${paragraph.join('\n\n')}\n\n` +
            `${paragraph.slice(0, 3).join(' ')}\n\n` +
            'Þú&nbsp;hefur&nbsp;verið&nbsp;varaður&nbsp;við — “龍の骨” ✦ Довакин ✦ A_Word_That_A_Mod_Wrote_Without_Any_Space_In_It_So_That_It_Cannot_Break_Anywhere_On_The_Line_0x05FE01A2\n\n' +
            `${paragraph.join(' ')}\n\n$Continue?`,
          buttonText: [
            'Breezehome, in the Plains District of Whiterun, beside Warmaiden’s and the gate',
            'Honeyside, in Riften, with its own dock on Lake Honrich and a door outside the walls',
            'Vlindrel Hall, in Markarth, at the top of more stone steps than anyone has counted',
            'Hjerim, in Windhelm, once the matter of the Butcher has been settled for good',
            'Proudspire Manor, in Solitude, the most expensive house in all of Skyrim (25,000 gold)',
            'Lakeview Manor, in Falkreath Hold',
            'Windstad Manor, in Hjaalmarch',
            'Heljarchen Hall, in the Pale',
            "<font color='#888888'>Severin Manor, in Raven Rock</font>",
            '$HouseTundraHomestead',
            '',
            'Never&nbsp;mind — I will decide later, when I have had a chance to see them all for myself',
          ],
          cancelButtonIndex: -1,
          isCancellable: false,
          verticalButtons: true,
          warningType: 3,
        },
      ],
      arriving: [{ bodyText: `Another message came. ${paragraph[0]}`, buttonText: ['Yes', 'Yes to all', 'No', 'No to all', 'Cancel'], verticalButtons: false, warningType: 2147483647 }],
    },
  },
});

// ---- training ----

write('training', {
  typical: {
    label: 'A master smith, gold for three lessons',
    data: { skill: 'Smithing', level: 42, progress: 37.5, trainer: 'Master', limit: 90, trained: 0, allowed: 5, gold: 3250, costBase: 0, costMult: 25 },
  },
  broke: {
    label: 'Not enough gold, and no word on the progress',
    data: { skill: 'Sneak', level: 31, trainer: 'Expert', limit: 75, trained: 2, allowed: 5, gold: 12, costBase: 0, costMult: 15 },
  },
  spent: {
    label: "This level's five lessons taken",
    data: { skill: 'Archery', level: 48, progress: 81.25, trainer: 'Journeyman', limit: 50, trained: 5, allowed: 5, gold: 9400, costBase: 0, costMult: 10 },
  },
  taught: {
    label: 'One lesson short of all the trainer can teach',
    data: { skill: 'Archery', level: 49, progress: 4, trainer: 'Journeyman', limit: 50, trained: 0, allowed: 5, gold: 9400, costBase: 0, costMult: 10 },
  },
  empty: {
    label: 'Text the plugin could not read: every field empty, no progress',
    data: {},
  },
  stress: {
    label: 'A long skill name, huge numbers, a token for the rank, progress past the end',
    data: {
      skill: 'Hand-to-Hand & Unarmed Combat (Þórr’s School of the Æsir-Blessed Fist, 龍の拳) $SkillNameSuffix',
      level: 2147483,
      progress: 250.75,
      trainer: '$TrainerRankGrandmasterOfTheCollegeOfWinterholdAndAllItsHalls',
      limit: 2147483647,
      trained: 37,
      allowed: 1000,
      gold: 2147483647,
      costBase: 999999,
      costMult: 100,
      windfall: -2147483000,
    },
  },
});

// ---- levelup ----

write('levelup', {
  typical: { label: 'Level 13', data: { level: 13, health: 180, magicka: 130, stamina: 140 } },
  empty: { label: 'Nothing known of the player', data: {} },
  stress: {
    label: 'Huge numbers, and the menu keys rebound to keys with long names',
    keys: { up: ['NumpadMultiply'], down: ['ControlLeft'], left: ['BracketLeft'], right: ['BracketRight'], accept: ['ShiftRight', 'Backslash'], cancel: ['Backquote'] },
    data: { level: 65535, health: 2147483640, magicka: 2147483640, stamina: 2147483640, gain: 2147483647 },
  },
});
