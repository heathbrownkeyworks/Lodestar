// How far the player has moved each of Lodestar's HUD parts in the arrange view (docs/contracts/widgets.md,
// "Parts"), by the part's name as its page's layout names it. Core sends it with the theme ("shift": { name:
// [dx, dy] }, in full units); a part not in it is where its page puts it.
import { frameUnit } from './unit.js';

let shifts = $state({});
let pixels = $state(1); // a full unit (--uf) in pixels
let watching = false;

export function takeShifts(value) {
  shifts = value && typeof value === 'object' && !Array.isArray(value) ? value : {};
  pixels = frameUnit();
  if (!watching) {
    watching = true;
    window.addEventListener('resize', () => (pixels = frameUnit()));
  }
}

// The CSS translate that puts the part named name where the player put it, or '' where it has not been moved.
// For the part's outermost element: style:translate={shiftOf('Vitals')}. In pixels: Ultralight draws a custom
// property inside a transform wrong (docs/ultralight-risks.md).
export function shiftOf(name) {
  const shift = shifts[name];
  if (!Array.isArray(shift) || !Number.isFinite(shift[0]) || !Number.isFinite(shift[1]) || (shift[0] === 0 && shift[1] === 0)) return '';
  return `${Math.round(shift[0] * pixels * 100) / 100}px ${Math.round(shift[1] * pixels * 100) / 100}px`;
}
