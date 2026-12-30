// What every Lodestar page shares: the handshake with Core, and the menu shell's page side.
import { bridge } from './bridge.js';
import { filterBack, hostFilters, resetFilters } from './filter.svelte.js';
import { installTips, hideTips } from './tips.js';
import { takeShifts } from './shift.svelte.js';
import { syncSession } from './memory.js';

function parseJson(raw) {
  try {
    return JSON.parse(raw);
  } catch {
    return null;
  }
}

export { bridge };
export { Filter, marks, filterKey, filterKeyLabel, resetFilters, isFilterTyping, typingFilter } from './filter.svelte.js';
export { remember, recall, placeOf } from './memory.js';
export { sendLayout } from './layout.js';
export { shiftOf } from './shift.svelte.js';

// Call once the page can draw. Core answers on 'theme' with the theme, which is put on <html> for
// shared/tokens.css to pick up, and the UI scale (--ls-scale: what is in the menus' frames, not the frames),
// and the page's surface answers on 'settings' with the page's settings. Both are sent again whenever they
// change. With the theme come the HUD parts the player has moved (shiftOf). Every title on the page is drawn
// as Lodestar's tooltip from then on (tips.js).
//
// A channel name goes one way only: a name the page sends on never delivers what the plugin sends on it.
export function connectCore({ onSettings } = {}) {
  installTips();
  bridge.onRaw('theme', (raw) => {
    const parsed = parseJson(raw);
    if (!parsed || typeof parsed !== 'object') return;
    const { theme, scale, shift, session } = parsed;
    if (session) syncSession(session);
    if (theme) document.documentElement.dataset.theme = theme;
    takeShifts(shift);
    if (typeof scale === 'number' && scale > 0) document.documentElement.style.setProperty('--ls-scale', String(scale));
  });
  if (onSettings)
    bridge.onRaw('settings', (raw) => {
      const parsed = parseJson(raw);
      if (parsed !== null) onSettings(parsed);
    });
  bridge.send('core', 'ready');
}

// The keys the host types for the pad (d-pad and left stick, A, B), which no rebinding changes. Escape, which
// is also the pad's B, ends the menu in the host and never reaches the page, unless the page holds it
// (holdEscape): then it is 'back'.
const padKeys = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', Enter: 'accept', NumpadEnter: 'accept', Escape: 'back' };

// The game's default menu keys, for a page opened in a browser, where no plugin sends the player's own. The kit's
// hints (web/packages/kit) print these when their page gives no keys.
export const defaultKeys = {
  up: ['KeyW'],
  down: ['KeyS'],
  left: ['KeyA'],
  right: ['KeyD'],
  accept: ['KeyE'],
  cancel: ['Tab'],
};

