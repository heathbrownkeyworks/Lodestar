// What the page knows of the character menu, and how it tells the game. docs/contracts/racemenu.md.
//
// The model is the plugin's (the film's lists as it read them); the page keeps beside it what the plugin never
// tells: what each control was when the menu opened (for "changed" and for putting one back), and its own
// history of the player's gestures, for undo and redo. A change the player makes is shown at once and sent; the
// game does not echo it.

const DRAG_GAP = 50; // ms between the values sent while a slider is dragged
const HISTORY = 200;

export class Character {
  model = $state(null);
  // Values the page holds now, by control id: the model's, then the player's. Tints' colours by `<id>.color`.
  values = $state({});
  layers = $state({}); // by layer id
  catalogs = $state({}); // by area: [{name, texture}]
  parts = $state({}); // by control id: [{name, editorId, plugin}]
  stage = $state({});
  past = $state([]); // gestures, oldest first
  future = $state([]); // undone gestures, the next redo last

  #first = {}; // what each control and layer was when the menu opened, or when it was first seen
  #send = () => {};
  #held = new Map(); // id -> { timer, last }: a drag's values waiting to be sent

  constructor(send) {
    this.#send = send;
  }

  // Clears pending throttled drag timers (e.g. on hide or fresh open).
  cancelTimers() {
    for (const held of this.#held.values()) clearTimeout(held.timer);
    this.#held.clear();
    this.#starts.clear();
  }

  // A fresh show: the menu (re)opened.
  open(model) {
    this.cancelTimers();
    this.#first = {};
    this.past = [];
    this.future = [];
    this.take(model);
  }

  // A model from the plugin. What the player had not changed takes the model's values; the baselines of
  // controls never seen before are their values now.
  take(model) {
    const before = this.model;
    this.model = model;
    const values = {};
    for (const control of model.controls ?? []) {
      values[control.id] = control.value;
      if (control.kind === 'tint' && control.color) values[`${control.id}.color`] = control.color;
      if (!(control.id in this.#first)) this.#first[control.id] = control.value;
      if (control.kind === 'tint' && control.color && !(`${control.id}.color` in this.#first)) this.#first[`${control.id}.color`] = control.color;
    }
    this.values = values;
    const layers = {};
    for (const layer of model.layers ?? []) {
      layers[layer.id] = { ...layer };
      if (!(`layer:${layer.id}` in this.#first)) this.#first[`layer:${layer.id}`] = { ...layer };
    }
    this.layers = layers;
    this.stage = { ...(model.stage ?? {}) };
    // A race or sex change makes the sliders anew: the history's ids may mean other things now.
    if (before && (before.race !== model.race || before.sex !== model.sex)) {
      this.past = [];
      this.future = [];
    }
  }

  // A preset was loaded: the history is of a look that is gone.
  forget() {
    this.past = [];
    this.future = [];
  }

  // Values the game changed on its own.
  takeValues(changed) {
    this.values = { ...this.values, ...changed };
  }

  takeLayers(list) {
    const next = { ...this.layers };
    for (const layer of list) next[layer.id] = { ...next[layer.id], ...layer };
    this.layers = next;
  }

  // ---- What the player does ----

  // A control's value. `final` ends the gesture: it is then sent at once and goes into the history (from the
  // value the gesture started at).
  set(id, value, final = true, { record = true } = {}) {
    const from = this.#gestureStart(id, this.values[id]);
    this.values = { ...this.values, [id]: value };
    this.#out(id, `set|${id}|${value}|`, final);
    if (final) {
      this.#starts.delete(id);
      if (record && from !== value) this.#record({ kind: 'set', id, from, to: value });
    }
  }

  // A tint's own colour, or a layer's colour: '#AARRGGBB'.
  color(id, argb, final = true, { record = true } = {}) {
    const layer = this.layers[id];
    const key = layer ? id : `${id}.color`;
    const now = layer ? layer.color : this.values[key];
    const from = this.#gestureStart(`color:${id}`, now);
    if (layer) this.layers = { ...this.layers, [id]: { ...layer, color: argb } };
    else this.values = { ...this.values, [key]: argb };
    this.#out(`color:${id}`, `color|${id}|${argb}|`, final);
    if (final) {
      this.#starts.delete(`color:${id}`);
      if (record && from !== argb) this.#record({ kind: 'color', id, from, to: argb });
    }
  }

  glow(id, rgb, strength, final = true, { record = true } = {}) {
    const layer = this.layers[id];
    if (!layer) return;
    const from = this.#gestureStart(`glow:${id}`, { rgb: layer.glow, strength: layer.glowStrength });
    this.layers = { ...this.layers, [id]: { ...layer, glow: rgb, glowStrength: strength } };
    this.#out(`glow:${id}`, `glow|${id}|${rgb}|${strength}|`, final);
    if (final) {
      this.#starts.delete(`glow:${id}`);
      if (record && (from.rgb !== rgb || from.strength !== strength)) this.#record({ kind: 'glow', id, from, to: { rgb, strength } });
    }
  }

  texture(id, index, final = true, { record = true } = {}) {
    const layer = this.layers[id];
    if (!layer) return;
    const from = this.#gestureStart(`texture:${id}`, layer.texture);
    const name = index < 0 ? undefined : this.catalogs[layer.area]?.[index]?.name;
    this.layers = { ...this.layers, [id]: { ...layer, texture: index, textureName: name } };
    this.#out(`texture:${id}`, `texture|${id}|${index}|`, final);
    if (final) {
      this.#starts.delete(`texture:${id}`);
      if (record && from !== index) this.#record({ kind: 'texture', id, from, to: index });
    }
  }

  // ---- Changed, and putting back ----

  changed(control) {
    const first = this.#first[control.id];
    if (first !== undefined && this.values[control.id] !== first) return true;
    if (control.kind === 'tint') {
      const color = this.#first[`${control.id}.color`];
      return color !== undefined && this.values[`${control.id}.color`] !== color;
    }
    return false;
  }

  layerChanged(id) {
    const first = this.#first[`layer:${id}`];
    const now = this.layers[id];
    if (!first || !now) return false;
    return first.texture !== now.texture || first.color !== now.color || first.glow !== now.glow || first.glowStrength !== now.glowStrength;
  }

  // As it was when the menu opened: one gesture, undone like any other.
  restore(control) {
    const first = this.#first[control.id];
    if (first !== undefined && this.values[control.id] !== first) this.set(control.id, first);
    const color = this.#first[`${control.id}.color`];
    if (control.kind === 'tint' && color !== undefined && this.values[`${control.id}.color`] !== color) this.color(control.id, color);
  }

  restoreLayer(id) {
    const first = this.#first[`layer:${id}`];
    const now = this.layers[id];
    if (!first || !now) return;
    if (first.texture !== now.texture) this.texture(id, first.texture);
    if (first.color !== now.color) this.color(id, first.color);
    if (first.glow !== now.glow || first.glowStrength !== now.glowStrength) this.glow(id, first.glow, first.glowStrength);
  }

  firstOf(id) {
    return this.#first[id];
  }

  // ---- History ----

  #starts = new Map(); // a gesture under way: what it started from

  #gestureStart(key, now) {
    if (!this.#starts.has(key)) this.#starts.set(key, now);
    return this.#starts.get(key);
  }

  #record(step) {
    this.past = [...this.past.slice(-(HISTORY - 1)), step];
    this.future = [];
  }

  #apply(step, value) {
    const quiet = { record: false };
    if (step.kind === 'set') this.set(step.id, value, true, quiet);
    else if (step.kind === 'color') this.color(step.id, value, true, quiet);
    else if (step.kind === 'glow') this.glow(step.id, value.rgb, value.strength, true, quiet);
    else if (step.kind === 'texture') this.texture(step.id, value, true, quiet);
  }

  undo() {
    const step = this.past.at(-1);
    if (!step) return null;
    this.past = this.past.slice(0, -1);
    this.future = [...this.future, step];
    this.#apply(step, step.from);
    return step;
  }

  redo() {
    const step = this.future.at(-1);
    if (!step) return null;
    this.future = this.future.slice(0, -1);
    this.past = [...this.past, step];
    this.#apply(step, step.to);
    return step;
  }

  // ---- Sending ----

  // A drag sends at most one value every DRAG_GAP ms, and the last one always; a final value goes at once.
  #out(key, head, final) {
    const held = this.#held.get(key);
    if (final) {
      if (held) clearTimeout(held.timer);
      this.#held.delete(key);
      this.#send(`${head}1`);
      return;
    }
    const now = Date.now();
    if (!held || now - held.last >= DRAG_GAP) {
      if (held) clearTimeout(held.timer);
      this.#held.set(key, { last: now, timer: 0 });
      this.#send(`${head}0`);
      return;
    }
    clearTimeout(held.timer);
    held.timer = setTimeout(() => {
      held.last = Date.now();
      this.#send(`${head}0`);
    }, DRAG_GAP - (now - held.last));
  }

  // A drag ended with no final value of its own (the pointer let go where the last value was sent).
  commit(id) {
    const key = id;
    if (!this.#starts.has(key)) return;
    this.set(id, this.values[id], true);
  }

  commitColor(id) {
    if (!this.#starts.has(`color:${id}`)) return;
    const layer = this.layers[id];
    this.color(id, layer ? layer.color : this.values[`${id}.color`], true);
  }

  commitGlow(id) {
    if (!this.#starts.has(`glow:${id}`)) return;
    const layer = this.layers[id];
    if (layer) this.glow(id, layer.glow, layer.glowStrength, true);
  }

  commitTexture(id) {
    if (!this.#starts.has(`texture:${id}`)) return;
    const layer = this.layers[id];
    if (layer) this.texture(id, layer.texture, true);
  }
}

// ---- Reading the model ----

// A control's value as the player reads it.
export function shownValue(control, value, partName) {
  if (value === undefined || value === null) return '';
  switch (control.kind) {
    case 'sex':
      return value >= 0.5 ? 'Female' : 'Male';
    case 'steps':
      return control.none && value <= control.min ? 'None' : `${Math.round(value)}`;
    case 'part':
      return partName ?? `${Math.round(value) + 1} of ${Math.round(control.max) + 1}`;
    case 'tint':
      return `${Math.round(value) + 1}`;
    default:
      return number(value, control.step);
  }
}

// A number to as many places as its step has.
export function number(value, step = 0.01) {
  const places = Math.min(3, Math.max(0, Math.ceil(-Math.log10(step || 1) - 1e-9)));
  const fixed = Number(value).toFixed(places);
  return fixed === '-0' || /^-0\.0*$/.test(fixed) ? fixed.slice(1) : fixed;
}
