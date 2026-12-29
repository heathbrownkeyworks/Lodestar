// Writes ../widgets.json and ../widgetarrange.json, the scenarios of the skinned widgets and of the view that
// arranges them: node fixtures/build/widgets.mjs
// Invented data, after docs/design/08-widget-skins.md: Fertility Mode's widget through its states (its cycle,
// a pregnancy, its other states; empty, half and full; flashing), a second meter in the manner of Frostfall's
// (two in the column), and B612's announcement, a Flash widget with no skin, 320 x 80 units. Fertility Mode's
// phase names are made up: the skin's real ones are to be read from its scripts. The zones are the `layout` the
// seven HUD-layer pages send in the harness (scale 0.8), at 1920 x 1080 and at 3440 x 1440.
// The same files every run: nothing random, no dates. What each field is for is said at the top of
// src/menus/shared/widgets.js.
import { writeFileSync } from 'node:fs';

const note = 'Invented data, not captured from the game. Replace with a capture in phase 2.';

// ---- The screen and Lodestar's parts on it, as the pages measure them ----

const screens = {
  // 16:9, 1920 x 1080
  normal: {
    screen: { w: 1920, h: 1080 },
    zones: [
      { name: 'Vitals', x: 56, y: 953, w: 465, h: 71 },
      { name: 'Prompt', x: 1488, y: 767, w: 368, h: 177 },
      { name: 'Target', x: 600, y: 112, w: 720, h: 55 },
      { name: 'Crosshair', x: 931, y: 511, w: 58, h: 58 },
      { name: 'Active effects', x: 1436, y: 56, w: 428, h: 287 },
      { name: 'Quest tracker', x: 1424, y: 400, w: 440, h: 488 },
      { name: 'Compass', x: 580, y: 18, w: 760, h: 36 },
      { name: 'Notifications', x: 56, y: 56, w: 470, h: 231 },
      { name: 'Banners', x: 260, y: 236, w: 1400, h: 272 },
      { name: 'Subtitles', x: 370, y: 748, w: 1180, h: 200 },
    ],
  },
  // 21:9, 3440 x 1440: 2580 units wide
  wide: {
    screen: { w: 2580, h: 1080 },
    zones: [
      { name: 'Vitals', x: 56, y: 953, w: 465, h: 71 },
      { name: 'Prompt', x: 2148, y: 767, w: 368, h: 177 },
      { name: 'Target', x: 930, y: 112, w: 720, h: 55 },
      { name: 'Crosshair', x: 1261, y: 511, w: 58, h: 58 },
      { name: 'Active effects', x: 2096, y: 56, w: 428, h: 287 },
      { name: 'Quest tracker', x: 2084, y: 400, w: 440, h: 488 },
      { name: 'Compass', x: 910, y: 18, w: 760, h: 36 },
      { name: 'Notifications', x: 56, y: 56, w: 470, h: 231 },
      { name: 'Banners', x: 590, y: 236, w: 1400, h: 272 },
      { name: 'Subtitles', x: 700, y: 748, w: 1180, h: 200 },
    ],
  },
};

// The follower frame's room (docs/contracts/hud.md, "party"): at 0.8, 128 wide, 48 in from the left, 345 down.
const frameZone = { name: 'Follower frame', x: 48, y: 345, w: 128, h: 550 };
// A screen with the frame's room after the vitals', as the HUD page sends it.
const withFrame = (on) => ({ ...on, zones: [on.zones[0], frameZone, ...on.zones.slice(1)] });

// ---- The widgets ----

// Fertility Mode's skin (docs/design/08-widget-skins.md): the movie's 50 icon frames in three groups.
const fertilitySkin = { name: 'Fertility', kind: 'meter', icons: { '0-3': 'cycle', '4-6': 'pregnant', '7': 'cycle', '8': 'other', '20': 'pregnant' } };

