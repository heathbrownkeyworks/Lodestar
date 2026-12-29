// What a skinned SkyUI widget's meter is drawn with (docs/contracts/widgets.md, the view `widgets`): its
// painted icon, its colours and the side it fills from, from what the plugin sends. WidgetMeter.svelte draws it.
import { art } from './art.js';

const painted = new Set(Object.values(art).flat());

// Icon names a skin may give that have no painting of their own yet, and the painting that stands in for each
// until one is made (tools/icons). Fertility Mode's three groups (docs/design/08-widget-skins.md): its cycle is
// the moons, a pregnancy the child, and its other states (recovery and the like) a hand holding light.
export const iconStandIns = { cycle: 'moons', pregnant: 'child', other: 'heal' };

// The painted icon for a name the plugin sent: the name itself when it has a painting, its stand-in, or none.
export function iconOf(name) {
  const said = String(name ?? '').trim();
  if (painted.has(said)) return said;
  return iconStandIns[said] ?? '';
}

// 'left', 'right' (the default) or 'both': the way the bar fills, as SkyUI's meter (right grows from the left
// end toward the right, left from the right end, both from the middle). Case is ignored.
export function directionOf(direction) {
  const said = String(direction ?? '').toLowerCase();
  return said === 'left' || said === 'both' ? said : 'right';
}

const channels = (color) => [(color >> 16) & 255, (color >> 8) & 255, color & 255];
const lightness = ([r, g, b]) => (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255;
const css = ([r, g, b]) => `rgb(${Math.round(r)}, ${Math.round(g)}, ${Math.round(b)})`;
const toward = (rgb, to, part) => rgb.map((value) => value + (to - value) * part);

// The mod's colour made light enough to read on the bar's dark groove, keeping its hue: brightened as far as
// it goes, then washed towards white. The same test as the wheel's names (uiext/src/wheel.js, inkOf): a
// lightness of 0.4.
const READABLE = 0.4;
function lifted(rgb, least = READABLE) {
  if (lightness(rgb) >= least) return rgb;
  const top = Math.max(...rgb);
  let lit = top > 0 ? rgb.map((value) => (value * 255) / top) : [0, 0, 0];
  if (lightness(lit) >= least) {
    // As much of the brightening as it takes.
    let low = 0;
    let high = 1;
    for (let i = 0; i < 12; i += 1) {
      const mid = (low + high) / 2;
      if (lightness(rgb.map((value, at) => value + (lit[at] - value) * mid)) >= least) high = mid;
      else low = mid;
    }
    return rgb.map((value, at) => value + (lit[at] - value) * high);
  }
  const short = lightness(lit);
  return toward(lit, 255, (least - short) / (1 - short));
}

// The bar's colours as CSS: { top, base, deep } for its lit top edge, its body and its shaded foot, or null for
// Lodestar's own (ice). As the wheel takes a mod's colours: one not set (-1, or not a number) and white (the
// movie's own) are Lodestar's; one too dark to read is lifted until it reads. color2 is SkyUI's dark colour,
// the far end of the bar; the same as color, or not set, it is a shade of color.
export function colorsOf(color, color2) {
  if (!Number.isInteger(color) || color < 0 || color > 0xffffff || color === 0xffffff) return null;
  const base = lifted(channels(color));
  const dark = Number.isInteger(color2) && color2 >= 0 && color2 <= 0xffffff && color2 !== color ? lifted(channels(color2), 0.16) : base.map((value) => value * 0.58);
  return { top: css(toward(base, 255, 0.38)), base: css(base), deep: css(dark) };
}

// A number from the plugin as a part of one.
export const partOf = (value) => (typeof value === 'number' && isFinite(value) ? Math.min(1, Math.max(0, value)) : 0);
