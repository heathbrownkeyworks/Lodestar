// A skill's tree of perks, as the page reads it: what state a perk is in, where its star stands in the page's
// box, the lines between stars, and which star lies nearest in a direction. The game's positions are its own
// grid (docs/contracts/skills.md); nothing here trusts their range, or that the links make sense.

const whole = (value) => (typeof value === 'number' && isFinite(value) ? value : 0);
const ranksOf = (node) => (Array.isArray(node?.ranks) ? node.ranks.filter((rank) => rank && typeof rank === 'object') : []);

// The nodes the page can draw: objects with a number for an id, the first of each id.
export function nodesOf(tree) {
  const seen = new Set();
  return (Array.isArray(tree) ? tree : []).filter((node) => {
    if (!node || typeof node !== 'object' || typeof node.id !== 'number' || seen.has(node.id)) return false;
    seen.add(node.id);
    return true;
  });
}

// What can be said of a perk now:
//   ranks, taken   its ranks, and how many the player has
//   next           the rank that would be taken, or null when all are (or it has none)
//   shown          the rank the card tells of: the next one, or the last when all are taken
//   state          'taken' (every rank), 'part' (some), 'can' (the next can be taken now) or 'not'
//   can            the next rank can be taken now
//   lacks          what is missing when it cannot: 'way' (a perk before it), 'level' (the skill's level),
//                  'other' (a condition the page cannot name), 'point' (a perk to spend)
// level is the skill's level without effects, which is what the game holds a perk's level against.
// The game's perks ask for the perk before them in their own conditions too, so "met" is false for every
// perk whose way is shut: 'other' is only said of a perk whose way is open.
export function stateOf(node, points, level) {
  const ranks = ranksOf(node);
  const taken = ranks.filter((rank) => rank.taken).length;
  const next = ranks.find((rank) => !rank.taken) ?? null;
  const lacks = [];
  if (next) {
    if (node.open === false) lacks.push('way');
    if (next.met === false) {
      if (typeof level === 'number' && whole(next.level) > level) lacks.push('level');
      else if (node.open !== false) lacks.push('other');
    }
    if (!(points > 0)) lacks.push('point');
  }
  const can = !!next && !lacks.length;
  const state = ranks.length && !next ? 'taken' : can ? 'can' : taken ? 'part' : 'not';
  return { ranks, taken, next, shown: next ?? ranks[ranks.length - 1] ?? null, state, can, lacks };
}

// Where each node stands in a box of the given size, and the lines to its parents.
//   places   [{ node, x, y }], in the box's own lengths from its top left
//   lines    [{ from, to, x, y, length, angle }]: from a parent's place to its child's, angle in radians
//   near     the least distance between two stars: how large a star and its name may be drawn
// The game's y runs up; the box's runs down. Two nodes the game puts on one spot are set side by side.
export function layout(tree, width, height) {
  const nodes = nodesOf(tree);
  if (!nodes.length || !(width > 0) || !(height > 0)) return { places: [], lines: [], near: 0 };

  const spots = new Set();
  const at = nodes.map((node) => {
    let x = whole(node.x);
    const y = whole(node.y);
    while (spots.has(`${x}|${y}`)) x += 0.45;
    spots.add(`${x}|${y}`);
    return { node, x, y };
  });
  const least = (of) => Math.min(...at.map(of));
  const most = (of) => Math.max(...at.map(of));
  const left = least((p) => p.x);
  const low = least((p) => p.y);
  const across = most((p) => p.x) - left;
  const up = most((p) => p.y) - low;

  const places = at.map(({ node, x, y }) => ({
    node,
    x: across > 0 ? ((x - left) / across) * width : width / 2,
    y: up > 0 ? (1 - (y - low) / up) * height : height / 2,
  }));
  const placeOf = new Map(places.map((place) => [place.node.id, place]));

  const lines = [];
  for (const place of places) {
    for (const id of Array.isArray(place.node.parents) ? place.node.parents : []) {
      const parent = placeOf.get(id);
      if (!parent || parent === place) continue;
      const dx = place.x - parent.x;
      const dy = place.y - parent.y;
      lines.push({ from: parent.node, to: place.node, x: parent.x, y: parent.y, length: Math.hypot(dx, dy), angle: Math.atan2(dy, dx) });
    }
  }

  let near = Infinity;
  for (let a = 0; a < places.length; a += 1) {
    for (let b = a + 1; b < places.length; b += 1) near = Math.min(near, Math.hypot(places[a].x - places[b].x, places[a].y - places[b].y));
  }
  return { places, lines, near: isFinite(near) ? near : Math.min(width, height) };
}

const ways = { up: [0, -1], down: [0, 1], left: [-1, 0], right: [1, 0] };

// The id of the star nearest to the given one in a direction, or null when none lies that way. A star
// straight ahead is taken before a nearer one off to the side.
export function toward(places, from, direction) {
  const here = places.find((place) => place.node.id === from);
  const [wx, wy] = ways[direction] ?? [];
  if (!here || wx === undefined) return null;
  let best = null;
  let least = Infinity;
  for (const place of places) {
    if (place === here) continue;
    const dx = place.x - here.x;
    const dy = place.y - here.y;
    const ahead = dx * wx + dy * wy;
    const aside = Math.abs(dx * wy - dy * wx);
    if (ahead < 1 || aside > ahead * 2.2) continue;
    const cost = ahead + aside * 2;
    if (cost < least) {
      least = cost;
      best = place.node.id;
    }
  }
  return best;
}

// The star the keys land on when they come into a tree: the first perk, which is the lowest one that needs
// no other.
export function rootOf(tree) {
  const nodes = nodesOf(tree);
  const free = nodes.filter((node) => !(Array.isArray(node.parents) && node.parents.length));
  const among = free.length ? free : nodes;
  return among.reduce((lowest, node) => (lowest === null || whole(node.y) < whole(lowest.y) ? node : lowest), null)?.id ?? null;
}
