// The Currently Equipped card over the selected item's: what the player has on where the item would go, with
// what swapping changes of each figure (the selected item's less the equipped one's). Weight and value are the
// items' own (in barter the card's value is a price), for both alike. Armor is weighed only when either side has
// some.
//   card   the game's answer for the selected item: { card, equipped } (docs/contracts/items-shared.md)
//   row    the selected item's row of the list
//   menu   the menu the list is in (kinds.js)
// Returns { row, card, kind, gains } for ItemCard, or null when nothing is equipped there.
import { kindOf } from './kinds.js';

export function versusOf(card, row, menu, options = {}) {
  const target = options?.target === 'other' ? 'other' : 'self';
  const targetName = String(options?.targetName ?? '').trim();
  const on = target === 'other' ? card?.targetEquipped : card?.equipped;
  if (!on || !row) return null;
  const mine = card.card ?? {};
  const theirs = on.card ?? {};
  const number = (value) => (typeof value === 'number' && isFinite(value) ? value : null);
  const targetStat = target === 'other' ? number(card?.targetStat) : null;
  const lookedDamage = targetStat !== null && number(mine.damage) !== null ? targetStat : mine.damage;
  const lookedArmor = targetStat !== null && number(mine.armor) !== null ? targetStat : mine.armor;
  const gains = {};
  const weigh = (key, looked, held) => {
    if (number(looked) !== null && number(held) !== null) gains[key] = looked - held;
  };
  weigh('damage', lookedDamage, theirs.damage);
  if (number(lookedArmor) !== null && (lookedArmor > 0 || theirs.armor > 0)) weigh('armor', lookedArmor, number(theirs.armor) ?? 0);
  weigh('weight', mine.weight ?? row.weight, on.weight);
  weigh('value', row.value, on.value);
  const word = target === 'other' ? (targetName ? `Equipped by ${targetName}` : 'Follower Equipped') : 'Currently Equipped';
  return {
    row: { text: on.text ?? '', tint: on.tint, stolen: on.stolen, weight: on.weight, value: on.value },
    card: { ...theirs, armor: theirs.armor ?? (gains.armor !== undefined ? 0 : undefined), weight: on.weight, value: on.value },
    kind: { art: kindOf({ ...on, filter: 0 }, menu, false).art, word },
    gains,
  };
}
