// The painted icon for each of the game's map marker types (RE::MARKER_TYPE, by number), shared by the
// compass and the map's markers.

const places = {
  1: 'map-city',
  2: 'map-town',
  3: 'map-settlement',
  4: 'map-cave',
  5: 'map-camp',
  6: 'map-fort',
  7: 'map-ruin', // a Nordic ruin
  8: 'map-dwarven',
  9: 'map-shipwreck',
  10: 'map-grove',
  11: 'map-landmark',
  12: 'map-dragon-lair',
  13: 'map-farm',
  14: 'map-wood-mill',
  15: 'map-mine',
  16: 'map-imperial-camp',
  17: 'map-stormcloak-camp',
  18: 'map-standing-stone',
  19: 'map-wheat-mill',
  20: 'map-smelter',
  21: 'map-stable',
  22: 'map-imperial-tower',
  23: 'map-clearing',
  24: 'map-pass',
  25: 'map-altar',
  26: 'map-rock',
  27: 'map-lighthouse',
  28: 'map-stronghold',
  29: 'map-giant-camp',
  30: 'map-shack',
  31: 'map-nordic-tower',
  32: 'map-nordic-dwelling',
  33: 'map-dock',
  34: 'map-daedric-shrine',
  53: 'map-miraak-temple',
  54: 'map-raven-rock',
  55: 'map-all-maker-stone', // one of Solstheim's standing stones
  56: 'map-telvanni-tower',
  57: 'map-sea-route', // the way to Skyrim
  58: 'map-sea-route', // the way to Solstheim
  59: 'map-castle-karstaag',
  61: 'map-door',
  64: 'map-custom', // the player's own marker
  65: 'map-player',
};

// 35 to 52: each hold's castle (its jarl's palace) and then its capitol (the city), in the game's order of holds.
const holds = ['riften', 'windhelm', 'whiterun', 'solitude', 'markarth', 'winterhold', 'morthal', 'falkreath', 'dawnstar'];

function holdArt(type) {
  const hold = holds[Math.floor((type - 35) / 2)];
  return (type - 35) % 2 === 0 ? `map-palace-${hold}` : `map-city-${hold}`;
}

// The icon for a map marker type (and optional place name, for High Hrothgar and temples). A type with no icon
// of its own is a landmark.
const templeName = /temple|cathedral|chapel|abbey|chantry|monastery/i;
const jarlPalaceName = /dragonsreach|blue palace|palace of the kings|understone keep|mistveil keep|white hall|highmoon hall|jarl's longhouse/i;

function borrowedCastleArt(name) {
  if (/castle|fort|keep|citadel/i.test(name)) return 'map-fort';
  if (/longhouse/i.test(name)) return 'map-nordic-dwelling';
  if (/palace|manor|estate|home|house|hendraheim/i.test(name)) return 'map-home';
  return 'map-nordic-dwelling';
}

export function placeArt(type, name = '') {
  if (name) {
    const isPlace = (type >= 1 && type <= 59) || type > 66;
    if (isPlace && /high hrothgar/i.test(name) && !/dev aveza/i.test(name)) return 'map-high-hrothgar';
    if ((type === 34 || type === 25 || type > 66) && templeName.test(name)) return 'map-temple';
    if (type >= 45 && type <= 51 && (type - 35) % 2 === 0 && !jarlPalaceName.test(name)) return borrowedCastleArt(name);
  }
  if (type >= 35 && type <= 52) return holdArt(type);
  return places[type] ?? 'map-landmark';
}