// A menu page's side of the menu shell (src/core/MenuShell.h). Call once the page can draw.
//   onShow(state, keys)     the page has come up: draw from state, which is all the page is ever told. keys
//                           are the keyboard keys bound to each action, for the hints: { up: ['KeyW'], ... }
//   onAction(action, event) the player pressed a key bound to 'up', 'down', 'left', 'right', 'accept' or
//                           'cancel', on the keyboard or the pad, or 'back' (Escape or the pad's B, only while
//                           the page holds Escape). event.repeat tells a held key. A page whose view gets the
//                           pad as actions (MenuShell::Pad::kActions) also gets the buttons no key stands
//                           for: 'secondary' (X), 'tertiary' (Y), 'previousTab' and 'nextTab' (the shoulders),
//                           'pageUp' and 'pageDown' (the triggers).
//                           While the player types in a field of the page its keys are the field's: only
//                           Enter and Escape still come here. While a list's filter is typed in, its letters,
//                           digits, Space, Backspace and Enter never come here (filter.svelte.js); and while
//                           a filter is on, 'back' clears it and comes here only once it is clear.
//   onUpdate(message)       the page's surface sent something more while the page is up, in answer to what the
//                           page asked it for.
// Returns { send(text), close(), holdEscape(on) }: a message for the page's surface, "the player is done
// here", and whether Escape and the pad's B come to the page as 'back' instead of ending the menu.
export function connectMenu({ onShow, onHide, onAction, onUpdate } = {}) {
  let actions = actionsOf(defaultKeys);
  // Escape is held while the page holds it or a list's filter is on (filter.svelte.js), and let go when
  // neither does.
  const holders = new Set();
  const hold = (who, on) => {
    const was = holders.size > 0;
    if (on) holders.add(who);
    else holders.delete(who);
    if (was !== holders.size > 0) bridge.send('__escapecapture', holders.size > 0 ? '1' : '0');
  };
  const holdEscape = (on) => hold('page', on);
  hostFilters((on) => hold('filter', on));
  // Escape or the pad's B clears a filter that is on before the page hears of it.
  const act = (action, event) => (action === 'back' && filterBack()) || onAction?.(action, event);

  // The bridge hands over at once what came before the page listened. The page's handlers use what this
  // call returns, so those wait until it has returned.
  let returned = false;
  const early = [];
  const heard = (handle) => (raw) => (returned ? handle(raw) : early.push(() => handle(raw)));
  queueMicrotask(() => {
    returned = true;
    early.splice(0).forEach((run) => run());
  });

  let paintRaf1 = 0;
  let paintRaf2 = 0;
  const cancelPaint = () => {
    if (paintRaf1) cancelAnimationFrame(paintRaf1);
    if (paintRaf2) cancelAnimationFrame(paintRaf2);
    paintRaf1 = 0;
    paintRaf2 = 0;
  };

  bridge.onRaw(
    'show',
    heard((raw) => {
      const parsed = parseJson(raw);
      if (!parsed || typeof parsed !== 'object') return;
      const { open, keys, state } = parsed;
      const bound = { ...defaultKeys, ...keys };
      actions = actionsOf(bound);
      // Every show starts with Escape the host's, whatever the page held when it was last taken down, and
      // with every list's filter clear.
      cancelPaint();
      holders.clear();
      bridge.send('__escapecapture', '0');
      resetFilters(bound);
      delete document.documentElement.dataset.lsDown;
      onShow?.(state ?? {}, bound);
      // Two frames on, the first frame with the new state is on screen.
      paintRaf1 = requestAnimationFrame(() => {
        paintRaf1 = 0;
        paintRaf2 = requestAnimationFrame(() => {
          paintRaf2 = 0;
          bridge.send('menu', `painted|${open}`);
        });
      });
    }),
  );

  // The menu closed. The host paints the page while it is hidden, so it draws nothing until its next show:
  // no frame of this menu is seen when the next one opens, and every animation starts anew then
  // (shared/tokens.css).
  bridge.onRaw(
    'hide',
    heard(() => {
      cancelPaint();
      holders.clear();
      bridge.send('__escapecapture', '0');
      resetFilters();
      hideTips();
      document.documentElement.dataset.lsDown = '';
      onHide?.();
    }),
  );

  if (onUpdate)
    bridge.onRaw(
      'update',
      heard((raw) => {
        const parsed = parseJson(raw);
        if (parsed !== null) onUpdate(parsed);
      }),
    );

  window.addEventListener('keydown', (event) => {
    const typing = event.target instanceof HTMLInputElement || event.target instanceof HTMLTextAreaElement;
    if (typing && event.code !== 'Enter' && event.code !== 'NumpadEnter' && event.code !== 'Escape') return;
    const action = actions[event.code];
    if (!action) return;
    event.preventDefault();
    act(action, event);
  });

  // The pad as actions. Nothing comes here for a view that gets the pad as keys: the host types those.
  // The triggers come with no action of their own: 'pageUp' (the left) and 'pageDown' (the right), once for
  // each pull. Their event reads as the PageUp or PageDown key's, for pageRows.
  bridge.onPad((input) => {
    const code = { leftTrigger: 'PageUp', rightTrigger: 'PageDown' }[input.control];
    if (code) {
      if (input.phase !== 'press') return false;
      act(code === 'PageUp' ? 'pageUp' : 'pageDown', { code, repeat: false });
      return true;
    }
    if (input.action === 'none' || (input.phase !== 'press' && input.phase !== 'repeat')) return false;
    act(input.action === 'cancel' ? 'back' : input.action, { repeat: input.phase === 'repeat' });
    return true;
  });

  connectCore();
  return {
    send: (text) => bridge.send('menu', text),
    close: () => bridge.send('menu', 'close'),
    holdEscape,
  };
}