// What its script sends its movie in each state (FMPatchWidgetUpdate, from _JSW_SUB_MiscUtilQuest's
// OnUpdateWidgetContent): a text, the state's number, how far through the state, and colours. The numbers are
// Fertility Mode's own (GetActorStateID: 0 pre-fertile, 1 ovulating, 2 and 3 not fertile, 4 to 6 pregnant, 7
// ovulation blocked, 8 recovering from a birth, 20 late pregnancy). The texts and colours are invented, for the
// tests: the real texts are MakePlayerString's ("Not Fertile", "(*)Conception Chance: 35%", "Pregnancy Day: 40")
// and the real colour is always 0x880044.
const phases = [
  { text: 'Follicular phase', icon: 0, fill: 0, color: 0x880044, color2: 0x880044 },
  { text: 'Ovulation', icon: 1, fill: 0.42, color: 0xe0609a, color2: 0x8a2a5a },
  { text: 'Luteal phase', icon: 2, fill: 0.8, color: 0xc070b0, color2: 0xc070b0 },
  { text: 'Menstruation', icon: 3, fill: 1, color: 0xb02838, color2: 0x601018 },
  { text: 'Pregnant: second trimester', icon: 5, fill: 0.5, color: 0xf0b8d8, color2: 0xa86890 },
  { text: 'Pregnant: third trimester', icon: 20, fill: 1, color: 0xf0b8d8, color2: 0xa86890 },
  { text: 'Recovery', icon: 8, fill: 0.3, color: 0x70b8c8, color2: 0x386878 },
];

const fertility = (state = phases[1], more = {}) => ({
  script: '_JSW_SUB_WidgetCycle',
  movie: 'Fertility Mode/BeeingFemaleWid1.swf',
  skin: fertilitySkin,
  w: 304,
  h: 64,
  alpha: 100,
  direction: 'right',
  flash: 0,
  ...state,
  ...more,
});

// A meter in Frostfall's manner: SkyUI's meter with no label, an icon of its own, filling from the left.
const exposure = (more = {}) => ({
  script: '_Frost_ExposureMeter',
  movie: 'frostfall/exposure_meter.swf',
  skin: { name: 'Exposure', kind: 'meter', icons: { '0': 'frost', '1': 'fire' } },
  w: 304,
  h: 64,
  alpha: 100,
  fill: 0.7,
  color: 0x8cc8f0,
  color2: 0x3a6a9a,
  direction: 'left',
  flash: 0,
  text: '',
  icon: 0,
  ...more,
});

// B612's announcement: a Flash widget Lodestar has no skin for, at the place its mod gives it.
const b612 = (more = {}) => ({ script: 'B612_Announcement', movie: 'B612/announcement.swf', w: 320, h: 80, x: 800, y: 172, ...more });

// ---- widgets.json: the view that draws the skinned ones ----

// Places in the open middle of a 16:9 screen, between the banners and the subtitles, either side of the
// crosshair, for scenarios with more widgets than the column above the vitals shows at once.
const open = [
  { x: 560, y: 520 },
  { x: 560, y: 600 },
  { x: 560, y: 680 },
  { x: 1000, y: 520 },
  { x: 1000, y: 600 },
  { x: 1000, y: 680 },
];

const view = (widgets, more = {}, on = screens.normal) => ({ ...on, widgets, hud: { visible: true, mode: 'All' }, ...more });

