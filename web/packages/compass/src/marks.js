// What the plugin says of a marker, as the compass draws it (docs/contracts/compass.md).

import { placeArt } from '@lodestar/ui/places';

export { placeArt };

// What lies above what where two stand on the same bearing: a quest above all, a foe above a place.
const rank = { other: 0, undiscovered: 0, place: 1, player: 2, foe: 3, door: 4, quest: 5 };

// One marker of the plugin's as the Compass component takes it: { bearing, alpha, art, kind, unknown, feet }.
function drawn({ bearing, alpha, kind, type, art, unknown, feet }) {
  const mark = { bearing, alpha, ...(typeof feet === 'number' ? { feet } : {}) };
  if (kind === 'quest') return { ...mark, art: 'quest-marker', kind: 'quest' };
  // The door on the way to a quest is the quest's, as far as the player cares.
  if (kind === 'door') return { ...mark, art: 'map-door', kind: 'quest' };
  if (kind === 'player') return { ...mark, art: 'map-custom' };
  if (kind === 'foe') return { ...mark, kind: 'foe' };
  if (kind === 'place') return { ...mark, art: art || placeArt(type) };
  // The setting can draw a place not yet found as "?", which says nothing of what it is.
  if (kind === 'undiscovered') return { ...mark, art: art || placeArt(type), kind: 'undiscovered', ...(unknown ? { unknown: true } : {}) };
  // A marker the plugin could not name: something is there.
  return { ...mark, art: 'map-landmark', kind: 'undiscovered' };
}

// The plugin's markers in the order they are drawn, the last on top. focus.mark is the index of the faced one
// in the plugin's order, which the drawing order is not, so it is marked before the sort. Each mark gets a
// stable key (from its plugin id when present, else its kind/art/type) so Svelte never reuses an icon element
// for a different marker as markers enter or leave the strip.
export function drawnMarks(marks = [], focus = null) {
  const seen = new Map();
  return marks
    .map((mark, at) => ({ mark, at }))
    .sort((a, b) => (rank[a.mark.kind] ?? 0) - (rank[b.mark.kind] ?? 0) || a.at - b.at)
    .map(({ mark, at }) => {
      const base = mark.id ? `id:${mark.id}` : `${mark.kind ?? ''}:${mark.art || mark.type || ''}`;
      const count = (seen.get(base) ?? 0) + 1;
      seen.set(base, count);
      const key = count === 1 ? base : `${base}#${count}`;
      const out = { ...drawn(mark), key };
      return focus && at === focus.mark ? { ...out, focused: true } : out;
    });
}

// A distance in whole feet as the label writes it: "85 ft", "1,240 ft". The comma is put in by hand, so as
// not to count on Ultralight's Intl.
export function feetText(feet) {
  return `${String(Math.round(Math.abs(feet))).replace(/\B(?=(\d{3})+(?!\d))/g, ',')} ft`;
}

// Formats a distance from feet into either feet ("1,240 ft") or meters ("380 m").
export function distanceText(feet, units = 'feet') {
  if (units === 'meters') {
    const raw = Math.abs(feet) * 0.3048;
    const rounded = raw < 10 ? Math.round(raw) : raw < 1000 ? Math.round(raw / 5) * 5 : Math.round(raw / 10) * 10;
    return `${String(rounded).replace(/\B(?=(\d{3})+(?!\d))/g, ',')} m`;
  }
  return feetText(feet);
}
