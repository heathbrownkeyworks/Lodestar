// A screen unit in pixels, for a page's script: what shared/tokens.css calls --uf and --u. A frame (where a
// menu's panels and bars stand and how large they are) is in full units of a 1080-line screen; what is in it
// (type, icons, rows) is in units at Lodestar's UI scale, --ls-scale, which Core sends with the theme.
//   frameUnit()   pixels to --uf
//   unit()        pixels to --u
//   onUnit(fn)    fn is called whenever either changes: the window's size, or the scale. Returns the undo.

export const frameUnit = () => window.innerHeight / 1080;

export function scale() {
  const value = parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--ls-scale'));
  return value > 0 ? value : 1;
}

export const unit = () => frameUnit() * scale();

// The scale is set on <html>'s style (connectCore), so a change to that attribute may be one.
export function onUnit(fn) {
  window.addEventListener('resize', fn);
  const watch = window.MutationObserver ? new MutationObserver(fn) : null;
  watch?.observe(document.documentElement, { attributes: true, attributeFilter: ['style'] });
  return () => {
    window.removeEventListener('resize', fn);
    watch?.disconnect();
  };
}