const widgetScenarios = {
  typical: { label: "Fertility Mode's cycle and an exposure meter, in the column", data: view([fertility(), exposure(), b612()], { phases }) },
  frame: {
    label: 'The column beside the follower frame, 16 units past its room',
    data: view([fertility(), exposure(), b612()], { phases }, withFrame(screens.normal)),
  },
  frameOff: {
    label: "The follower frame is off: its room is still sent, and the column stands at the vitals' left edge",
    data: view([fertility(), exposure(), b612()], { phases, frameOn: false }, withFrame(screens.normal)),
  },
  cycle: { label: 'Fertility Mode: its cycle starting, the bar empty, in a colour too dark to read', data: view([fertility(phases[0])], { phases }) },
  pregnant: { label: 'Fertility Mode: pregnant, the bar half full', data: view([fertility(phases[4])], { phases }) },
  other: { label: 'Fertility Mode: recovering, one of its other states', data: view([fertility(phases[6])], { phases }) },
  full: { label: 'Fertility Mode: the bar full', data: view([fertility(phases[3]), exposure({ fill: 0.15, icon: 1, color: 0xf0a040, color2: 0x904010, flash: 2 })], { phases }) },
  faded: { label: 'Fertility Mode faded to 40%, the exposure meter whole', data: view([fertility(phases[1], { alpha: 40 }), exposure()], { phases }) },
  dialogue: {
    label: 'In dialogue: Fertility Mode leaves DialogueMode out of its modes, the exposure meter does not',
    data: view([fertility(phases[1], { modes: ['All', 'StealthMode'] }), exposure()], { phases, hud: { visible: true, mode: 'DialogueMode' } }),
  },
  placed: { label: 'Fertility Mode where the player put it, over the bars', data: view([fertility(phases[1], { place: { x: 56, y: 872 } }), exposure()], { phases }) },
  colours: {
    label: "Colours: the mod's own, none (-1), white, nearly black, and a dark colour of its own; placed by the player in the open middle",
    data: view([
      fertility(phases[1], { place: open[0] }),
      exposure({ script: 'Test_NoColour', place: open[1], color: -1, color2: -1, skin: { name: 'No colour', kind: 'meter' }, text: 'Not set', fill: 0.6 }),
      exposure({ script: 'Test_White', place: open[2], color: 0xffffff, color2: -1, skin: { name: 'White', kind: 'meter' }, text: 'White', fill: 0.5, direction: 'right' }),
      exposure({ script: 'Test_Black', place: open[3], color: 0x101010, color2: 0x000000, skin: { name: 'Nearly black', kind: 'meter' }, text: 'Nearly black', fill: 0.8, direction: 'both' }),
    ]),
  },
  ultrawide: { label: 'An ultrawide screen (21:9): the column at its right', data: view([fertility(), exposure(), b612()], { phases }, screens.wide) },
  empty: { label: 'No skinned widget: only a Flash one, which its own movie draws', data: view([b612()]) },
  stress: {
    label: 'Six meters: long labels, fills out of range, odd directions, unknown icons, missing fields; placed in the open middle',
    data: view([
      fertility(phases[5], { place: open[0], text: 'Pregnant: third trimester, the birth is near and the child moves often at night' }),
      exposure({ fill: 1.7, direction: 'LEFT', place: open[1] }),
      exposure({ script: 'Test_Under', place: open[2], fill: -0.3, direction: 'up', skin: { name: 'Wetness', kind: 'meter', icons: { '0': 'no-such-icon' } }, text: 'Soaked to the bone and shivering in the wind off the Sea of Ghosts' }),
      { script: 'Test_Bare', movie: 'test/bare.swf', skin: { name: 'Bare', kind: 'meter' }, w: 304, h: 64, place: open[3] },
      exposure({ script: 'Test_Both', place: open[4], direction: 'Both', fill: 0.5, color: 0x60d080, color2: 0x206030, text: 'Hunger', icon: 3 }),
      fertility(phases[2], { script: 'Test_Second', place: open[5], text: '' }),
    ]),
  },
};

// ---- widgetarrange.json: the view where they are moved ----

const arrangeScenarios = {
  typical: { label: 'Two skinned meters in the column and B612 at its own place', data: view([fertility(), exposure(), b612()], {}, withFrame(screens.normal)) },
  placed: {
    label: 'Fertility Mode and B612 where the player put them before',
    data: view([fertility(phases[4], { place: { x: 56, y: 872 } }), exposure(), b612({ place: { x: 1536, y: 952 } })], {}, withFrame(screens.normal)),
  },
  ultrawide: { label: 'An ultrawide screen (21:9)', data: view([fertility(), exposure(), b612()], {}, withFrame(screens.wide)) },
  frameOff: {
    label: "The follower frame off: its room is still sent but not drawn, and the column stands at the vitals' left edge",
    data: view([fertility(), exposure(), b612()], { frameOn: false }, withFrame(screens.normal)),
  },
  flashOnly: { label: 'B612 alone: a Flash widget with no skin', data: view([b612()], {}, withFrame(screens.normal)) },
  empty: { label: 'No widget registered', data: view([], {}, withFrame(screens.normal)) },
  stress: {
    label: 'Seven widgets: long names, a large Flash widget, one off the screen',
    data: view([
      fertility(),
      exposure(),
      exposure({ script: 'Test_Wetness', skin: { name: 'Wetness of a very long name that goes on', kind: 'meter' }, text: 'Soaked', fill: 0.9 }),
      exposure({ script: 'Test_Hunger', skin: { name: 'Hunger', kind: 'meter' }, text: 'Peckish', fill: 0.35, color: 0x60d080 }),
      b612(),
      { script: 'Test_FlashWithAVeryLongScriptNameIndeed_Quest', movie: 'test/big.swf', w: 400, h: 200, x: 660, y: 560 },
      { script: 'Test_Offscreen', movie: 'test/off.swf', w: 200, h: 60, x: 1840, y: 1060 },
    ], {}, withFrame(screens.normal)),
  },
};

// ---- Writing ----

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
  const text = `{\n  "menu": ${JSON.stringify(menu)},\n  "invented": true,\n  "note": ${JSON.stringify(note)},\n  "scenarios": ${fmt(scenarios, '  ')}\n}\n`;
  JSON.parse(text);
  writeFileSync(new URL(`../${menu}.json`, import.meta.url), text);
}

write('widgets', widgetScenarios);
write('widgetarrange', arrangeScenarios);
