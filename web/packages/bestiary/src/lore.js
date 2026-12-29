// What the page makes of the Bestiary's words: its names, written in capitals, and its icon names for loot and for
// resistances, which its own movie draws as pictures with no words. The words given them here are Lodestar's.

// Words that stay small inside a name.
const small = new Set(['a', 'an', 'and', 'at', 'by', 'for', 'in', 'of', 'on', 'or', 'the', 'to', 'with']);

// A name as the page shows it: one written all in capitals ("DWARVEN ARMORED MUDCRAB") or all in small letters
// ("unique enemies") in title case; any other is the author's and stays as it is ("DacOda").
export function named(text) {
  const raw = String(text ?? '').trim();
  if (!raw) return '';
  if (raw !== raw.toUpperCase() && raw !== raw.toLowerCase()) return raw;
  return raw
    .toLowerCase()
    .split(/(\s+|-)/)
    .map((word, i) => (i > 0 && small.has(word) ? word : word.charAt(0).toUpperCase() + word.slice(1)))
    .join('');
}

// A resistance or weakness: its words and Lodestar's painted icon. A type not here shows its own name.
const traitsByType = {
  fire: { label: 'Fire', art: 'fire' },
  frost: { label: 'Frost', art: 'frost' },
  shock: { label: 'Shock', art: 'shock' },
  firefrost: { label: 'Fire and frost', art: 'fire' },
  poison: { label: 'Poison', art: 'poison' },
  disease: { label: 'Disease', art: 'disease' },
  magic: { label: 'Magic', art: 'cat-magic' },
  sun: { label: 'Sun', art: 'sun' },
  silver: { label: 'Silver', art: 'ingot' },
  slash: { label: 'Slashing', art: 'sword' },
  pierce: { label: 'Piercing', art: 'dagger' },
  bludgeon: { label: 'Blunt', art: 'mace' },
  bolt: { label: 'Bolts', art: 'crossbow' },
  fist: { label: 'Unarmed', art: 'gauntlets' },
  sneak: { label: 'Sneak attacks', art: 'skill-sneak' },
  affect: { label: 'Mind magic', art: 'skill-illusion' },
  skull: { label: 'Killing blows', art: 'damage' },
};

export function trait(type) {
  return traitsByType[type] ?? { label: named(type.replace(/_/g, ' ')), art: 'info' };
}

// A thing a creature leaves: the Bestiary's icon name to Lodestar's painted icon.
const lootArt = {
  ingredient: 'cat-ingredients',
  mushroom: 'cat-ingredients',
  food: 'food-meat',
  hide: 'hide',
  hidewhite: 'hide',
  hideblack: 'hide',
  hidedark: 'hide',
  gold: 'gold',
  soulgem: 'soul-gem',
  soulgembig: 'soul-gem',
  gem: 'gem',
  ore: 'ore',
  dwarven: 'ingot',
  amulet: 'amulet',
  pendant: 'amulet',
  armor: 'cuirass',
  mask: 'helmet',
  shield: 'shield',
  shoes: 'boots',
  glove: 'gauntlets',
  pants: 'clothes',
  slash: 'sword',
  pierce: 'dagger',
  weapon: 'cat-weapons',
  staff: 'staff',
  bolt: 'arrow',
  poison: 'poison',
  potionhealth: 'potion-health',
  potionfrost: 'cat-potions',
  scroll: 'cat-scrolls',
  book: 'cat-books',
  key: 'cat-keys',
  magic: 'cat-magic',
  pickaxe: 'clutter',
  skull: 'clutter',
};

export const lootIcon = (icon) => lootArt[icon] ?? 'clutter';
