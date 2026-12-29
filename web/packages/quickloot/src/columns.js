// The number columns of the quick loot list: which show, in what order, what each is headed, and how an item's
// number reads in it. docs/contracts/quickloot.md, settings.columns.

const PRESETS = {
  vwr: ['value', 'weight', 'ratio'],
  vrw: ['value', 'ratio', 'weight'],
  vw: ['value', 'weight'],
  none: [],
};

// The heading of each column, as QuickLoot IE has them.
export const HEADS = { value: 'VAL', weight: 'WGT', ratio: 'V/W' };

// The columns a preset shows, in order. An unknown preset shows all three.
export function columnsOf(preset) {
  return PRESETS[preset] ?? PRESETS.vwr;
}

const weighs = (item) => typeof item.weight === 'number' && item.weight > 0;

// How an item reads in a column: the value whole, the weight to a tenth (no ".0"), the value per weight whole.
// A dash where the item weighs nothing, or its weight is not known.
export function cell(item, column) {
  if (column === 'value') return String(Math.round(item.value ?? 0));
  if (!weighs(item)) return '–';
  if (column === 'weight') return String(Number(item.weight.toFixed(1)));
  return String(Math.round((item.value ?? 0) / item.weight));
}
