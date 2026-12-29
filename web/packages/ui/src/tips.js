// The tooltips of every Lodestar page: what an element's title says, on Lodestar's plate (.ls-tip in
// shared/tokens.css), under the pointer once it has rested on the element a moment.
//   In the game    Magelight finds the title under the pointer, waits, and tells the page with its
//                  'magelight:tooltip' event. The event is cancelled here, so Magelight's own plain box never
//                  shows, and Lodestar's plate is drawn in its place.
//   In a browser   (the harness) the page finds the title itself, and takes it off the element while the
//                  pointer is on it, so the browser's own tooltip never shows. It goes back when the pointer
//                  leaves.
// Either way a click, a key or the wheel puts the tip away until the pointer comes onto another title.
// A custom element's title (the kit's <ls-*>) may be one of its props, so it is never taken off one.

const kWait = 400; // ms the pointer rests before the tip shows, as Magelight waits
const kCursor = 24; // the cursor's height in px: the tip sits below it

let tip = null; // the plate, made the first time it shows
let anchor = null; // the element whose title the tip is about
let text = ''; // what it says
let taken = false; // the browser path took the anchor's title off it
let muted = false; // a click, a key or the wheel put the tip away: it stays away until another title
let timer = 0;
let x = 0;
let y = 0;

function plate() {
  if (tip) return tip;
  tip = document.createElement('div');
  tip.className = 'ls-tip';
  tip.setAttribute('role', 'tooltip');
  tip.hidden = true;
  document.body.appendChild(tip);
  return tip;
}

function hide() {
  clearTimeout(timer);
  timer = 0;
  if (tip) tip.hidden = true;
}

// Below the pointer, inside the window: above it where there is no room below.
function show() {
  timer = 0;
  if (!text || muted) return;
  const t = plate();
  t.textContent = text;
  t.hidden = false;
  // Started again, so the plate arrives each time it shows.
  t.style.animation = 'none';
  void t.offsetWidth;
  t.style.animation = '';
  const { width, height } = t.getBoundingClientRect();
  const w = window.innerWidth;
  const h = window.innerHeight;
  let left = x + 2;
  let top = y + kCursor + 4;
  if (left + width > w - 4) left = Math.max(4, w - 4 - width);
  if (top + height > h - 4) top = Math.max(4, y - 4 - height);
  t.style.left = `${Math.round(left)}px`;
  t.style.top = `${Math.round(top)}px`;
}

// The element with the title the pointer is on: the nearest one round what it is over.
const titled = (el) => (el instanceof Element ? el.closest('[title]') : null);
const custom = (el) => el.tagName.includes('-');

// The browser path: the title goes back on the element the pointer has left, unless the page has put one there
// since.
function release() {
  if (anchor && taken && !anchor.hasAttribute('title')) anchor.setAttribute('title', text);
  anchor = null;
  text = '';
  taken = false;
}

export function hideTips() {
  hide();
  release();
}

export function installTips() {
  if (typeof window === 'undefined' || window.__lsTips) return;
  window.__lsTips = true;
  const game = /Ultralight\//.test(navigator.userAgent);

  document.addEventListener('mousemove', (event) => {
    x = event.clientX;
    y = event.clientY;
  }, true);

  const quiet = () => {
    hide();
    muted = true;
  };
  document.addEventListener('mousedown', quiet, true);
  document.addEventListener('keydown', quiet, true);
  document.addEventListener('wheel', quiet, true);
  document.addEventListener('scroll', hide, true);
  document.documentElement.addEventListener('mouseleave', () => {
    hide();
    if (game) anchor = null;
    else release();
  });

  if (game) {
    window.addEventListener('magelight:tooltip', (event) => {
      event.preventDefault();
      anchor = titled(event.detail?.target);
      text = event.detail?.text ?? '';
      muted = false;
      show();
    });
    // Magelight says when a tip should show, not when it should go: it goes when the pointer leaves its element.
    document.addEventListener('mouseover', (event) => {
      if (anchor && titled(event.target) !== anchor) {
        anchor = null;
        hide();
      }
    }, true);
    return;
  }

  document.addEventListener('mouseover', (event) => {
    // The anchor has no title while the pointer is on it, so what is inside it finds the next one out: the
    // anchor is still the nearest, unless what the pointer is over has a title of its own inside it.
    let el = titled(event.target);
    if (anchor && anchor.contains(event.target) && (!el || !anchor.contains(el))) el = anchor;
    if (el === anchor) return;
    hide();
    release();
    muted = false;
    if (!el || custom(el)) return;
    anchor = el;
    text = el.getAttribute('title') ?? '';
    el.removeAttribute('title');
    taken = true;
    timer = setTimeout(show, kWait);
  }, true);
}
