// The columns of an item list (Name, Type, Weight, Value), what the Type column calls each item, and the
// orders the list can be sorted in. A list opens by name, A to Z; a click on a
// column's heading sorts by it, a second click reverses it, and so on. Name and Type start A to Z; Weight and
// Value start from the most.

export const COLUMNS = [
  { id: 'name', word: 'Name', short: 'Name', first: 'up' },
  { id: 'type', word: 'Type', short: 'Type', first: 'up' },
  { id: 'weight', word: 'Weight', short: 'Wt', first: 'down' },
  { id: 'value', word: 'Value', short: 'Val', first: 'down' },
];

// How a list is sorted: the column, and 'up' (A to Z, least first) or 'down' (Z to A, most first).
export const FIRST_SORT = { by: 'name', way: 'up' };

const columnOf = (id) => COLUMNS.find((column) => column.id === id) ?? COLUMNS[0];

// A click on a column's heading: the same column turns about, another starts its own way.
export function sortBy(sort, id) {
  if (sort.by === id) return { by: id, way: sort.way === 'up' ? 'down' : 'up' };
  return { by: id, way: columnOf(id).first };
}

// The next column, round and round, its own way first.
export function nextSort(sort) {
  const at = COLUMNS.findIndex((column) => column.id === sort.by);
  return sortBy(sort, COLUMNS[(at + 1) % COLUMNS.length].id);
}

export const turnSort = (sort) => ({ by: sort.by, way: sort.way === 'up' ? 'down' : 'up' });

// What a sort the page remembered is, kept to what it can be.
export function soundSort(sort) {
  const column = COLUMNS.find((each) => each.id === sort?.by);
  return column ? { by: column.id, way: sort.way === 'down' ? 'down' : 'up' } : FIRST_SORT;
}

// The weapon's kind, by the icon the plugin sends for it.
const weapons = {
  sword: 'Sword',
  greatsword: 'Greatsword',
  'war-axe': 'War Axe',
  battleaxe: 'Battleaxe',
  mace: 'Mace',
  warhammer: 'Warhammer',
  dagger: 'Dagger',
  bow: 'Bow',
  crossbow: 'Crossbow',
  staff: 'Staff',
};

// Worn things whose icon says more than their armor class.
const worn = { shield: 'Shield', ring: 'Ring', amulet: 'Amulet', circlet: 'Circlet' };

// The game's form types (RE::FormType) as words, where the icon says nothing more.
const forms = {
  23: 'Scroll',
  26: 'Clothing',
  27: 'Book',
  30: 'Ingredient',
  31: 'Torch',
  32: 'Misc',
  41: 'Weapon',
  42: 'Ammunition',
  45: 'Key',
  46: 'Potion',
  52: 'Soul Gem',
};

// "Heavy armor" as a heading's words: "Heavy Armor".
const titled = (words) => words.replace(/\b\w/g, (letter) => letter.toUpperCase());

// The most the page can say of what kind of thing an item is: Sword, Heavy Armor, Ring, Poison, Food, Gold.
// flags: the item's category flags (kinds.js flagsOf), for food, which the game lists as a potion.
export function typeOf(row, flags) {
  const art = row.art ?? '';
  if (row.type === 41) return weapons[art] ?? 'Weapon';
  if (row.type === 26) return worn[art] ?? (row.armorClass ? titled(row.armorClass) : 'Clothing');
  if (row.type === 46) {
    if (row.consumableClass) return row.consumableClass;
    return art === 'poison' ? 'Poison' : art === 'drink' ? 'Drink' : art.startsWith('food') || flags & 0x20 ? 'Food' : 'Potion';
  }
  if (row.type === 27) {
    if (row.bookClass) return row.bookClass;
    return art === 'spell-tome' ? 'Spell Tome' : art === 'note' ? 'Note' : 'Book';
  }
  if (row.type === 32) {
    if (row.miscClass) return row.miscClass;
    return art === 'gold' ? 'Gold' : art === 'lockpick' ? 'Lockpick' : art === 'gem' ? 'Gem' : art === 'ore' ? 'Ore' : art === 'ingot' ? 'Ingot' : 'Misc';
  }
  return forms[row.type] ?? 'Misc';
}

const byName = (a, b) => a.name.localeCompare(b.name) || a.row.index - b.row.index;
const number = (value) => (typeof value === 'number' && isFinite(value) ? value : -Infinity);

// The rows in the order asked for. Rows that are alike in the column sorted by stay A to Z by name.
// name(row) and type(row) are what the page shows for them.
export function sortRows(rows, sort, name, type) {
  const keyed = rows.map((row) => ({ row, name: name(row), type: type(row) }));
  const flip = sort.way === 'down' ? -1 : 1;
  const compare = {
    name: (a, b) => flip * byName(a, b),
    type: (a, b) => flip * a.type.localeCompare(b.type) || byName(a, b),
    weight: (a, b) => flip * (number(a.row.weight) - number(b.row.weight)) || byName(a, b),
    value: (a, b) => flip * (number(a.row.value) - number(b.row.value)) || byName(a, b),
  }[sort.by];
  return keyed.sort(compare).map((each) => each.row);
}
