// The survival rows of the active effects: what the plugin sends as `need`, the word
// drawn under the row's name and its painted icon. A survival row has no time: where a timed row has the time
// left, it has its need's word ("Warming up" in gold while the cold is easing), and its line is how far the
// need has gone toward its next, worse stage.

export const needs = {
  hunger: { word: 'Hunger', art: 'food-meat' },
  cold: { word: 'Cold', art: 'frost' },
  water: { word: 'Cold', art: 'frost' },
  fatigue: { word: 'Fatigue', art: 'sleep' },
  thirst: { word: 'Thirst', art: 'drink' },
  dirt: { word: 'Dirt', art: 'debuff' },
  stress: { word: 'Stress', art: 'warning' },
  fear: { word: 'Fear', art: 'warning' },
  affliction: { word: 'Affliction', art: 'debuff' },
  disease: { word: 'Disease', art: 'disease' },
};

// The needs one row stands for, one stage at a time: a row of these keeps its place as its stage changes.
export const ladders = new Set(['hunger', 'cold', 'fatigue', 'thirst', 'dirt', 'stress']);

// A stage's name without its need's word in front, which the word under it already says: "Thirst: Parched"
// (Lumina's patch) is "Parched", " Hunger - Peckish" is "Peckish". A name that is only the word is kept.
export function stageName(name, need) {
  const word = needs[need]?.word;
  const text = String(name ?? '').trim();
  if (!word) return text;
  const escaped = word.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
  const rest = text.replace(new RegExp(`^${escaped}\\s*[:\\-–—]\\s*`, 'i'), '');
  return rest || text;
}

// Every icon a survival row can have, for the test that each is one there is a file for.
export const used = Object.values(needs).map((need) => need.art);
