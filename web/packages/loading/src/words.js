// What the page knows beyond what it is told: the painted icons of the races and skills, and how it writes
// the time played. Art names are in @lodestar/ui's art.js.

// The races' icons are shared with the HUD (@lodestar/ui/races).
export { raceArt } from '@lodestar/ui/races';

// By the actor value's name, as the Skills menu has them (web/packages/skills/src/names.js).
const skills = {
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
};

export const skillArt = (id) => skills[id] ?? 'perk';

// "061.12.07" (hours, minutes, seconds, as a save's header writes it) as "61 hours, 12 minutes played".
export function played(text) {
  const match = /^(\d+)\.(\d+)/.exec(String(text ?? ''));
  if (!match) return '';
  const hours = parseInt(match[1], 10);
  const minutes = parseInt(match[2], 10);
  const parts = [];
  if (hours) parts.push(`${hours} ${hours === 1 ? 'hour' : 'hours'}`);
  if (minutes || !hours) parts.push(`${minutes} ${minutes === 1 ? 'minute' : 'minutes'}`);
  return `${parts.join(', ')} played`;
}

// Words cut to a length with an ellipsis, where a line of their own cannot hold more.
export function clipped(text, most) {
  const words = String(text ?? '');
  return words.length > most ? `${words.slice(0, most - 1).trimEnd()}…` : words;
}
