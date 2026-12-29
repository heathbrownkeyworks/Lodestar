// Writes ../effects.json, the same every run: node fixtures/build/effects.mjs
// Invented data. The stress scenario's 40 effects are made here.
// from, arch, resist, av and school are the game's own numbers for what cast an effect (MagicSystem::SpellType:
// 0 a spell, 1 a disease, 5 a poison, 7 a potion), its archetype (0 a value modifier, 11 invisibility, 12 light,
// 34 a peak value modifier, 38 rally), the actor value that resists it, the one it works on, and its skill.
// An effect that has none of one leaves it out. Which numbers each of the game's effects carries is guessed.
import { writeFileSync } from 'node:fs';
const file = new URL('../effects.json', import.meta.url);

const typical = [
  { id: 4101, name: 'Lingering Damage Health', spell: 'Frostbite Venom', duration: 10, elapsed: 3.4, harm: true, from: 5, arch: 0, resist: 40, av: 24 },
  { id: 4102, name: 'Oakflesh', spell: 'Oakflesh', duration: 60, elapsed: 41.2, from: 0, arch: 34, av: 39, school: 18 },
  { id: 4103, name: 'Fortify Health', spell: 'Potion of Vigorous Healing', duration: 60, elapsed: 14.6, from: 7, arch: 34, av: 24 },
  { id: 4104, name: 'Resist Frost', spell: 'Draught of Resist Cold', duration: 60, elapsed: 2, from: 7, arch: 0, av: 43 },
  { id: 4105, name: '', spell: 'Candlelight', duration: 60, elapsed: 0.5, from: 0, arch: 12, school: 18 },
  { id: 4106, name: 'Fortify Carry Weight', spell: 'Potion of Strength', duration: 300, elapsed: 148.9, from: 7, arch: 0, av: 32 },
  { id: 4107, name: 'Blessing of Talos', spell: 'Blessing of Talos', duration: 28800, elapsed: 5400, from: 0, arch: 0, av: 86 },
  { id: 4108, name: 'Well Rested', spell: 'Well Rested', duration: 28800, elapsed: 1200, from: 0, arch: 1 },
  { id: 4109, name: 'The Warrior Stone', spell: 'The Warrior Stone', duration: 0, elapsed: 86400 },
  { id: 4110, name: 'Vampire Sunlight Damage', spell: 'Sun Damage', duration: 30, elapsed: 4, harm: true, hidden: true },
  { id: 4111, name: 'Fortify Sneak', spell: 'Potion of Light Feet', duration: 60, elapsed: 20, inactive: true },
];
const arrivals = [
  { name: 'Invisibility', spell: 'Invisibility', duration: 30, from: 0, arch: 11, av: 54, school: 21 },
  { name: 'Courage', spell: 'Courage', duration: 60, from: 0, arch: 38, av: 1, school: 21 },
  { name: 'Waterbreathing', spell: 'Potion of Waterbreathing', duration: 15, from: 7, arch: 0, av: 57 },
  { name: 'Fortify Smithing', spell: "Blacksmith's Elixir", duration: 30, from: 7, arch: 0, av: 10 },
];
const poison = { name: 'Damage Stamina Regen', spell: 'Frostbite Venom', duration: 12, harm: true, from: 5, arch: 0, av: 29 };

