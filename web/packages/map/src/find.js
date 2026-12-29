// The location search's own reckoning, with nothing of the page in it: which places a search finds, in what
// order, and which letters of each name it found.

// What kind of place each of the map's marker types is, in a few words, under its name. A type the page does
// not know is said as a place.
const kinds = {
  1: 'City',
  2: 'Town',
  3: 'Settlement',
  4: 'Cave',
  5: 'Camp',
  6: 'Fort',
  7: 'Nordic ruin',
  8: 'Dwemer ruin',
  9: 'Shipwreck',
  10: 'Grove',
  11: 'Landmark',
  12: 'Dragon lair',
  13: 'Farm',
  14: 'Lumber mill',
  15: 'Mine',
  16: 'Imperial camp',
  17: 'Stormcloak camp',
  18: 'Standing stone',
  19: 'Wheat mill',
  20: 'Smelter',
  21: 'Stable',
  22: 'Imperial tower',
  23: 'Clearing',
  24: 'Pass',
  25: 'Shrine',
  26: 'Landmark',
  27: 'Lighthouse',
  28: 'Orc stronghold',
  29: 'Giant camp',
  30: 'Shack',
  31: 'Nordic tower',
  32: 'Nordic dwelling',
  33: 'Dock',
  34: 'Daedric shrine',
  53: 'Temple',
  54: 'Town',
  55: 'Standing stone',
  56: 'Telvanni tower',
  57: 'Sea route',
  58: 'Sea route',
  59: 'Castle',
};

// 35 to 52: each hold's castle, then its capitol.
const jarlPalaceName = /dragonsreach|blue palace|palace of the kings|understone keep|mistveil keep|white hall|highmoon hall|jarl's longhouse/i;
function borrowedCastleKind(name) {
  if (/castle|fort|keep|citadel/i.test(name)) return 'Castle';
  if (/longhouse/i.test(name)) return 'Nordic dwelling';
  if (/palace|manor|estate|home|house|hendraheim/i.test(name)) return 'Home';
  return 'Nordic dwelling';
}

export function kindOf(type, name = '') {
  if (type >= 35 && type <= 52) {
    if ((type - 35) % 2 === 0) {
      if (type >= 45 && name && !jarlPalaceName.test(name)) return borrowedCastleKind(name);
      return "Jarl's palace";
    }
    return 'City';
  }
  return kinds[type] ?? 'Place';
}

// The words of a search, in lower case. Spaces only part them.
export function termsOf(query) {
  return String(query ?? '')
    .toLowerCase()
    .split(/\s+/)
    .filter(Boolean);
}

// The places a search finds: those whose name holds every word of it, anywhere. Those whose name begins with
// the search come first, then those with a word that begins with its first word, then the rest; each in the
// order the places came, which is the game's (by name). No words: every place, as it came.
export function search(places, query) {
  const terms = termsOf(query);
  if (!terms.length) return places;
  const whole = terms.join(' ');
  const ranked = [[], [], []];
  for (const place of places) {
    const name = String(place.name ?? '').toLowerCase();
    if (!terms.every((term) => name.includes(term))) continue;
    if (name.startsWith(whole)) ranked[0].push(place);
    else if (name.split(/\s+/).some((word) => word.startsWith(terms[0]))) ranked[1].push(place);
    else ranked[2].push(place);
  }
  return ranked.flat();
}

// A name in pieces, so that the letters the search found can be drawn lit: [{ text, hit }]. Every place in
// the name where a word of the search stands is lit; pieces that touch or overlap are joined.
export function marks(name, query) {
  const text = String(name ?? '');
  const lower = text.toLowerCase();
  const spans = [];
  for (const term of termsOf(query)) {
    for (let at = lower.indexOf(term); at >= 0; at = lower.indexOf(term, at + term.length)) {
      spans.push([at, at + term.length]);
    }
  }
  if (!spans.length) return [{ text, hit: false }];
  spans.sort((a, b) => a[0] - b[0]);
  const joined = [spans[0]];
  for (const [from, to] of spans.slice(1)) {
    const last = joined.at(-1);
    if (from <= last[1]) last[1] = Math.max(last[1], to);
    else joined.push([from, to]);
  }
  const pieces = [];
  let at = 0;
  for (const [from, to] of joined) {
    if (from > at) pieces.push({ text: text.slice(at, from), hit: false });
    pieces.push({ text: text.slice(from, to), hit: true });
    at = to;
  }
  if (at < text.length) pieces.push({ text: text.slice(at), hit: false });
  return pieces;
}
