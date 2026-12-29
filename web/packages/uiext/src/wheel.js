// The wheel menu's eight places and how the keys move between them (docs/contracts/uiext.md, kind "wheel").
//
// Where each place sits is UIExtensions' own layout (wheelmenu.swf, its _options' rot): two arcs of four, with
// the top and the foot of the ring open. Places 0 to 3 go down the left arc and 4 to 7 down the right, each at
// the same height as its partner across. An angle is in degrees clockwise from straight up.
export const angles = [-37, -72, -107, -142, 37, 72, 107, 142];

const side = (place) => (place < 4 ? 0 : 1);
const row = (place) => place % 4;
const at = (column, height) => column * 4 + height;

// An option can be chosen when the mod enabled it.
export const usable = (options, place) => !!options[place]?.enabled;

// An empty place: no name, and nothing to choose. It is drawn as a bare socket.
export const empty = (option) => !option?.enabled && !String(option?.text ?? '').trim() && !String(option?.label ?? '').trim();

// The place to highlight first, from the one the mod asked for: the first enabled place from it onwards, or
// else the nearest before it, as the movie's GetNearestOption found it (setWheelSelection). -1 when none can be
// chosen. A place the mod gave as -1 is looked for from the first.
export function nearest(options, wanted) {
  const from = Math.max(0, Math.min(7, Number.isInteger(wanted) ? wanted : 0));
  for (let place = from; place < 8; place += 1) if (usable(options, place)) return place;
  for (let place = from - 1; place >= 0; place -= 1) if (usable(options, place)) return place;
  return -1;
}

// Where an arrow moves the highlight from `place`, or `place` when it goes nowhere.
//   up, down     along the arc the highlight is on, to the next enabled place above or below; nowhere at the
//                arc's end
//   left, right  across to the other arc: the enabled place there at the same height, or the nearest to it
//                (the higher of two as near); nowhere when the highlight is already on that side
// A stick pushed on a diagonal types both of its arrows, and they move it one step each.
export function step(options, place, direction) {
  if (place < 0) return nearest(options, 0);
  const column = side(place);
  const height = row(place);
  if (direction === 'up' || direction === 'down') {
    const by = direction === 'up' ? -1 : 1;
    for (let h = height + by; h >= 0 && h < 4; h += by) if (usable(options, at(column, h))) return at(column, h);
    return place;
  }
  const to = direction === 'left' ? 0 : direction === 'right' ? 1 : column;
  if (to === column) return place;
  for (let off = 0; off < 4; off += 1) {
    for (const h of [height - off, height + off]) if (h >= 0 && h < 4 && usable(options, at(to, h))) return at(to, h);
  }
  return place;
}

// Each place's slice of the ring, for the mouse: from halfway to the place before it to halfway to the one after
// it, round the ring. The open top and foot are shared between the places either side of them.
export const slices = (() => {
  const round = angles.map((angle, place) => ({ place, angle: (angle + 360) % 360 })).sort((a, b) => a.angle - b.angle);
  return round.map(({ place, angle }, i) => {
    const before = round[(i + 7) % 8].angle;
    const after = round[(i + 1) % 8].angle;
    const from = angle - ((angle - before + 360) % 360) / 2;
    const to = angle + ((after - angle + 360) % 360) / 2;
    return { place, from, to };
  });
})();

// The place whose slice holds an angle.
export function placeAt(degrees) {
  const a = ((degrees % 360) + 360) % 360;
  for (const { place, from, to } of slices) {
    const lo = ((from % 360) + 360) % 360;
    const span = to - from;
    if ((a - lo + 360) % 360 < span) return place;
  }
  return -1;
}

// An SVG path for a ring's slice from `from` to `to` degrees, between two radii, round 0, 0.
export function slicePath(from, to, inner, outer) {
  const point = (degrees, radius) => {
    const turn = (degrees * Math.PI) / 180;
    return `${(Math.sin(turn) * radius).toFixed(2)} ${(-Math.cos(turn) * radius).toFixed(2)}`;
  };
  const large = to - from > 180 ? 1 : 0;
  return `M${point(from, inner)}L${point(from, outer)}A${outer} ${outer} 0 ${large} 1 ${point(to, outer)}L${point(to, inner)}A${inner} ${inner} 0 ${large} 0 ${point(from, inner)}Z`;
}

// The painted icon for an icon name of UIExtensions' set (skyui_icons_psychosteve), by what the name says.
// None for a name Lodestar has no picture for: the place then shows its mark alone.
const icons = [
  [/sword|blade|weapon/, 'sword'],
  [/dagger/, 'dagger'],
  [/axe/, 'war-axe'],
  [/mace|hammer/, 'mace'],
  [/bow|arrow|ammo/, 'bow'],
  [/staff/, 'staff'],
  [/shield/, 'shield'],
  [/helm|head/, 'helmet'],
  [/armou?r|cuirass/, 'cuirass'],
  [/boot|feet/, 'boots'],
  [/glove|gauntlet|hand/, 'gauntlets'],
  [/ring/, 'ring'],
  [/amulet|necklace/, 'amulet'],
  [/potion|drink/, 'potion-health'],
  [/poison/, 'poison'],
  [/food|eat|feed/, 'food-meat'],
  [/ingredient|herb/, 'cat-ingredients'],
  [/scroll/, 'cat-scrolls'],
  [/book|tome/, 'spell-tome'],
  [/key/, 'cat-keys'],
  [/soul/, 'soul-gem'],
  [/gem/, 'gem'],
  [/gold|coin|trade|barter/, 'gold'],
  [/fire|flame/, 'fire'],
  [/frost|ice/, 'frost'],
  [/shock|lightning/, 'shock'],
  [/heal|restor/, 'heal'],
  [/spell|magic/, 'cat-magic'],
  [/shout/, 'cat-shouts'],
  [/power/, 'cat-powers'],
  [/horse|mount|ride/, 'horse'],
  [/follow/, 'follow'],
  [/wait|sleep|rest/, 'wait'],
  [/talk|speak|dialog/, 'persuade'],
  [/home|house/, 'map-home'],
  [/torch|light/, 'torch'],
  [/lock|pick/, 'lockpick'],
];
export function artFor(name) {
  const said = String(name ?? '').toLowerCase();
  if (!said) return '';
  return icons.find(([pattern]) => pattern.test(said))?.[1] ?? '';
}

// A mod's colour for an option's name, as CSS, when it is one the plate can show: white is the movie's own,
// and a colour too dark to read on the plate is the mod greying a name out, which the page does its own way.
export function inkOf(color) {
  if (!Number.isInteger(color) || color < 0 || color === 0xffffff) return '';
  const r = (color >> 16) & 255;
  const g = (color >> 8) & 255;
  const b = color & 255;
  const light = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255;
  if (light < 0.4) return '';
  return `rgb(${r}, ${g}, ${b})`;
}
