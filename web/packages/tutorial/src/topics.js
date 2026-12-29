// Picks the most fitting Lodestar painted medal and category kicker for a Skyrim tutorial message.
// Every art name matches an existing asset in web/packages/ui/src/art.js so its gemstone aura lights the frame.
const TOPICS = [
  { test: /\benchant|soul\s*gem|disenchant/i, art: 'enchanter', tag: 'Enchanting' },
  { test: /\balchem|potion|poison|ingredient/i, art: 'alchemy-lab', tag: 'Alchemy' },
  { test: /\bsmith|forge|grindstone|workbench|temper|smelt|tanning/i, art: 'forge', tag: 'Smithing' },
  { test: /\bcook|recipe|hearth/i, art: 'cooking-pot', tag: 'Cooking' },
  { test: /\blockpick|pickpocket/i, art: 'lockpick', tag: 'Thievery' },
  { test: /\bsneak|stealth|detect|crime|bounty/i, art: 'eye', tag: 'Stealth' },
  { test: /\bshout|dragon\s*soul|word\s*of\s*power|thu'?um/i, art: 'word-of-power', tag: 'Dragon Shouts' },
  { test: /\bspell|magic|magicka|staff|staves|scroll/i, art: 'hub-magic', tag: 'Magic' },
  { test: /\blevel\s*up|perk|skill|constellation|guardian\s*stone/i, art: 'level-up', tag: 'Progression' },
  { test: /\bfavorite|hotkey|quick\s*slot|group/i, art: 'favorite', tag: 'Favorites' },
  { test: /\bmap|fast\s*travel|compass|waypoint|marker/i, art: 'hub-map', tag: 'Navigation' },
  { test: /\bquest|journal|objective/i, art: 'quests', tag: 'Quests' },
  { test: /\bsurvival|cold|warmth|hunger|fatigue|sleep|exhaust/i, art: 'frost', tag: 'Survival' },
  { test: /\bbarter|merchant|trade|gold|buy|sell/i, art: 'barter', tag: 'Trade' },
  { test: /\bcombat|weapon|block|bash|power\s*attack|bow|archery|dual\s*wield/i, art: 'stat-combat', tag: 'Combat' },
  { test: /\bbestiary|creature|book|read|lore/i, art: 'read', tag: 'Codex' },
  { test: /\binventory|carry\s*weight|encumber|equip|container/i, art: 'hub-items', tag: 'Inventory' },
];

export function topicOf(title = '', text = '') {
  const cleanTitle = String(title ?? '').trim();
  const find = (source) => TOPICS.find((entry) => entry.test.test(source));
  const hit = find(cleanTitle) ?? find(String(text ?? ''));
  if (!hit) {
    return { art: 'help', kicker: 'Tutorial' };
  }
  // Don't echo the title inside the kicker (e.g. "TUTORIAL · FAVORITES" right above "Favorites").
  const echoes =
    cleanTitle.toLowerCase() === hit.tag.toLowerCase() ||
    cleanTitle.toLowerCase().includes(hit.tag.toLowerCase());
  return { art: hit.art, kicker: echoes ? 'Tutorial' : `Tutorial · ${hit.tag}` };
}

// Gamepad button names from Skyrim's ControlMap / GetButtonFromUserEvent start with '360_' or 'PS3_'.
export const isPadKey = (name) => /^(360_|PS3_)/i.test(String(name ?? ''));
export const cleanKeyLabel = (name) => String(name ?? '').replace(/^(360_|PS3_)/i, '');
