// Core's side of 'layout' (docs/contracts/widgets.md): every HUD-layer page sends the room its parts take, and
// Core keeps the last of each view for the widgets surface. A stand-in for one of those pages hands what its
// page sends on 'layout' here: the log says what Core keeps, or that it was not a list of boxes.

export function layoutHeard(game, view, text) {
  let boxes = null;
  try {
    boxes = JSON.parse(text);
  } catch {
    boxes = null;
  }
  const fine =
    Array.isArray(boxes) &&
    boxes.every((box) => box && typeof box.name === 'string' && ['x', 'y', 'w', 'h'].every((field) => Number.isFinite(box[field])));
  if (!fine) {
    game.note(`layout from ${view} is not a list of boxes, and Core keeps none: ${text}`);
    return;
  }
  game.note(`Core keeps the room of ${view}: ${boxes.map((box) => `${box.name} ${box.x},${box.y} ${box.w}x${box.h}`).join('; ') || 'none'}`);
}
