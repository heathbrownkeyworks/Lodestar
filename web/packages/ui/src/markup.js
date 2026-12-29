// The game's markup in a text of its own (an item's effects, a perk's description), read into what a page
// draws: runs of plain text, some of them emphasised. The game writes the numbers of an effect in a font tag of their own
// (<font face='$EverywhereBoldFont' size='20' color='#FFFFFF'>25</font>): a font tag that holds a number and
// nothing else is an emphasised run. <br> is a new line. Every other tag is dropped and what it holds is kept
// as text, so nothing a text says is ever read as markup by the page.

const named = { amp: '&', lt: '<', gt: '>', quot: '"', apos: "'", nbsp: ' ' };

// An entity as the character it stands for. One the page does not know stays as written.
function entity(all, name) {
  if (name[0] !== '#') return named[name.toLowerCase()] ?? all;
  const code = /^#x/i.test(name) ? parseInt(name.slice(2), 16) : parseInt(name.slice(1), 10);
  return code > 0 && code <= 0x10ffff ? String.fromCodePoint(code) : all;
}

const decoded = (text) => text.replace(/&(#x[0-9a-f]+|#\d+|[a-z]+);/gi, entity);

// 25, 1,000, 12.5, 1e21, 20%
const isNumber = (text) => /^[-+]?\d[\d.,]*(e[-+]?\d+)?%?$/i.test(text.trim());

// A text as Flash's text field drew it, which the game and the mods write for: runs of text, each with the
// colour of the font tag around it (#RGB or #RRGGBB, else none), bold or italic. <br> is a new line. Any other
// tag is dropped and what it holds kept, and entities are read, so nothing a text says is ever read as markup
// by the page. Used by the MCM's options and the notifications.
//   [{ text, color, bold, italic }]
export function runs(markup) {
  const text = String(markup ?? '');
  const out = [];
  const colors = [];
  let bold = 0;
  let italic = 0;
  let at = 0;
  const add = (piece) => {
    if (!piece) return;
    const color = colors.findLast((c) => c) ?? '';
    const last = out[out.length - 1];
    const run = { text: decoded(piece), color, bold: bold > 0, italic: italic > 0 };
    if (last && last.color === run.color && last.bold === run.bold && last.italic === run.italic) last.text += run.text;
    else out.push(run);
  };
  for (const match of text.matchAll(/<(\/?)([a-z]+)([^>]*)>/gi)) {
    add(text.slice(at, match.index));
    at = match.index + match[0].length;
    const [, closing, name, attributes] = match;
    const lower = name.toLowerCase();
    if (lower === 'br') add('\n');
    else if (lower === 'font') {
      if (closing) colors.pop();
      else colors.push(/color\s*=\s*['"]?\s*(#[0-9a-f]{6}|#[0-9a-f]{3})/i.exec(attributes)?.[1] ?? '');
    } else if (lower === 'b') bold = closing ? Math.max(0, bold - 1) : bold + 1;
    else if (lower === 'i') italic = closing ? Math.max(0, italic - 1) : italic + 1;
  }
  add(text.slice(at));
  return out;
}

// [{ text, strong }], in order: strong is true for a number the game set apart. Empty when the text says
// nothing. A new line is a '\n' in a run's text.
export function segments(markup) {
  if (typeof markup !== 'string') return [];
  const runs = [];
  const add = (text, strong) => {
    if (!text) return;
    const last = runs[runs.length - 1];
    if (last && last.strong === strong) last.text += text;
    else runs.push({ text, strong });
  };

  let font = null; // what the font tag being read holds so far
  const take = (text) => {
    if (font === null) add(text, false);
    else font += text;
  };
  const closeFont = () => {
    if (font !== null) add(font, isNumber(font));
    font = null;
  };

  let at = 0;
  for (const tag of markup.matchAll(/<(\/?)([a-z][a-z0-9]*)\b[^>]*>/gi)) {
    take(decoded(markup.slice(at, tag.index)));
    at = tag.index + tag[0].length;
    const name = tag[2].toLowerCase();
    if (name === 'br') take('\n');
    else if (name === 'font') {
      closeFont();
      if (!tag[1]) font = '';
    }
  }
  take(decoded(markup.slice(at)));
  closeFont();
  return runs.some((run) => run.text.trim()) ? runs : [];
}
