// The sculpt mode's own line drawings, on a 24 grid like Lodestar's icons (ui/src/icons.js): a string is a
// line, { d, fill: true } a filled shape. Glyph.svelte draws them.

// skee's brushes, by type (docs/contracts/racemenu.md, `sculpt`), in the order the tools column shows them:
// what changes the shape first, then the mask that holds parts of it still.
export const BRUSHES = {
  2: {
    name: 'Inflate',
    note: 'Swells the surface outward under the brush.',
    glyph: ['M3 18H21', 'M4 18C7.5 18 8 9 12 9S16.5 18 20 18', 'M12 6.5V2.5', 'M10 4.5L12 2.5L14 4.5'],
  },
  3: {
    name: 'Deflate',
    note: 'Presses the surface in under the brush.',
    glyph: ['M3 8H5', 'M19 8H21', 'M5 8C8 8 8.5 17 12 17S16 8 19 8', 'M12 2.5V10', 'M10 8L12 10L14 8'],
  },
  5: {
    name: 'Smooth',
    note: 'Evens out bumps and creases.',
    glyph: ['M3 7.5C4.5 5 6 5 7.5 7.5S10.5 10 12 7.5S15 5 16.5 7.5S19.5 10 21 7.5', 'M3 17.5H21', 'M12 11V14.5', 'M10.5 13L12 14.5L13.5 13'],
  },
  4: {
    name: 'Move',
    note: 'Drags the surface along with the pointer.',
    glyph: ['M12 3V21', 'M3 12H21', 'M9.5 5.5L12 3L14.5 5.5', 'M9.5 18.5L12 21L14.5 18.5', 'M5.5 9.5L3 12L5.5 14.5', 'M18.5 9.5L21 12L18.5 14.5'],
  },
  0: {
    name: 'Mask',
    note: 'Paints a mask: masked vertices hold still under every brush.',
    glyph: ['M20 12A8 8 0 1 0 4 12A8 8 0 1 0 20 12Z', { d: 'M12 4A8 8 0 0 0 12 20Z', fill: true }, 'M12 4V20'],
  },
  1: {
    name: 'Unmask',
    note: 'Takes the mask off what it passes over.',
    glyph: ['M14 4.5L19.5 10L11 18.5H6.5L4 16Z', 'M8.5 10L14 15.5', 'M11 18.5H20.5'],
  },
};

export const ORDER = [2, 3, 5, 4, 0, 1];

export const brushName = (type) => BRUSHES[type]?.name ?? `Brush ${type}`;

// A count with a comma between its thousands (Intl is not in the game's browser).
export const count = (n = 0) => String(Math.round(n)).replace(/\B(?=(\d{3})+(?!\d))/g, ',');

// The three properties of a brush, as the grooves name them.
export const PROPERTIES = [
  { id: 'radius', label: 'Radius' },
  { id: 'strength', label: 'Strength' },
  { id: 'falloff', label: 'Falloff' },
];

export const MARKS = {
  eye: ['M2.5 12C5.5 7.5 8.5 6 12 6C15.5 6 18.5 7.5 21.5 12C18.5 16.5 15.5 18 12 18C8.5 18 5.5 16.5 2.5 12Z', 'M14.5 12A2.5 2.5 0 1 0 9.5 12A2.5 2.5 0 1 0 14.5 12Z'],
  hidden: ['M2.5 12C5.5 7.5 8.5 6 12 6C15.5 6 18.5 7.5 21.5 12C18.5 16.5 15.5 18 12 18C8.5 18 5.5 16.5 2.5 12Z', 'M4.5 19.5L19.5 4.5'],
  wire: ['M12 4L20.5 19H3.5Z', 'M7.75 11.5H16.25', 'M12 19L7.75 11.5', 'M12 19L16.25 11.5'],
  locked: ['M6 11H18V20H6Z', 'M8.5 11V8A3.5 3.5 0 0 1 15.5 8V11', 'M12 14.5V17'],
  open: ['M6 11H18V20H6Z', 'M8.5 11V8A3.5 3.5 0 0 1 15.3 6.8', 'M12 14.5V17'],
  mirror: ['M12 3V21', 'M9 7L4 12L9 17Z', 'M15 7L20 12L15 17Z'],
  clear: ['M4 7H20', 'M9.5 7V4.5H14.5V7', 'M6.5 7L7.5 20H16.5L17.5 7', 'M10 10.5V16.5M14 10.5V16.5'],
  export: ['M12 14.5V3.5', 'M7.5 8L12 3.5L16.5 8', 'M5 14V20H19V14'],
  import: ['M12 3.5V14.5', 'M7.5 10L12 14.5L16.5 10', 'M5 14V20H19V14'],
  undo: ['M9 5L4.5 9.5L9 14', 'M4.5 9.5H14.5A5 5 0 0 1 14.5 19.5H9'],
  redo: ['M15 5L19.5 9.5L15 14', 'M19.5 9.5H9.5A5 5 0 0 0 9.5 19.5H15'],
  start: ['M5 4V20', 'M19 5L9 12L19 19Z'],
  mouse: ['M12 3A6 6 0 0 1 18 9V15A6 6 0 0 1 6 15V9A6 6 0 0 1 12 3Z', 'M12 3V9', 'M6 9H18'],
  warning: ['M12 4L21 19.5H3Z', 'M12 10V14.5', { d: 'M13 17A1 1 0 1 0 11 17A1 1 0 1 0 13 17Z', fill: true }],
  file: ['M6 3H14L19 8V21H6Z', 'M14 3V8H19'],
};
