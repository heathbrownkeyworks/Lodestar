// Elements that hold the page's own content (<ls-panel>, <ls-dialog>...). Svelte's custom elements without shadow
// DOM draw into the element itself and have no slots, so what a page writes inside <ls-panel>...</ls-panel> would
// sit beside the panel's plate and not in it. The wrapper takes those children in its script and puts them in a
// box it draws in the component's content area, and el.body is that box, where a page adds content later.
//
// el.body is always the one box that holds the content. Before the component has drawn its box (a microtask after
// the element joins the page, or for as long as a dialog is closed), it is a box off the page; once the component
// draws its own, the content moves there. When the element is taken out of the page and put back later, Svelte
// destroys the component, with the drawn box and the content in it, and makes it again: the content is then still
// in that old box, and moves on into the new one. So nothing is taken twice and nothing is lost.
import { early } from './early.js';

const boxes = new WeakMap();

function boxOf(host) {
  let box = boxes.get(host);
  if (!box) {
    box = document.createElement('div');
    box.className = 'ls-content';
    box.dataset.part = 'content';
    boxes.set(host, box);
  }
  return box;
}

// Svelte adds one empty text node to the end of the element, the place it will draw before, then runs the
// wrapper's script, and draws the rest only after (mount, in svelte/src/internal/client/render.js). So while the
// script runs, every child but that last one is the page's.
function isSvelteAnchor(host, node) {
  return node === host.lastChild && node.nodeType === Node.TEXT_NODE && node.data === '';
}

// Removes and returns the page's children of the element, called in a wrapper's script, before Svelte draws. They
// go to the front of el.body's box, ahead of anything a page added through el.body before the component drew.
export function takeContent(host) {
  const nodes = [...host.childNodes].filter((node) => !isSvelteAnchor(host, node));
  boxOf(host).prepend(...nodes);
  return nodes;
}

// Called whenever the wrapper's drawn box (its bind:this) changes: what el.body held moves into the drawn box, and
// el.body is it from then on. A dialog draws a new box each time it opens; the content follows it.
export function placeContent(host, body) {
  const box = boxOf(host);
  if (!body || body === box) return;
  body.append(...box.childNodes);
  boxes.set(host, body);
}

// The custom element class for a wrapper that holds content: early's (every wrapper's) plus el.body. Every such
// wrapper names it in its options: extend: holder.
export function holder(Element) {
  return class extends early(Element) {
    get body() {
      return boxOf(this);
    }
  };
}