// A list longer than its window, which the page scrolls itself (overflow: hidden, one child for each row):
// the host draws no scroll bar, so the page keeps the selected row in view, takes the wheel and draws its own
// bar.

// Scrolls the list just far enough to have its row `at` inside its window.
export function showRow(list, at) {
  const row = list?.children[at];
  if (!row) return;
  const here = row.getBoundingClientRect();
  const frame = list.getBoundingClientRect();
  if (here.top < frame.top) list.scrollTop -= frame.top - here.top;
  else if (here.bottom > frame.bottom) list.scrollTop += here.bottom - frame.bottom;
}

// Where the list's window is, for a bar beside it: { top, size } as parts of the whole list, or null when
// all of the list shows. A list whose rows are not whole pixels tall can measure a pixel longer than it is.
export function listWindow(list) {
  if (!list || list.scrollHeight <= list.clientHeight + 1) return null;
  return { top: list.scrollTop / list.scrollHeight, size: list.clientHeight / list.scrollHeight };
}

// The wheel turned over the list: its window moves three rows. Returns the row that came under the pointer,
// or -1.
export function wheelList(list, event) {
  const row = list?.children[0];
  if (!row || !row.offsetHeight) return -1;
  list.scrollTop += Math.sign(event.deltaY) * row.offsetHeight * 3;
  const under = document.elementFromPoint(event.clientX, event.clientY);
  return Array.prototype.findIndex.call(list.children, (child) => child.contains(under));
}

// PageUp and PageDown over the list: how many rows this key event moves the selection, a window of them less
// one (negative for up), or 0 for any other key.
export function pageRows(list, event) {
  const by = event.code === 'PageDown' ? 1 : event.code === 'PageUp' ? -1 : 0;
  const row = list?.children[0];
  if (!by || !row || !row.offsetHeight) return 0;
  return by * Math.max(1, Math.floor(list.clientHeight / row.offsetHeight) - 1);
}

// Has the pointer of this mouse event moved? A row the list brings under a resting pointer as it scrolls
// gets a mouse event too, for where the pointer already was: a page that selects the row under the pointer
// would have the selection pulled back to it.
let pointer = { x: -1, y: -1 };
export function pointerMoved(event) {
  if (event.clientX === pointer.x && event.clientY === pointer.y) return false;
  pointer = { x: event.clientX, y: event.clientY };
  return true;
}

// What to print on a key hint for a key: 'KeyW' is W, 'Digit1' is 1, 'ArrowUp' is Up. Other names read well
// as they are (Tab, Enter, Space).
export function keyLabel(code = '') {
  return code
    .replace(/^(Key|Digit|Arrow)/, '')
    .replace(/^Shift(Left|Right)$/, 'Shift')
    .replace(/^Control(Left|Right)$/, 'Ctrl')
    .replace(/^Alt(Left|Right)$/, 'Alt');
}

// The label of the pad control the host has on 'accept', 'cancel', 'secondary' or 'tertiary', in the player's
// glyph family (A, Cross).
export function padLabel(action) {
  const plain = { accept: 'A', cancel: 'B', secondary: 'X', tertiary: 'Y' };
  return bridge.padPrompt(action) || plain[action] || '';
}

// A whole number with its thousands apart, or a weight to two places. No Intl: the host has none.
export function figure(value) {
  if (typeof value !== 'number' || !isFinite(value)) return '';
  const [whole, part] = String(Math.round(value * 100) / 100).split('.');
  const grouped = whole.replace(/\B(?=(\d{3})+(?!\d))/g, ',');
  return part ? `${grouped}.${part}` : grouped;
}

// { up: ['KeyW'] } to { KeyW: 'up' }, over the pad's fixed keys.
function actionsOf(keys) {
  const actions = { ...padKeys };
  for (const [action, codes] of Object.entries(keys ?? {})) {
    for (const code of codes) actions[code] = action;
  }
  return actions;
}
