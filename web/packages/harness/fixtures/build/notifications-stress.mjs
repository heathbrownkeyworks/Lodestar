// Fills the stress scenario of ../notifications.json: 60 long lines, the same every run. The other scenarios
// are written by hand in that file.   node fixtures/build/notifications-stress.mjs
import { readFileSync, writeFileSync } from 'node:fs';
const file = new URL('../notifications.json', import.meta.url);
const fixture = JSON.parse(readFileSync(file, 'utf8'));

const items = [
  'Daedric Greatsword of the Blaze', 'Dragonplate Gauntlets of Eminent Smithing', 'Ebony Mail', 'Potion of Ultimate Well-being',
  'Philter of the Phantom', 'Glass Bow of the Stag Prince', 'Elven Gilded Armor of Extreme Restoration', 'Scroll of Mass Paralysis',
  'Nordic Carved Shield of Dwindling Frost', 'Staff of the Storm Atronach', 'Stalhrim Warhammer of the Vampire', 'Black Soul Gem (Grand)',
  'Ancient Falmer Cuirass', 'Jagged Crown', 'Dwarven Black Bow of Fate', 'The Lusty Argonian Maid, Folio Edition', 'Thieves Guild Hood of Peerless Haggling',
  'Poison of Lingering Damage Stamina', 'Briar Heart', 'Unusual Gem',
];
const makers = [
  (item, n) => `${item} (${n}) Added to your inventory by the courier, who also wishes it known that the steward of Dragonsreach expects payment in full before Loredas`,
  (item, n) => `You cannot equip ${item} while a two-handed weapon is drawn, while mounted, while swimming, while overburdened, or while the Greybeards are speaking (${n})`,
  (item, n) => `${item} Removed. Your follower is carrying too much to take ${n} more of them, and has left the rest in a chest at Breezehome in Whiterun, beside the alchemy table`,
  (item, n) => `The enchantment on ${item} has ${n} charges left and will need a filled soul gem before long: a Grand or Black soul gem will restore it completely, a Petty one barely at all`,
  (item, n) => `Stolen ${item} (${n}) Added. The guards of Whiterun, Falkreath, the Reach, the Rift, Eastmarch, Haafingar, the Pale, Hjaalmarch and Winterhold will know it if they search you`,
];
const lines = [];
for (let i = 0; i < 60; i++) lines.push(makers[i % makers.length](items[i % items.length], 2 + ((i * 7) % 23)));

// The unkind ones, in among the rest and at the end, where they are on screen.
lines[3] = "<font color='#FF4040'>Warning:</font> your <b>Survival</b> needs are <i>critical</i>.&nbsp;&nbsp;Eat, drink &amp; sleep before you travel any further north than Dawnstar";
lines[11] = 'Dovahzulaanvahlokdovahkiinmulaagfenlosonikaanzulkoraavvahruktdovahhevnoraakmorokeinahkriindinokvokunzeymahzahkrii';
lines[17] = '';
lines[22] = 'Объект добавлен: Меч Клинков (2) · 追加されました: ブレイズソード · Ajouté : Épée des Lames · Hinzugefügt: Klingenschwert';
lines[54] = "Skill book read | Sneak +1 | 3 of 5 | The Legend of Krately House | a line with the pipe the message itself is cut at";
lines[55] = "<font color='#FF4040'>Warning:</font> your <b>Survival</b> needs are <i>critical</i>.&nbsp;&nbsp;Eat, drink &amp; sleep before you travel any further north than Dawnstar";
lines[56] = 'Dovahzulaanvahlokdovahkiinmulaagfenlosonikaanzulkoraavvahruktdovahhevnoraakmorokeinahkriindinokvokunzeymahzahkrii';
lines[57] = "First line of a mod's message\nand its second line, after a line break, with a tab\there";
lines[58] = 'Объект добавлен: Меч Клинков (2) · 追加されました: ブレイズソード · Ajouté : Épée des Lames · Hinzugefügt: Klingenschwert';
lines[59] = "Quest item | can't be removed | \"The Elder Scroll (Dragon)\" <unknown> 100% & more";

fixture.scenarios.stress.data.lines = lines;
fixture.scenarios.stress.data.more = lines.slice(0, 12);
writeFileSync(file, JSON.stringify(fixture, null, 2) + '\n');
console.log(new Set(lines).size, 'distinct of', lines.length);
