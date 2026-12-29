// The list menu's tree, from the entries the mod sent (docs/contracts/uiext.md, kind "list"). An entry is known
// by its place in `entries`: ids are the mod's own and may repeat, and the page answers with a place.
//
// The top level is the entries whose parent is -1. An entry's children are the entries whose parent is its id,
// as UIExtensions' movie found them when the entry was chosen (it did not trust the mod's hasChildren); an entry
// whose id is -1 so has the top level under it, as in the movie and the plugin.

// The places of a level, in the order the mod sent them. `parent` is the place of the entry the level is under,
// or -1 for the top.
export function levelOf(entries, parent) {
  const id = parent < 0 ? -1 : entries[parent]?.id;
  if (id === undefined) return [];
  const places = [];
  entries.forEach((entry, place) => {
    if (entry.parent === id) places.push(place);
  });
  return places;
}

// How many children an entry has.
export function childCount(entries, place) {
  const id = entries[place]?.id;
  if (id === undefined) return 0;
  let count = 0;
  for (const entry of entries) if (entry.parent === id) count += 1;
  return count;
}

// What a row says: the entry's text without the spaces a mod put round it (Phenderix Weather Changer starts
// every weather with one, to sit clear of the Flash list's edge).
export const textOf = (entry) => String(entry?.text ?? '').trim();

// A level in the order of its rows' text, as the movie sorted when the mod asked: case set aside, and no Intl
// in the host, so plain code points. Rows of the same text keep the mod's order.
export function sorted(entries, places) {
  const key = (place) => textOf(entries[place]).toLowerCase();
  return [...places].sort((a, b) => {
    const ka = key(a);
    const kb = key(b);
    return ka < kb ? -1 : ka > kb ? 1 : a - b;
  });
}

// A short name for a list, so that its place is remembered (memory.js) for the same list when the mod opens it
// again: its top level's rows, folded into a number.
export function signature(entries) {
  let hash = 5381;
  for (const place of levelOf(entries, -1)) {
    const text = `${textOf(entries[place])}\n`;
    for (let i = 0; i < text.length; i += 1) hash = ((hash * 33) ^ text.charCodeAt(i)) >>> 0;
  }
  return hash.toString(36);
}

// The path of parents the player had open, if it still leads somewhere in entries sent since: each place is still
// an entry with the same text, under the one before it. Else the top.
export function keepPath(path, before, entries) {
  let parent = -1;
  for (const place of path) {
    if (!entries[place] || textOf(entries[place]) !== textOf(before[place]) || !levelOf(entries, parent).includes(place)) return [];
    parent = place;
  }
  return path;
}
