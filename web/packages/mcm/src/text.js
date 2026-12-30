// What the mods' text becomes on the page.

// A text without the markup a mod put in it.
export const plain = (text) => decode(String(text ?? '').replace(/<br\s*\/?>/gi, ' ').replace(/<[^>]*>/g, '')).trim();

// The first letter or digit of a name, for its seal.
export const letterOf = (name) => (/[A-Za-z0-9À-ÖØ-öø-ÿ]/.exec(plain(name))?.[0] ?? '?').toUpperCase();

const named = { amp: '&', lt: '<', gt: '>', quot: '"', apos: "'", nbsp: ' ' };
function decode(text) {
  return text.replace(/&(#x[0-9a-f]+|#\d+|[a-z]+);/gi, (all, name) => {
    if (name[0] !== '#') return named[name.toLowerCase()] ?? all;
    const code = /^#x/i.test(name) ? parseInt(name.slice(2), 16) : parseInt(name.slice(1), 10);
    return code > 0 && code <= 0x10ffff ? String.fromCodePoint(code) : all;
  });
}

// An option's text as Flash's text field drew it, which the mods wrote for: [{ text, color, bold, italic }]
// (@lodestar/ui/markup, shared with the notifications).
export { runs } from '@lodestar/ui/markup';

// A text with a place to break after each of the separators mods put between the parts of a legend written with no
// spaces (] ) / . : | ,), and before each [ and (: "Curr.father]SpermCount[Concept.%]Ttl.Births" breaks between its
// parts rather than inside a word. The places are zero-width spaces, which show as nothing.
export const breaksIn = (text) => String(text ?? '').replace(/([\])/.:|,])(?=\S)/g, '$1​').replace(/(\S)([[(])/g, '$1​$2');

// A slider's value through its format string, as SkyUI's panel shows it: "{0}" has no decimals, "{1}" one,
// and words around it stay ("{0} %", "{1} sec"). A format with no braces is shown with the value after it.
export function formatValue(format, value) {
  const number = Number(value) || 0;
  const text = String(format || '{0}');
  if (!/\{\d\}/.test(text)) return `${text} ${Math.round(number)}`.trim();
  return text.replace(/\{(\d)\}/g, (_, places) => {
    const n = Number(places);
    const fixed = (Math.round(number * 10 ** n) / 10 ** n).toFixed(n);
    return fixed === '-0' ? '0' : fixed;
  });
}

// A colour as #RRGGBB (masked to 24-bit RGB so negative signed ARGB values do not collapse to #000000).
export const hex = (color) => `#${(((Number(color) || 0) & 0xffffff) >>> 0).toString(16).padStart(6, '0')}`;

// The pad's buttons by the names the plugin gives them (Page.cpp), as KeyCap shows them.
const padNames = { DpadUp: 'dpad', DpadDown: 'dpad', DpadLeft: 'dpad', DpadRight: 'dpad', LeftStick: 'stick', RightStick: 'stick', Start: 'Start', Back: 'Back', LB: 'LB', RB: 'RB', LT: 'LT', RT: 'RT', A: 'A', B: 'B', X: 'X', Y: 'Y' };

// A key map option's key, for its KeyCap: { label, pad }, or null when no key is set.
export function keyOf(name) {
  if (!name) return null;
  if (name in padNames) return { label: padNames[name], pad: true };
  const mouse = /^Mouse(\d)$/.exec(name);
  if (mouse) return { label: `Mouse ${mouse[1]}`, pad: false };
  const label = name
    .replace(/^(Key|Digit)/, '')
    .replace(/^Arrow/, '')
    .replace(/^Numpad/, 'Num ')
    .replace(/Left$|Right$/, (side) => (/^(Shift|Control|Alt)/.test(name) ? ` ${side[0]}` : side))
    .replace(/^Control/, 'Ctrl')
    .replace(/^Backquote$/, '`')
    .replace(/^WheelUp$/, 'Wheel Up')
    .replace(/^WheelDown$/, 'Wheel Down')
    .replace(/^IntlBackslash$/, 'OEM 102')
    .replace(/^IntlRo$/, 'Ro')
    .replace(/^IntlYen$/, 'Yen')
    .replace(/^PrintScreen$/, 'PrtSc')
    .replace(/^ContextMenu$/, 'Menu')
    .replace(/^MetaLeft$/, 'Win L')
    .replace(/^MetaRight$/, 'Win R');
  return { label, pad: false };
}