// 40 effects. The first rows are the soonest to end, so they are the 12 the plugin sends with "showBelow" 0.
const long = [
  ['Fortify One-Handed, Two-Handed, Archery, Block, Heavy Armor and Smithing of the Companions of Jorrvaskr', 0.4, 0, false],
  ['Damage Magicka Regeneration', 3, 2.2, true],
  ["<font color='#ff0000'>Burning</font> &amp; Frostbitten&nbsp;(Survival)", 5, 0, true],
  ['Dovahzulaanvahlokdovahkiinmulaagfenlosonikaanzulkoraav', 9.01, 0, false],
  ['Ослабление магии · 魔法耐性低下 · Faiblesse à la magie', 30, 12.5, true],
  ['Resist Fire | Resist Frost | Resist Shock <Rank III> 100%', 61, 1, false],
  ['Slow Time', 16, 0, false],
  ['Fortify Marksman', 60, 0.999, false],
  ['Ethereal', 18, 0, false],
  ["Ahzidal's Genius: Restoration, Conjuration, Destruction, Alteration and Illusion spells cost less to cast while four relics are worn", 3599.2, 3530, false],
  ['Paralysis', 10, 0, true],
  ['?', 1, 0, false],
];
// What each of those twelve is, for its icon. The last three carry numbers the page has no icon for, a number
// that is no actor value, and none at all.
const kinds12 = [
  { from: 0, arch: 34, av: 6, school: 22 },
  { from: 0, arch: 0, av: 28, school: 20 },
  { from: 0, arch: 0, resist: 41, av: 24, school: 20 },
  { from: 0, arch: 36 },
  { from: 1, arch: 0, av: 44 },
  { from: 7, arch: 0, av: 41 },
  { from: 0, arch: 37 },
  { from: 7, arch: 0, av: 98 },
  { from: 0, arch: 41, school: 19 },
  { from: 4, arch: 1, av: 9999 },
  { from: 0, arch: 21, av: 53, school: 18 },
  {},
];
const stress = long.map(([name, duration, elapsed, harm], i) => ({ id: 9001 + i, name, spell: '', duration, elapsed, harm, ...kinds12[i] }));
const kinds = ['Fortify', 'Resist', 'Regenerate', 'Damage', 'Weakness to'];
const of = ['Health', 'Magicka', 'Stamina', 'Fire', 'Frost', 'Shock', 'Poison', 'Disease', 'Barter', 'Lockpicking', 'Pickpocket', 'Enchanting', 'Alchemy', 'Illusion'];
// Odd times: minutes, hours, days.
const times = [125, 180, 181, 600, 3599, 3600, 3601, 7200, 28800, 86399, 86400, 259200, 604800, 2592000];
for (let i = 0; i < times.length; i++) {
  const kind = kinds[i % kinds.length];
  stress.push({ id: 9101 + i, name: `${kind} ${of[i]}`, spell: `Potion ${i + 1}`, duration: times[i], elapsed: 0, harm: kind === 'Damage' || kind === 'Weakness to' });
}
// What the plugin never sends: no time, over already, switched off, dispelled, hidden from the interface, no name.
stress.push(
  { id: 9201, name: 'The Lord Stone', spell: 'The Lord Stone', duration: 0, elapsed: 500000 },
  { id: 9202, name: 'Agent of Mara', spell: 'Agent of Mara', duration: 0, elapsed: 0 },
  { id: 9203, name: 'Ancient Knowledge', spell: 'Ancient Knowledge', duration: -1, elapsed: 12 },
  { id: 9204, name: 'Seeker of Shadows', spell: 'Black Book: The Sallow Regent', duration: 0, elapsed: 0 },
  { id: 9205, name: 'Fortify Health', spell: 'Elixir of Health', duration: 60, elapsed: 60 },
  { id: 9206, name: 'Resist Poison', spell: 'Potion of Resist Poison', duration: 60, elapsed: 75.5 },
  { id: 9207, name: 'Muffle', spell: 'Muffle', duration: 180, elapsed: 10, inactive: true },
  { id: 9208, name: 'Ebonyflesh', spell: 'Ebonyflesh', duration: 60, elapsed: 10, dispelled: true },
  { id: 9209, name: 'Werewolf Feeding', spell: 'Beast Form', duration: 150, elapsed: 30, hidden: true },
  { id: 9210, name: 'Nightingale Strife', spell: 'Nightingale Strife', duration: 8, elapsed: 1, harm: true, hidden: true },
  { id: 9211, name: '', spell: '', duration: 20, elapsed: 0 },
  { id: 9212, name: '', spell: 'Dragonhide', duration: 30, elapsed: 0.2 },
  { id: 9213, name: 'Battle Fury', spell: 'Battle Fury', duration: 0.05, elapsed: 0 },
  { id: 9214, name: 'Become Ethereal', spell: 'Become Ethereal', duration: 13, elapsed: 0 },
);

const fixture = {
  menu: 'effects',
  invented: true,
  note: "Invented data, not captured from the game. Each effect is one of the player's active effects as the plugin reads it. Replace with a capture in phase 2.",
  scenarios: {
    typical: {
      label: 'A fight just over: a poison, two spells, three potions',
      data: { effects: typical, arrivals, poison, changed: { showBelow: 0 } },
    },
    empty: {
      label: 'Nothing with a time running: blessings, a standing stone',
      data: {
        effects: typical.filter((effect) => [4107, 4108, 4109, 4110, 4111].includes(effect.id)),
        arrivals: [{ name: '?', duration: 1 }, { duration: 5 }, { spell: 'Candlelight', duration: 60 }],
        changed: { showBelow: 0 },
      },
    },
    stress: {
      label: '40 effects, every one shown whatever its time: long names, a part of a second to a month, none',
      data: {
        settings: { showBelow: 0 },
        effects: stress,
        arrivals: [{ name: 'Fortify Destruction of the Arch-Mage of the College of Winterhold, Master of Every School', spell: '', duration: 2 }],
        poison: { name: 'Ravage Health, Magicka &amp; Stamina <lingering>', spell: '', duration: 7.5, harm: true },
        changed: { showBelow: 99999 },
      },
    },
    paused: {
      label: 'The game is paused: every time holds still',
      data: { paused: true, effects: typical, arrivals, poison, changed: { showBelow: 0 } },
    },
    always: {
      label: 'Every timed effect shown, whatever is left: hours and days',
      data: {
        settings: { showBelow: 0 },
        effects: [
          ...typical,
          { id: 4112, name: "Lover's Comfort", spell: "Lover's Comfort", duration: 28800, elapsed: 61 },
          { id: 4113, name: 'Sanguinare Vampiris', spell: 'Sanguinare Vampiris', duration: 259200, elapsed: 3600, harm: true, from: 1, arch: 0, av: 24 },
        ],
        arrivals,
        poison,
        changed: { showBelow: 180 },
      },
    },
    dialogue: {
      label: 'In dialogue: the HUD is in a mode the list is down for',
      data: { hud: { mode: 'DialogueMode' }, effects: typical, arrivals, poison },
    },
  },
};
writeFileSync(file, JSON.stringify(fixture, null, 2) + '\n');
console.log(stress.length, 'stress effects');
