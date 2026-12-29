// Colours as the film keeps them ('#AARRGGBB', alpha first) and as the picker works them (hue, saturation,
// brightness, each 0 to 1, and alpha 0 to 1).

const hex2 = (n) => Math.round(Math.min(255, Math.max(0, n))).toString(16).padStart(2, '0').toUpperCase();

// '#AARRGGBB' or '#RRGGBB' to { r, g, b, a } with r, g, b 0 to 255 and a 0 to 1. Anything else is black.
export function parse(text) {
  const m = /^#?([0-9a-f]{6}|[0-9a-f]{8})$/i.exec(String(text ?? '').trim());
  if (!m) return { r: 0, g: 0, b: 0, a: 1 };
  const v = m[1];
  const at = v.length === 8 ? 2 : 0;
  return {
    a: v.length === 8 ? parseInt(v.slice(0, 2), 16) / 255 : 1,
    r: parseInt(v.slice(at, at + 2), 16),
    g: parseInt(v.slice(at + 2, at + 4), 16),
    b: parseInt(v.slice(at + 4, at + 6), 16),
  };
}

export const argb = ({ r, g, b, a = 1 }) => `#${hex2(a * 255)}${hex2(r)}${hex2(g)}${hex2(b)}`;
export const rgbHex = ({ r, g, b }) => `#${hex2(r)}${hex2(g)}${hex2(b)}`;
export const css = ({ r, g, b, a = 1 }) => `rgba(${Math.round(r)}, ${Math.round(g)}, ${Math.round(b)}, ${+a.toFixed(3)})`;

export function toHsv({ r, g, b, a = 1 }) {
  const R = r / 255;
  const G = g / 255;
  const B = b / 255;
  const max = Math.max(R, G, B);
  const min = Math.min(R, G, B);
  const d = max - min;
  let h = 0;
  if (d) {
    if (max === R) h = ((G - B) / d) % 6;
    else if (max === G) h = (B - R) / d + 2;
    else h = (R - G) / d + 4;
    h /= 6;
    if (h < 0) h += 1;
  }
  return { h, s: max ? d / max : 0, v: max, a };
}

export function fromHsv({ h, s, v, a = 1 }) {
  const i = Math.floor(h * 6) % 6;
  const f = h * 6 - Math.floor(h * 6);
  const p = v * (1 - s);
  const q = v * (1 - f * s);
  const t = v * (1 - (1 - f) * s);
  const [R, G, B] = [
    [v, t, p],
    [q, v, p],
    [p, v, t],
    [p, q, v],
    [t, p, v],
    [v, p, q],
  ][i];
  return { r: R * 255, g: G * 255, b: B * 255, a };
}

// '#AARRGGBB', 'AARRGGBB', '#RRGGBB' or 'RRGGBB' to { r, g, b, a }, or null when invalid.
export function parseHexInput(text, fallbackAlpha = 1) {
  const m = /^#?([0-9a-f]{6}|[0-9a-f]{8})$/i.exec(String(text ?? '').trim());
  if (!m) return null;
  const v = m[1];
  const hasAlpha = v.length === 8;
  const at = hasAlpha ? 2 : 0;
  return {
    a: hasAlpha ? parseInt(v.slice(0, 2), 16) / 255 : Math.min(1, Math.max(0, fallbackAlpha)),
    r: parseInt(v.slice(at, at + 2), 16),
    g: parseInt(v.slice(at + 2, at + 4), 16),
    b: parseInt(v.slice(at + 4, at + 6), 16),
  };
}

// The colour of a hue at full strength, for the picker's square.
export const hueCss = (h) => css(fromHsv({ h, s: 1, v: 1 }));
