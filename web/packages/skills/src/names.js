// What the page knows of the game's skills beyond what it is told: each one's painted icon, and the three
// groups the game has them in. A skill the page does not know (a mod's) has its group's icon.

// By the actor value's name, which is the skill's id (docs/contracts/skills.md).
const arts = {
  OneHanded: 'skill-one-handed',
  TwoHanded: 'skill-two-handed',
  Marksman: 'skill-archery',
  Block: 'skill-block',
  Smithing: 'skill-smithing',
  HeavyArmor: 'skill-heavy-armor',
  LightArmor: 'skill-light-armor',
  Pickpocket: 'skill-pickpocket',
  Lockpicking: 'skill-lockpicking',
  Sneak: 'skill-sneak',
  Alchemy: 'skill-alchemy',
  Speechcraft: 'skill-speech',
  Alteration: 'skill-alteration',
  Conjuration: 'skill-conjuration',
  Destruction: 'skill-destruction',
  Illusion: 'skill-illusion',
  Restoration: 'skill-restoration',
  Enchanting: 'skill-enchanting',
  VampirePerks: 'vampire',
  WerewolfPerks: 'werewolf',
};

const all = { id: 'all', label: 'All', word: '', art: 'hub-skills' };
const other = { id: 'other', label: 'Other', word: '', art: 'perk' };

// The game's three, under the names of their guardian stones.
const groups = [
  { id: 'combat', label: 'Warrior', word: 'The Warrior', art: 'stone-warrior' },
  { id: 'magic', label: 'Mage', word: 'The Mage', art: 'stone-mage' },
  { id: 'stealth', label: 'Thief', word: 'The Thief', art: 'stone-thief' },
];

export const groupOf = (skill) => groups.find((group) => group.id === skill.group) ?? other;

export const artOf = (skill) => arts[skill.id] ?? groupOf(skill).art;

export const nameOf = (skill) => (typeof skill?.name === 'string' && skill.name.trim()) || 'Unnamed';

// The groups to list the skills under: "All", then each that has a skill. One group alone is no choice, and
// then there are none.
export function groupsOf(skills) {
  const some = [...groups, other].filter((group) => skills.some((skill) => groupOf(skill) === group));
  return some.length > 1 ? [all, ...some] : [all];
}

// A part of a whole, within 0 and 1 whatever the game says.
export const part = (value) => (typeof value === 'number' && value > 0 ? Math.min(1, value) : 0);
