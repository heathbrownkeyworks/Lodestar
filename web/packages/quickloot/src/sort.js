// The orders the quick loot list can be in (docs/contracts/quickloot.md, settings.sort). Every order breaks a tie
// by name, A to Z, then by the item's place in the game's list.

const weighs = (item) => typeof item.weight === 'number' && item.weight > 0;
const ratio = (item) => (weighs(item) ? (item.value ?? 0) / item.weight : Infinity);
const byName = (a, b) => (a.text < b.text ? -1 : a.text > b.text ? 1 : 0) || a.index - b.index;
const most = (key) => (a, b) => key(b) - key(a);

// Each order's first comparison; 0 hands the pair to the name.
const ORDERS = {
  // Gold first, then quest items, then the most valuable.
  default: (a, b) => Number(!!b.gold) - Number(!!a.gold) || Number(!!b.quest) - Number(!!a.quest) || most((item) => item.value ?? 0)(a, b),
  value: most((item) => item.value ?? 0),
  // The weightless first, then the most value for the weight.
  ratio: (a, b) => {
    const x = ratio(a);
    const y = ratio(b);
    return x === y ? 0 : y > x ? 1 : -1;
  },
  // The lightest first; an item whose weight is not known goes with the weightless.
  weight: (a, b) => (a.weight ?? 0) - (b.weight ?? 0),
  name: () => 0,
};

// A new array of the items in the preset's order. An unknown preset is the default.
export function sortItems(items, preset) {
  const first = ORDERS[preset] ?? ORDERS.default;
  return [...items].sort((a, b) => first(a, b) || byName(a, b));
}
