// The Character Sheet's words and figures: what the plugin sends is numbers and ids (docs/contracts/hub.md,
// update { character }), and this is how the page writes them.
import { figure } from '@lodestar/ui';
import { raceArt } from '@lodestar/ui/races';

// A finite number or 0: the sheet never prints NaN.
const num = (value) => (typeof value === 'number' && isFinite(value) ? value : 0);

// A whole number, its thousands apart.
export const whole = (value) => figure(Math.round(num(value)));

// To one place, and none when it is whole: 1.5, 14.2, 3.
export const one = (value) => figure(Math.round(num(value) * 10) / 10);

// To two places, for a weapon's speed, reach and stagger: 0.81.
export const two = (value) => figure(Math.round(num(value) * 100) / 100);

// A percentage: 85%, -50%, 14.2%.
export const percent = (value) => `${one(value)}%`;

// A share of a whole, kept within 0 and 1.
export const part = (value, of) => (num(of) > 0 ? Math.min(1, Math.max(0, num(value) / num(of))) : 0);

export { raceArt };

// The three skill groups, in the game's order, with the standing stone that names each.
export const groups = [
  { id: 'warrior', label: 'Warrior', art: 'stone-warrior' },
  { id: 'mage', label: 'Mage', art: 'stone-mage' },
  { id: 'thief', label: 'Thief', art: 'stone-thief' },
];

// The six resistances, with their painted icon and the stone colour of their ring.
export const resistances = {
  fire: { label: 'Fire', art: 'fire', tone: 'ruby' },
  frost: { label: 'Frost', art: 'frost', tone: 'moonstone' },
  shock: { label: 'Shock', art: 'shock', tone: 'amethyst' },
  poison: { label: 'Poison', art: 'poison', tone: 'emerald' },
  magic: { label: 'Magic', art: 'ward', tone: 'sapphire' },
  disease: { label: 'Disease', art: 'disease', tone: 'amber' },
};

export const vitals = {
  health: { label: 'Health', art: 'health' },
  magicka: { label: 'Magicka', art: 'magicka' },
  stamina: { label: 'Stamina', art: 'stamina' },
};

// A weapon's kind is its painted icon, but for bare hands.
export const weaponArt = (kind) => (kind === 'unarmed' || !kind ? 'damage' : kind);

export const hands = { right: 'Right hand', left: 'Left hand' };

// The painted icon of each faction the plugin names.
export const guildArt = {
  companions: 'quest-companions',
  'dark-brotherhood': 'quest-brotherhood',
  college: 'quest-college',
  'orc-friend': 'map-stronghold',
  'thieves-guild': 'quest-thieves',
  'imperial-legion': 'map-imperial-camp',
  stormcloaks: 'map-stormcloak-camp',
  greybeards: 'map-high-hrothgar',
  volkihar: 'vampire',
  dawnguard: 'quest-dawnguard',
  telvanni: 'map-telvanni-tower',
  'bards-college': 'quest-misc',
};

// A hold's seal is the palace of its city.
export const holdArt = (city = '') => `map-palace-${city.toLowerCase()}`;

export const beasts = { vampire: { label: 'Vampire', art: 'vampire' }, werewolf: { label: 'Werewolf', art: 'werewolf' } };
