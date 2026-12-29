// Lodestar's icons: drawn for it, on a 24 grid, as thin lines of one weight (Icon.svelte strokes them).
// An icon is a list of paths. A string is a line; { d, fill: true } is a filled shape, for a dot or a mark.
// { d, alt: true } (with fill or without) is the icon's second form, drawn by a theme in place of the rest (Icon.svelte).
const ring = (cx, cy, r) => `M${cx + r} ${cy}A${r} ${r} 0 1 0 ${cx - r} ${cy}A${r} ${r} 0 1 0 ${cx + r} ${cy}Z`;
const dot = (cx, cy, r = 1.2) => ({ d: ring(cx, cy, r), fill: true });

export const icons = {
  // The mark of the mod, and of where a quest points.
  lodestar: ['M12 2L14.3 9.7L22 12L14.3 14.3L12 22L9.7 14.3L2 12L9.7 9.7Z'],
  // Their second forms are studs, for a theme with no diamonds.
  marker: ['M12 3.5L18 12L12 20.5L6 12Z', { d: ring(12, 12, 3.2), alt: true }],
  markerDone: [{ d: 'M12 3.5L18 12L12 20.5L6 12Z', fill: true }, { d: ring(12, 12, 3.6), fill: true, alt: true }],

  // Sections
  journal: ['M5 4H17A2 2 0 0 1 19 6V20H7A2 2 0 0 1 5 18Z', 'M5 18A2 2 0 0 1 7 16H19', 'M9 8.5H15'],
  stats: ['M4 20H20', 'M7 20V12', 'M12 20V5', 'M17 20V9'],
  system: [
    ring(12, 12, 3),
    ring(12, 12, 6.5),
    'M12 2.5V5.5M12 18.5V21.5M2.5 12H5.5M18.5 12H21.5M5.3 5.3L7.4 7.4M16.6 16.6L18.7 18.7M18.7 5.3L16.6 7.4M7.4 16.6L5.3 18.7',
  ],
  items: ['M8 8C5 11 4 14 4 17A3 3 0 0 0 7 20H17A3 3 0 0 0 20 17C20 14 19 11 16 8Z', 'M8 8L9.5 4H14.5L16 8', 'M8 8H16'],
  magic: ['M12 2.5V8M12 16V21.5M2.5 12H8M16 12H21.5M5.3 5.3L8.8 8.8M15.2 15.2L18.7 18.7M18.7 5.3L15.2 8.8M8.8 15.2L5.3 18.7'],
  map: ['M3 6L9 4L15 6L21 4V18L15 20L9 18L3 20Z', 'M9 4V18M15 6V20'],
  skills: ['M5 17L10 8.5L16.5 11.5L19.5 4.5', dot(5, 17, 1.5), dot(10, 8.5, 1.5), dot(16.5, 11.5, 1.5), dot(19.5, 4.5, 1.5)],
  person: [ring(12, 8, 3.5), 'M5 20.5C5 16.5 8 14.5 12 14.5C16 14.5 19 16.5 19 20.5'],

  // Kinds of thing
  weapon: ['M20.5 3.5V6.5L10 17L7 14L17.5 3.5Z', 'M5 12L12 19', 'M8.5 15.5L4 20'],
  armor: ['M12 3L19 5.5V11C19 15.5 16 19 12 21C8 19 5 15.5 5 11V5.5Z', 'M12 7V17'],
  potion: ['M9.5 3H14.5', 'M10.5 3V8L6 16.5A3 3 0 0 0 8.7 21H15.3A3 3 0 0 0 18 16.5L13.5 8V3', 'M7.6 14H16.4'],
  food: ['M4 11H20A8 8 0 0 1 4 11Z', 'M9 8C9 6.5 10.5 6.5 10.5 5M13.5 8C13.5 6.5 15 6.5 15 5'],
  ingredient: ['M5 19C5 10 10 5 19 5C19 14 14 19 5 19Z', 'M5 19L13 11'],
  book: ['M12 6C10 4.5 7 4.5 4 5V18C7 17.5 10 17.5 12 19C14 17.5 17 17.5 20 18V5C17 4.5 14 4.5 12 6Z', 'M12 6V19'],
  key: [ring(8, 12, 3.5), 'M11.5 12H20M17 12V15.5M20 12V16'],
  gem: ['M7 4H17L21 9L12 20L3 9Z', 'M3 9H21', 'M9.5 9L12 20L14.5 9'],
  ammo: ['M5.5 18.5L19 5', 'M13 5H19V11', 'M8.5 12.5L4 17V20H7L11.5 15.5'],
  gold: [ring(12, 12, 8), 'M12 8L15 12L12 16L9 12Z'],
  weight: ['M9 8.5H15L18.5 19.5H5.5Z', 'M10 8.5A2 2 0 1 1 14 8.5'],

  // The three attributes
  health: ['M12 20C6 15.5 3.5 12.5 3.5 9A4.25 4.25 0 0 1 12 7.5A4.25 4.25 0 0 1 20.5 9C20.5 12.5 18 15.5 12 20Z'],
  magicka: ['M12 3.5C9 8 6.5 11 6.5 14.5A5.5 5.5 0 0 0 17.5 14.5C17.5 11 15 8 12 3.5Z'],
  stamina: ['M13.5 3L6 13.5H11.5L10.5 21L18 10.5H12.5Z'],

  // State
  favorite: ['M12 3.5L14.6 9.2L20.8 9.9L16.2 14.1L17.5 20.2L12 17.1L6.5 20.2L7.8 14.1L3.2 9.9L9.4 9.2Z'],
  starFilled: [{ d: 'M12 3.5L14.6 9.2L20.8 9.9L16.2 14.1L17.5 20.2L12 17.1L6.5 20.2L7.8 14.1L3.2 9.9L9.4 9.2Z', fill: true }],
  check: ['M5 12.5L10 17.5L19 7'],
  close: ['M6 6L18 18M18 6L6 18'],
  plus: ['M12 5V19M5 12H19'],
  minus: ['M5 12H19'],
  better: ['M12 19V6', 'M6.5 11.5L12 6L17.5 11.5'],
  worse: ['M12 5V18', 'M6.5 12.5L12 18L17.5 12.5'],
  lock: ['M6 11H18V20H6Z', 'M8.5 11V8A3.5 3.5 0 0 1 15.5 8V11', 'M12 14.5V17'],
  unlock: ['M6 11H18V20H6Z', 'M8.5 11V8A3.5 3.5 0 0 1 15.3 6.8', 'M12 14.5V17'],
  refresh: ['M19.5 12A7.5 7.5 0 1 1 17.3 6.7', 'M19.5 4.5V8.5H15.5'],
  folder: ['M3.5 6.5H9.5L11.5 8.5H20.5V18.5H3.5Z'],
  drive: ['M4 13.5H20V19H4Z', 'M5.5 13.5L7.5 6H16.5L18.5 13.5', dot(16.5, 16.25, 1)],
  image: ['M4 5.5H20V18.5H4Z', dot(9, 9.5, 1.4), 'M4.5 16.5L9.5 12L13 15L16 12.5L19.5 16.5'],
  eye: ['M2.5 12C5.5 7.5 8.5 6 12 6C15.5 6 18.5 7.5 21.5 12C18.5 16.5 15.5 18 12 18C8.5 18 5.5 16.5 2.5 12Z', ring(12, 12, 2.5)],
  info: [ring(12, 12, 8.5), 'M12 11V16.5', dot(12, 7.8, 1)],
  warning: ['M12 4L21 19.5H3Z', 'M12 10V14.5', dot(12, 17, 1)],
  time: ['M7 3H17M7 21H17', 'M8 3V6.5L12 12L8 17.5V21', 'M16 3V6.5L12 12L16 17.5V21'],
  moon: ['M19.5 14.5A8 8 0 1 1 9.5 4.5A6.5 6.5 0 0 0 19.5 14.5Z'],

  // System
  save: ['M12 4V14.5', 'M7.5 10L12 14.5L16.5 10', 'M5 17V20H19V17'],
  load: ['M12 15V4.5', 'M7.5 9L12 4.5L16.5 9', 'M5 17V20H19V17'],
  quit: ['M10 4H5V20H10', 'M9.5 12H20', 'M16 8L20 12L16 16'],
  gamepad: [
    'M7 8H17A4 4 0 0 1 21 12V15A2.5 2.5 0 0 1 16.3 16.2L15.5 15H8.5L7.7 16.2A2.5 2.5 0 0 1 3 15V12A4 4 0 0 1 7 8Z',
    'M8 10.2V13.2M6.5 11.7H9.5',
    dot(15.3, 10.8, 0.9),
    dot(17.3, 12.8, 0.9),
  ],
  keyboard: ['M3 7H21V17H3Z', 'M6 10.5H7M9.5 10.5H10.5M13 10.5H14M16.5 10.5H18M7.5 13.8H16.5'],
  audio: ['M4 10H7.5L12 6V18L7.5 14H4Z', 'M15 9.5A4 4 0 0 1 15 14.5', 'M17.5 7A7.5 7.5 0 0 1 17.5 17'],
  display: ['M3 5H21V16H3Z', 'M9 20H15M12 16V20'],
  gameplay: ['M6 3V21', 'M6 4H18L15 8.5L18 13H6'],
  search: [ring(10.5, 10.5, 6), 'M15 15L20.5 20.5'],
  sort: ['M5 7H19M5 12H15M5 17H11'],
  filter: ['M4 5H20L14 12.5V19L10 17V12.5Z'],

  // Direction
  left: ['M14.5 6L8.5 12L14.5 18'],
  right: ['M9.5 6L15.5 12L9.5 18'],
  up: ['M6 14.5L12 8.5L18 14.5'],
  down: ['M6 9.5L12 15.5L18 9.5'],
  dpad: ['M9 3.5H15V9H20.5V15H15V20.5H9V15H3.5V9H9Z'],
  stick: [ring(12, 12, 8.5), ring(12, 12, 3.5)],
};
