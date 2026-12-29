// The page's one theme. With Lodestar installed its theme comes in from the mod's DLL and the page calls
// lodestarTheme(id, { fromLodestar: true, scale }); without it the page applies the mod's own choice. The state
// is shared so a theme dropdown made before or after the call reads the same thing.
import { themes } from './themes.js';

export const theme = $state({ id: 'skyrim', fromLodestar: false });

export function lodestarTheme(id, { fromLodestar = false, scale } = {}) {
  if (!themes.some((known) => known.id === id)) return false;
  document.documentElement.dataset.theme = id;
  theme.id = id;
  theme.fromLodestar = fromLodestar;
  // Only a size the page can be drawn at: 0, a negative, NaN or Infinity would draw nothing or break the layout.
  if (Number.isFinite(scale) && scale > 0) document.documentElement.style.setProperty('--ls-scale', String(scale));
  return true;
}

if (typeof window !== 'undefined') window.lodestarTheme = lodestarTheme;
