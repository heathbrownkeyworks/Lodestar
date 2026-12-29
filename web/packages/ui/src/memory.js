// Where each list was left, so that it is found as it was when the player comes back to it: the selected row
// and how far the list was scrolled, for each menu, side and tab. Backed by localStorage keyed to the current
// game launch's session token (sent on the 'theme' channel) so state survives Magelight view hibernation
// without carrying over to the next game launch.
//
// A place is { id, at, top }: what the selected row is (List.svelte's same(item)), where it stood, and the
// list's scroll in pixels. A row that is gone is found by where it stood.

const SESSION_KEY = 'lodestar:session';
const STORE_PREFIX = 'lodestar:mem:';

const kept = new Map();
let activeSession = null;

function storage() {
  try {
    return typeof localStorage !== 'undefined' ? localStorage : null;
  } catch {
    return null;
  }
}

export function syncSession(session) {
  if (!session || session === activeSession) return;
  activeSession = String(session);
  const store = storage();
  if (!store) return;
  try {
    if (store.getItem(SESSION_KEY) !== activeSession) {
      for (let i = store.length - 1; i >= 0; i -= 1) {
        const key = store.key(i);
        if (key && key.startsWith(STORE_PREFIX)) store.removeItem(key);
      }
      store.setItem(SESSION_KEY, activeSession);
    }
  } catch {
    // Storage unavailable: in-memory map still works for the view's lifetime.
  }
}

export function remember(where, place) {
  if (!where) return;
  kept.set(where, place);
  if (!activeSession) return;
  const store = storage();
  if (!store) return;
  try {
    store.setItem(STORE_PREFIX + where, JSON.stringify(place));
  } catch {
    // Ignore quota / storage errors.
  }
}

export function recall(where) {
  if (!where) return undefined;
  if (kept.has(where)) return kept.get(where);
  if (!activeSession) return undefined;
  const store = storage();
  if (!store) return undefined;
  try {
    const raw = store.getItem(STORE_PREFIX + where);
    if (!raw) return undefined;
    const parsed = JSON.parse(raw);
    kept.set(where, parsed);
    return parsed;
  } catch {
    return undefined;
  }
}

// The place of a remembered row in a list: by what it is, or where it stood, or -1 when nothing is
// remembered or the list is empty.
export function placeOf(where, items, same) {
  const place = recall(where);
  if (!place || !items?.length) return -1;
  const found = place.id === undefined ? -1 : items.findIndex((item) => same(item) === place.id);
  const at = Number.isFinite(place.at) ? place.at : 0;
  return found >= 0 ? found : Math.min(Math.max(0, at), items.length - 1);
}
