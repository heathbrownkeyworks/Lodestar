// The themes Lodestar draws in: the same ids and labels as kThemes in src/core/Theme.cpp, so a theme Lodestar sends
// is one a page knows. The array is also on window.__lodestarKitThemes, which a test adds a second theme to.
export const themes = [
  { id: 'skyrim', label: 'Lodestar' },
  { id: 'regal', label: 'Regal' },
  { id: 'obsidian', label: 'Obsidian' },
  { id: 'frost', label: 'Frost' },
  { id: 'ostim', label: 'OStim' },
];

if (typeof window !== 'undefined') window.__lodestarKitThemes = themes;
