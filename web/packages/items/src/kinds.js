// What the page knows of the game's numbers: the categories a list is sorted into, and what kind of thing an
// item is, for its icon and the word under its name. The game tells neither in words: an item has the game's
// filter flags and its form type (docs/contracts/items-shared.md), and these tables are the page's reading of
// them. The filter flags are guesses until they are checked in the game.

const all = { id: 'all', label: 'All', art: 'cat-all', flag: 0 };

// The magic menu's "All" is what the game's is: every category but the active effects (its flag is 0xFFFFFEFF).
const magicAll = { ...all, flag: 0x3ff & ~0x100 };

// The inventory's categories, in the game's order. Every menu that lists items has these.
const itemKinds = [
  { id: 'favorites', label: 'Favorites', art: 'cat-favorites', flag: 0x1 },
  { id: 'weapons', label: 'Weapons', art: 'cat-weapons', flag: 0x2 },
  { id: 'apparel', label: 'Apparel', art: 'cat-apparel', flag: 0x4 },
  { id: 'potions', label: 'Potions', art: 'cat-potions', flag: 0x8 },
  { id: 'scrolls', label: 'Scrolls', art: 'cat-scrolls', flag: 0x10 },
  { id: 'food', label: 'Food', art: 'cat-food', flag: 0x20 },
  { id: 'ingredients', label: 'Ingredients', art: 'cat-ingredients', flag: 0x40 },
  { id: 'books', label: 'Books', art: 'cat-books', flag: 0x80 },
  { id: 'keys', label: 'Keys', art: 'cat-keys', flag: 0x100 },
  { id: 'misc', label: 'Misc', art: 'cat-misc', flag: 0x200 },
];

// The magic menu's.
const magicKinds = [
  { id: 'favorites', label: 'Favorites', art: 'cat-favorites', flag: 0x1 },
  { id: 'alteration', label: 'Alteration', art: 'skill-alteration', flag: 0x2 },
  { id: 'illusion', label: 'Illusion', art: 'skill-illusion', flag: 0x4 },
  { id: 'destruction', label: 'Destruction', art: 'skill-destruction', flag: 0x8 },
  { id: 'conjuration', label: 'Conjuration', art: 'skill-conjuration', flag: 0x10 },
  { id: 'restoration', label: 'Restoration', art: 'skill-restoration', flag: 0x20 },
  { id: 'shouts', label: 'Shouts', art: 'cat-shouts', flag: 0x40 },
  { id: 'powers', label: 'Powers', art: 'cat-powers', flag: 0x80 },
  { id: 'effects', label: 'Effects', art: 'cat-effects', flag: 0x100 },
];

// In a menu with two sides the other side's flags are the player's, ten bits up.
const OTHER_SIDE = 10;
const FLAGS = 0x3ff;

export const flagsOf = (row, sides) => (sides && !row.mine ? row.filter >>> OTHER_SIDE : row.filter) & FLAGS;

// The categories that have something in them, after "All": an empty one is not shown.
export function kindsOf(menu, rows, sides) {
  let has = 0;
  for (const row of rows) has |= flagsOf(row, sides);
  return menu === 'magic' ? [magicAll, ...magicKinds.filter((kind) => has & kind.flag)] : [all, ...itemKinds.filter((kind) => has & kind.flag)];
}

// The game's form types (RE::FormType), as far as these menus list them.
const forms = {
  18: { art: 'cat-effects', word: 'Active effect' },
  22: { art: 'cat-magic', word: 'Spell' },
  23: { art: 'cat-scrolls', word: 'Scroll' },
  26: { art: 'cat-apparel', word: 'Apparel' },
  27: { art: 'cat-books', word: 'Book' },
  30: { art: 'cat-ingredients', word: 'Ingredient' },
  31: { art: 'torch', word: 'Light' },
  32: { art: 'cat-misc', word: '' },
  41: { art: 'cat-weapons', word: 'Weapon' },
  42: { art: 'arrow', word: 'Ammunition' },
  45: { art: 'cat-keys', word: 'Key' },
  46: { art: 'cat-potions', word: 'Potion' },
  52: { art: 'soul-gem', word: 'Soul gem' },
  119: { art: 'cat-shouts', word: 'Shout' },
};

const unknown = { art: 'cat-misc', word: '' };

// What kind of thing a row is: { art, word }. When the plugin sends a specific icon (per-weapon, or
// per-armor-type & slot: Heavy/Light/Clothing head/hands/body/feet/shoulders/misc), prefer it; otherwise
// fall back to form type and filter flags.
export function kindOf(row, menu, sides) {
  const flags = flagsOf(row, sides);
  if (menu === 'magic') {
    if (row.type === 22 || row.type === 18 || row.type === 119) {
      const kind = magicKinds.find((each) => each.flag !== 0x1 && flags & each.flag);
      if (row.type === 22 && kind) return { art: kind.art, word: kind.id === 'powers' ? 'Power' : kind.label };
    }
  } else if (row.type === 46) {
    if (row.consumableClass) {
      const fallbackArt =
        row.consumableClass === 'Alcohol' || row.consumableClass === 'Drink'
          ? 'drink'
          : row.consumableClass === 'Food'
            ? 'cat-food'
            : row.consumableClass === 'Poison'
              ? 'poison'
              : 'cat-potions';
      return { art: row.art || fallbackArt, word: row.consumableClass };
    }
    if (flags & 0x20) {
      return { art: row.art || 'cat-food', word: row.art === 'drink' ? 'Drink' : 'Food' };
    }
  }
  const base = forms[row.type] ?? unknown;
  if (row.art || row.armorClass || row.bookClass || row.miscClass) {
    return { art: row.art || base.art, word: row.armorClass || row.bookClass || row.miscClass || base.word };
  }
  return base;
}
