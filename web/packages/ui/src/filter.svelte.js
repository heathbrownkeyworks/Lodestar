// Typing to narrow a list. A list the player may look for something in has a Filter: the rows whose name holds
// every word typed stay, and the letters that matched are lit in each name (Marked.svelte). Its field is
// Filter.svelte.
//
// How the keys reach it. The letters are the menu's keys as well (W A S D and E are bound to the menu's
// actions, R, F and Q are the item menus' own), so typing does not start with a letter: the player presses
// the filter's key first (Space, or / when Space is bound to one of the menu's actions), or clicks the field.
// From then on every letter, digit and space goes to the field, and Backspace takes the last one off, before
// the menu shell or the page hears them: this module listens in the capture phase and keeps what it takes.
// The arrows, PageUp and PageDown still move the list, and Tab still closes the menu. Enter ends the typing
// and leaves the filter on, so the menu's own keys work on what is left. Escape (and the pad's B) clears the
// filter and ends the typing; a second Escape then does what it did before. While a filter is on, the page
// holds Escape for it (connectMenu in index.js), and lets it go once the filter is clear.
//
// No native text field: the page draws the text from the keys it is sent, so nothing hangs on Ultralight
// giving a field the keys (docs/ultralight-risks.md). A key's letter is its event's key when that is one
// character, and otherwise read from its code (KeyA is a), which is what the game's keyboard surely sends.
//
// A page makes one Filter for each list, as the component starts:
//   new Filter({ armed, onchange })
//     armed()      true while the keys are this list's: its menu is up, no question stands over it, its tab
//                  is the one up. Only an armed filter takes keys.
//     onchange()   the text changed: the page puts its selection on a sensible row of the narrowed list
// and filters its rows with filter.test(name). Every filter is cleared when its menu comes up (show).

const filters = new Set();
let bound = $state(new Set()); // the keys bound to the menu's actions, which the filter's key must not be
let holdEscape = () => {};
let listening = false;

// The words of a text, for comparing: as written, but in lower case.
const fold = (text) => String(text ?? '').toLowerCase();

// The parts of a text that a filter's words match, as [from, to] in order: [] for no words, null when a word
// is not in the text. Each word is matched where it first stands.
export function marks(text, words) {
  const each = fold(words).split(/\s+/).filter(Boolean);
  if (!each.length) return [];
  const hay = fold(text);
  const found = [];
  for (const word of each) {
    const at = hay.indexOf(word);
    if (at < 0) return null;
    found.push([at, at + word.length]);
  }
  found.sort((a, b) => a[0] - b[0]);
  const merged = [found[0]];
  for (const part of found.slice(1)) {
    const last = merged[merged.length - 1];
    if (part[0] <= last[1]) last[1] = Math.max(last[1], part[1]);
    else merged.push(part);
  }
  return merged;
}

// The key that starts typing: Space, unless the player has bound it to one of the menu's actions.
export function filterKey() {
  return bound.has('Space') ? 'Slash' : 'Space';
}

// As printed on a key cap.
export const filterKeyLabel = () => (filterKey() === 'Space' ? 'Space' : '/');

// The longest text a filter takes.
const MOST = 40;

export class Filter {
  text = $state('');
  typing = $state(false);
  #armed;
  #onchange;
  #remember;

  constructor({ armed = () => true, onchange, remember = false, text = '' } = {}) {
    this.#armed = armed;
    this.#onchange = onchange;
    this.#remember = !!remember;
    this.text = String(text ?? '').slice(0, MOST);
    filters.add(this);
    listen();
    // Made as its component starts: keep holdEscape in sync when armed/active changes, and clean up on unmount.
    $effect(() => {
      void this.armed;
      void this.active;
      sync();
    });
    $effect(() => () => {
      filters.delete(this);
      sync();
    });
  }

  // Typed, or being typed: the list is narrowed, or about to be.
  get active() {
    return this.typing || this.text.trim() !== '';
  }

  get armed() {
    return !!this.#armed();
  }

  // The name stays in the list.
  test(name) {
    return !this.text.trim() || marks(name, this.text) !== null;
  }

