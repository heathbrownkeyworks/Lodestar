// What a column is called when the mod gives it no heading (its _Menu.json names them with $ keys, and a file
// edited by hand can leave one out). The page names it in the mod's own English.
export const headings = {
  player: 'Player',
  defence: 'Defence',
  attack: 'Attack',
  magic: 'Magic',
  warrior: 'Warrior',
  thief: 'Thief',
  faction: 'Faction',
  thane: 'Thane',
  champion: 'Champion',
  equip: 'Equipment',
  armor: 'Armor',
  weapon: 'Weapon',
  effect: 'Effect',
};

// The two screens, as tabs and as the other screen's name on a hint.
export const screens = [
  { id: 'stats', label: 'Stats', art: 'stat-general' },
  { id: 'factions', label: 'Factions', art: 'quest-companions' },
];

// What a fact under the title is called when the mod's field is empty, by id.
export const factNames = { name: 'Name', level: 'Level', race: 'Race', perks: 'Open perks', beast: 'Beast', xp: 'XP' };
