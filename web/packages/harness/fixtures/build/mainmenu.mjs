// Writes ../mainmenu.json, the main menu's fixture: node fixtures/build/mainmenu.mjs
// The saves are the Journal's fixture's (../journal.json, written by journal.mjs: run that first when it
// changes), so the two menus list the same games. The data is invented, in the shape src/menus/mainmenu.js
// says it reads.
import { readFileSync, writeFileSync } from 'node:fs';

const journal = JSON.parse(readFileSync(new URL('../journal.json', import.meta.url), 'utf8')).scenarios;
const copy = (value) => JSON.parse(JSON.stringify(value));
const typicalSaves = journal.typical.data.system.saves;
const stressSaves = journal.stress.data.system.saves;

const entries = [{ id: 'continue' }, { id: 'new' }, { id: 'load' }, { id: 'creations', game: true }, { id: 'credits', game: true }, { id: 'quit' }];

const typical = { entries, version: '1.6.1170.0', saves: typicalSaves, allRow: false };

// No saves: the game leaves Continue and Load out.
const firstRun = { entries: entries.filter((entry) => entry.id !== 'continue' && entry.id !== 'load'), version: '1.6.1170.0', saves: [] };

const stress = {
  entries: [
    { id: 'continue' },
    { id: 'new' },
    { id: 'load' },
    { id: 'creations', game: true },
    { id: 'mods', text: 'Mod Manager and Downloadable Content from the Old Kingdom of the Reach', game: true },
    { id: 'anniversary', text: 'Anniversary Upgrade', game: true, disabled: true },
    { id: 'help', text: 'Hjælp & Ünterstützung – помощь', game: true },
    { id: 'news', text: '', game: true },
    { id: 'credits', game: true },
    { id: 'quit' },
  ],
  version: '1.6.1170.0.8 (SKSE 2.2.6 rel 14, Address Library 11, Lodestar 0.4.0-dev+browser-first.9f68da7)',
  saves: stressSaves,
  allRow: true,
};

// What the game may hold back: the last save has no picture and was made where the game has no name for
// the place, the list of saves is the game's own, and Creations is shut.
const plainSaves = copy(typicalSaves);
Object.assign(plainSaves[0], { text: '', shot: false });
const plain = {
  entries: entries.map((entry) => (entry.id === 'load' ? { ...entry, game: true } : entry.id === 'creations' ? { ...entry, disabled: true } : entry)),
  version: '',
  saves: plainSaves,
};

// A slow disk: the saves come five at a time, and a save takes a while to read.
const slow = { ...typical, batch: 5, batchMs: 1500, readMs: 1200 };

const fixture = {
  menu: 'mainmenu',
  invented: true,
  note: 'Invented data, not captured from the game: the plugin side of the main menu is not built. Written by fixtures/build/mainmenu.mjs: change that and run it.',
  scenarios: {
    typical: { label: 'Six entries, nineteen saves of three characters', data: typical },
    firstRun: { label: 'No saves: nothing to continue or load', data: firstRun },
    stress: { label: 'Ten entries, 340 saves, long names, odd characters', data: stress },
    plain: { label: "The last save has no picture or place, Load is the game's own, Creations is shut", data: plain },
    slow: { label: 'A slow disk: the saves come five at a time', data: slow },
  },
};

// Short values on one line, long ones a member to a line: the file can be read and compared.
function written(value, indent = '') {
  const flat = JSON.stringify(value);
  if (flat.length <= 150 || typeof value !== 'object' || value === null) return flat;
  const inner = `${indent}  `;
  if (Array.isArray(value)) return `[\n${value.map((item) => inner + written(item, inner)).join(',\n')}\n${indent}]`;
  return `{\n${Object.entries(value)
    .map(([name, member]) => `${inner}${JSON.stringify(name)}: ${written(member, inner)}`)
    .join(',\n')}\n${indent}}`;
}

writeFileSync(new URL('../mainmenu.json', import.meta.url), `${written(fixture)}\n`);
