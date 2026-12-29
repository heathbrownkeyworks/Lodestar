// The room a HUD-layer page's parts take on the screen, for the widgets surface (docs/contracts/widgets.md,
// "layout"): widgets are kept out of it, and the arrange view draws it as outlines.
//
// sendLayout(measure) sends on 'layout' what measure({ wide, scale }) returns: [{ name, x, y, w, h }], each box
// in full units of a 1080-line screen (--uf) from the screen's top left, the room the part takes at its
// largest (six effects, two quests), not what it shows now. wide is the page's width in full units (1080 x
// width / height), scale Lodestar's UI scale (--ls-scale), by which a length in --u is one in --uf.
// It is sent at once, and again whenever the answer changes: the window's size, the scale or the theme
// (both on <html>, from connectCore). The returned function measures again, for a page whose room hangs on
// something else (a setting). Only changes are sent.
//
// The boxes are worked out, not read from what is drawn: a HUD view is hidden while it draws nothing, and a
// hidden page's frames and timers may be held.
import { bridge } from './bridge.js';
import { scale } from './unit.js';

export function sendLayout(measure) {
  let last = null;
  let due = false;

  function send() {
    due = false;
    const wide = (1080 * window.innerWidth) / Math.max(1, window.innerHeight);
    const boxes = (measure({ wide, scale: scale() }) ?? []).map((box) => {
      const x = Math.max(0, Math.floor(box.x));
      const y = Math.max(0, Math.floor(box.y));
      return { name: String(box.name ?? ''), x, y, w: Math.max(0, Math.ceil(box.x + box.w) - x), h: Math.max(0, Math.ceil(box.y + box.h) - y) };
    });
    const text = JSON.stringify(boxes);
    if (text === last) return;
    last = text;
    bridge.send('layout', text);
  }

  // Several changes at once (the theme and the scale come together) are one message.
  function soon() {
    if (due) return;
    due = true;
    queueMicrotask(send);
  }

  window.addEventListener('resize', soon);
  const watch = window.MutationObserver ? new MutationObserver(soon) : null;
  watch?.observe(document.documentElement, { attributes: true, attributeFilter: ['style', 'data-theme'] });
  soon();
  return soon;
}