  start() {
    if (this.typing || !this.armed) return;
    this.typing = true;
    sync();
  }

  stop() {
    if (!this.typing) return;
    this.typing = false;
    sync();
  }

  set(text) {
    text = text.slice(0, MOST);
    if (text === this.text) return;
    this.text = text;
    this.#onchange?.();
    sync();
  }

  // True when there was something to clear.
  clear() {
    const was = this.active;
    this.typing = false;
    this.set('');
    sync();
    return was;
  }

  // Restore saved text without invoking onchange (switching tabs or reloading saved state).
  load(text) {
    this.typing = false;
    this.text = String(text ?? '').slice(0, MOST);
    sync();
  }

  // The menu came up anew: nothing typed, and nothing said to the page, which is drawing from nothing.
  // Filters opted into `remember` keep their text until explicitly cleared.
  reset() {
    this.typing = false;
    if (!this.#remember) this.text = '';
  }

  // The hints while the player types, for the bar at the foot.
  hints() {
    return [
      { keys: ['Enter'], pad: [], label: 'Done', onpick: () => this.stop() },
      { action: 'back', keys: ['Esc'], label: 'Clear', onpick: () => this.clear() },
    ];
  }

  // The hint while a filter is on and the player has stopped typing.
  clearHint() {
    return { action: 'back', keys: ['Esc'], label: 'Clear filter', onpick: () => this.clear() };
  }
}

// The filter the keys are with now, if any.
const armedOne = () => [...filters].find((filter) => filter.armed);

// The armed filter that is currently being typed into, if any.
export const typingFilter = () => {
  const filter = armedOne();
  return filter?.typing ? filter : null;
};

export const isFilterTyping = () => !!typingFilter();

// Escape is held while the filter the keys are with is on.
function sync() {
  holdEscape(!!armedOne()?.active);
}

// The menu shell's side (connectMenu): how to hold Escape, and the keys bound to the menu's actions.
export function hostFilters(hold) {
  holdEscape = hold;
}

// The menu came up or hid: every filter starts clear (remembered filters keep their text).
export function resetFilters(keys) {
  if (keys) bound = new Set(Object.values(keys).flat());
  for (const filter of filters) filter.reset();
  sync();
}

// Escape or the pad's B: true when it cleared a filter, and is used.
export function filterBack() {
  const filter = armedOne();
  return !!filter?.active && filter.clear();
}

// The letter a key types, or ''.
const named = { Space: ' ', Minus: '-', Quote: "'", Comma: ',', Period: '.' };
function letterOf(event) {
  if (event.ctrlKey || event.altKey || event.metaKey) return '';
  if (typeof event.key === 'string' && event.key.length === 1) return event.key;
  const code = event.code ?? '';
  if (/^Key[A-Z]$/.test(code)) return code.slice(3).toLowerCase();
  if (/^(Digit|Numpad)\d$/.test(code)) return code.slice(-1);
  return named[code] ?? '';
}

function onKey(event) {
  // A field of the page's own (a name being given) has its keys.
  if (event.target instanceof HTMLInputElement || event.target instanceof HTMLTextAreaElement) return;
  const filter = armedOne();
  if (!filter) return;
  const take = () => {
    event.preventDefault();
    event.stopImmediatePropagation();
  };
  if (!filter.typing) {
    if (event.code === filterKey() && !event.repeat && !event.ctrlKey && !event.altKey && !event.metaKey) {
      take();
      filter.start();
    }
    return;
  }
  if (event.code === 'Enter' || event.code === 'NumpadEnter') {
    take();
    filter.stop();
  } else if (event.code === 'Backspace') {
    take();
    filter.set(filter.text.slice(0, -1));
  } else {
    const letter = letterOf(event);
    if (!letter) return; // the arrows, PageUp, PageDown, Tab, Escape: the menu's
    take();
    // A space to start with is the filter's key again, not a word.
    if (letter !== ' ' || filter.text) filter.set(filter.text + letter);
  }
}

function listen() {
  if (listening) return;
  listening = true;
  window.addEventListener('keydown', onKey, true);
}
