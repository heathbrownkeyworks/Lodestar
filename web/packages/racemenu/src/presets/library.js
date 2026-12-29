// What the Presets mode says of a file: when it was saved, in a few words, and the order of the library.
// No Intl and no toLocaleString (docs/ultralight-risks.md): the date is written by hand.

const MONTHS = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];
const DAY = 86400000;

const midnight = (date) => new Date(date.getFullYear(), date.getMonth(), date.getDate()).getTime();

// 'today', 'yesterday', '3 days ago', or '12 Mar 2026'. seconds since 1970; '' when not known.
export function when(seconds, now = new Date()) {
  if (!seconds) return '';
  const date = new Date(seconds * 1000);
  const days = Math.round((midnight(now) - midnight(date)) / DAY);
  if (days === 0) return 'today';
  if (days === 1) return 'yesterday';
  if (days > 1 && days < 7) return `${days} days ago`;
  return `${date.getDate()} ${MONTHS[date.getMonth()]} ${date.getFullYear()}`;
}

// Names in the order a reader expects: case does not count, and 'Look 2' comes before 'Look 10'.
const pieces = (text) => String(text ?? '').toLowerCase().match(/\d+|\D+/g) ?? [];
export function byName(a, b) {
  const x = pieces(a.name);
  const y = pieces(b.name);
  for (let i = 0; i < Math.min(x.length, y.length); i++) {
    if (x[i] === y[i]) continue;
    const numbers = /^\d/.test(x[i]) && /^\d/.test(y[i]);
    if (numbers && Number(x[i]) !== Number(y[i])) return Number(x[i]) - Number(y[i]);
    return x[i] < y[i] ? -1 : 1;
  }
  return x.length - y.length;
}

export const byNewest = (a, b) => (b.modified ?? 0) - (a.modified ?? 0) || byName(a, b);

// What a file name may not hold, on Windows.
export const BAD_LETTERS = /[\\/:*?"<>|]/;

// What the player typed, as the name the file will have (without .jslot), or '' when nothing is left.
export const cleanName = (text) => String(text ?? '').trim().replace(/\.jslot$/i, '').trim();
