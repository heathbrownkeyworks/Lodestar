// Which painted icon a banner is drawn with. The game tells a banner's kind in two ways that do not depend on
// its language: the type (a skill, the player's level, a word of power) and the name of the sound it plays.
// The sounds' names have not been seen in the game, so they are read loosely, by the word in them. A banner
// neither tells apart is drawn with the star.

// The sound's name, by what it says. The first that fits is the one.
const bySound = [
  [/fail/i, 'quest-failed'],
  [/complet|finish/i, 'quest-completed'],
  [/discover|location/i, 'location-discovered'],
  [/soul/i, 'dragon-soul'],
  [/shout|word/i, 'word-of-power'],
  [/skill/i, 'skill-up'],
  [/level/i, 'level-up'],
  [/start|quest/i, 'quest-started'],
];

// banner: what the plugin sends on 'banner' ({ type, sound, dragon, ... }).
export function artOf(banner) {
  if (banner?.type === 3 || banner?.dragon) return 'word-of-power';
  if (banner?.type === 2) return 'level-up';
  if (banner?.type === 1) return 'skill-up';
  const sound = typeof banner?.sound === 'string' ? banner.sound : '';
  for (const [pattern, art] of bySound) {
    if (pattern.test(sound)) return art;
  }
  return 'lodestar';
}

// Every icon artOf can answer with, for the test that each is one there is a file for.
export const used = ['word-of-power', 'level-up', 'skill-up', 'lodestar', ...bySound.map(([, art]) => art)];
