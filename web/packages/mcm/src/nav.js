// Moving the selection over a mod's page, laid out as SkyUI lays it out: two columns, an option's place 0 to 127,
// the even places down the left column and the odd ones down the right. The selection stands only on options the
// player can do something with: not an empty place, a header or a hidden option. A disabled one can be stood on,
// for its help line, but not changed.

const kHidden = 2;
const kDisabled = 1;

// The page's options by place: options[i] is the one at place i, or undefined.
export function byPlace(options) {
  const places = [];
  for (const option of options ?? []) places[option.index] = option;
  return places;
}

export const standable = (option) => !!option && option.type > 1 && !(option.flags & kHidden);
export const changeable = (option) => standable(option) && !(option.flags & kDisabled);

// The first place the selection can stand on, top to bottom, left before right; -1 when there is none.
export function first(places) {
  for (let i = 0; i < places.length; i++) if (standable(places[i])) return i;
  return -1;
}

// Up or down the column: the next place in a_by's direction (-1 up, 1 down) that can be stood on, or a_at when
// there is none.
export function along(places, at, by) {
  for (let i = at + 2 * by; i >= 0 && i < places.length; i += 2 * by) if (standable(places[i])) return i;
  return at;
}

// Across to the other column, a_side 0 for the left and 1 for the right: the place there nearest to a_at's row,
// the one above first at a tie. -1 when that column has nothing to stand on.
export function across(places, at, side) {
  const row = Math.floor(at / 2);
  let best = -1;
  let distance = Infinity;
  for (let i = side; i < places.length; i += 2) {
    if (!standable(places[i])) continue;
    const d = Math.abs(Math.floor(i / 2) - row);
    if (d < distance) {
      best = i;
      distance = d;
    }
  }
  return best;
}

// A window's worth of places further along the column, for page up and page down.
export function page(places, at, by, rows) {
  let to = at;
  for (let n = 0; n < rows; n++) {
    const next = along(places, to, by);
    if (next === to) break;
    to = next;
  }
  return to;
}
