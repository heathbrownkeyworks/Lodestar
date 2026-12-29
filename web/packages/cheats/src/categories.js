// The Cheat Menu's categories of items, in the order the plugin lists them (docs/contracts/cheats.md): the id
// the plugin sends, the word the page shows, and the painted icon (Art.svelte) that stands for it.
export const categories = [
  { id: 'weapons', label: 'Weapons', art: 'cat-weapons' },
  { id: 'armor', label: 'Armor', art: 'cat-apparel' },
  { id: 'ammo', label: 'Ammo', art: 'quiver' },
  { id: 'potions', label: 'Potions', art: 'cat-potions' },
  { id: 'ingredients', label: 'Ingredients', art: 'cat-ingredients' },
  { id: 'scrolls', label: 'Scrolls', art: 'cat-scrolls' },
  { id: 'books', label: 'Books', art: 'cat-books' },
  { id: 'spelltomes', label: 'Spell Tomes', art: 'spell-tome' },
  { id: 'keys', label: 'Keys', art: 'cat-keys' },
  { id: 'lights', label: 'Lights', art: 'torch' },
  { id: 'soulgems', label: 'Soul Gems', art: 'soul-gem' },
  { id: 'ingots', label: 'Ingots & Ore', art: 'ingot' },
  { id: 'misc', label: 'Misc', art: 'cat-misc' },
];

// A category by its id, or undefined for one the page does not know.
export const categoryOf = (id) => categories.find((category) => category.id === id);
