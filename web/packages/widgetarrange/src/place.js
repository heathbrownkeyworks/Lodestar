// Where a widget may be put down (docs/contracts/widgets.md, `place`): on the screen, on the grid, and clear of
// Lodestar's parts and of the other widgets. Every length is in full units of a 1080-line screen.
export const GRID = 8; // a place is a multiple of this
export const GAP = 8; // the room kept between a widget and a part or another widget

const overlaps = (a, b) => a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;

// The parts and widgets a box at x, y of this size would cover: [{ name, x, y, w, h }].
export function covered(box, blocks) {
  return blocks.filter((block) => overlaps(box, block));
}

// The place on the grid nearest to x, y that is on the screen, for a box of w by h.
export function onGrid(x, y, w, h, screen) {
  const most = (room, size) => Math.max(0, Math.floor((room - size) / GRID) * GRID);
  const near = (value, room, size) => Math.min(most(room, size), Math.max(0, Math.round(value / GRID) * GRID));
  return { x: near(x, screen.w, w), y: near(y, screen.h, h) };
}

// Where a box of w by h dropped at x, y comes to rest: the nearest place on the grid that is on the screen and
// keeps GAP clear of every block (the parts, the other widgets). Found ring by ring outwards from where it was
// dropped, so the nearest is found without trying the whole screen. Where the screen has no such place, where
// it was dropped, on the grid.
export function settle(x, y, w, h, screen, blocks) {
  const start = onGrid(x, y, w, h, screen);
  const room = blocks.map((block) => ({ x: block.x - GAP, y: block.y - GAP, w: block.w + 2 * GAP, h: block.h + 2 * GAP }));
  const maxX = Math.max(0, Math.floor((screen.w - w) / GRID) * GRID);
  const maxY = Math.max(0, Math.floor((screen.h - h) / GRID) * GRID);
  const blocked = (cx, cy) => room.some((block) => overlaps({ x: cx, y: cy, w, h }, block));
  if (!blocked(start.x, start.y)) return start;

  const minDx = -Math.floor(start.x / GRID);
  const maxDx = Math.floor((maxX - start.x) / GRID);
  const minDy = -Math.floor(start.y / GRID);
  const maxDy = Math.floor((maxY - start.y) / GRID);
  const maxRing = Math.max(-minDx, maxDx, -minDy, maxDy);

  let best = null;
  let bestDistance = Infinity;
  const check = (cx, cy) => {
    if (blocked(cx, cy)) return;
    const distance = Math.hypot(cx - x, cy - y);
    if (distance < bestDistance) {
      best = { x: cx, y: cy };
      bestDistance = distance;
    }
  };

  for (let ring = 1; ring <= maxRing; ring += 1) {
    // Nothing on this ring or past it can be nearer than what is found already.
    if ((ring - 1) * GRID > bestDistance) break;
    const hasTop = -ring >= minDy;
    const hasBottom = ring <= maxDy;
    const hasLeft = -ring >= minDx;
    const hasRight = ring <= maxDx;
    if (!hasTop && !hasBottom && !hasLeft && !hasRight) break;

    const dxFrom = Math.max(-ring, minDx);
    const dxTo = Math.min(ring, maxDx);
    const dyFrom = Math.max(-ring + 1, minDy);
    const dyTo = Math.min(ring - 1, maxDy);

    // Top and bottom edges include the four corners; left and right exclude them so no corner is tested twice.
    if (hasTop) {
      const cy = start.y - ring * GRID;
      for (let i = dxFrom; i <= dxTo; i += 1) check(start.x + i * GRID, cy);
    }
    if (hasBottom) {
      const cy = start.y + ring * GRID;
      for (let i = dxFrom; i <= dxTo; i += 1) check(start.x + i * GRID, cy);
    }
    if (hasLeft) {
      const cx = start.x - ring * GRID;
      for (let i = dyFrom; i <= dyTo; i += 1) check(cx, start.y + i * GRID);
    }
    if (hasRight) {
      const cx = start.x + ring * GRID;
      for (let i = dyFrom; i <= dyTo; i += 1) check(cx, start.y + i * GRID);
    }
  }
  return best ?? start;
}
