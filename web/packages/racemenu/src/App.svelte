<script>
  // The character menu: RaceMenu's, drawn by Lodestar. docs/contracts/racemenu.md has every message.
  //
  // The film's tabs run down the left; beside them the open tab's controls; beside those, when one is opened,
  // its picker (a head part, a colour, a paint layer). The rest of the screen is the character's: the page
  // tells the plugin how much is free (frame), and a drag there turns the character. The name and Finish stand
  // at the top right, the stage's switches at the foot of the free part. Presets and Sculpt take the screen
  // right of the tabs.
  //
  // Nothing here knows a slider or a tab by name: they come from the model and are drawn by kind.
  import { onMount, tick } from 'svelte';
  import { connectMenu, Filter, keyLabel, isFilterTyping, typingFilter } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import TopNav from './TopNav.svelte';
  import ControlRow from './ControlRow.svelte';
  import Picker from './Picker.svelte';
  import ColorPicker from './ColorPicker.svelte';
  import LayerEditor from './LayerEditor.svelte';
  import Presets from './Presets.svelte';
  import Sculpt from './Sculpt.svelte';
  import { Character, shownValue } from './state.svelte.js';
  import { parse, css } from './color.js';
  import { bindColorClipboard } from './clipboard.svelte.js';

  const TURN_STEP = 15; // degrees for a key or a trigger
  // The keyboard's own keys for what the pad has buttons for (the menu's keys are only up, down, left, right,
  // accept and cancel): the tabs, turning, putting a row back, Finish.
  const KEYS = { previousTab: 'PageUp', nextTab: 'PageDown', turnLeft: 'KeyZ', turnRight: 'KeyC', restore: 'KeyR', finish: 'KeyF' };
  const AREA_NAMES = { warpaint: 'War paint', body: 'Body paint', hand: 'Hand paint', feet: 'Foot paint', face: 'Face paint' };
  const SEXES = ['Male', 'Female'];

  let up = $state(false);
  let keys = $state({});
  let menu;
  const character = new Character((text) => menu?.send(text));
  const model = $derived(character.model);

  // ---- Messages from the plugin, for the page and for its modes ----

  const listeners = new Map();
  const game = {
    send: (text) => menu?.send(text),
    on(member, handler) {
      if (!listeners.has(member)) listeners.set(member, new Set());
      listeners.get(member).add(handler);
      return () => listeners.get(member)?.delete(handler);
    },
  };

  function onUpdate(message) {
    for (const [member, value] of Object.entries(message)) {
      if (member === 'model') character.take(value);
      else if (member === 'values') character.takeValues(value);
      else if (member === 'layers') character.takeLayers(value);
      else if (member === 'stage') character.stage = { ...value };
      else if (member === 'parts') character.parts = { ...character.parts, [value.id]: value.items ?? [] };
      else if (member === 'catalog') character.catalogs = { ...character.catalogs, [value.area]: value.items ?? [] };
      else if (member === 'finish') refused = value?.why ?? 'name';
      else if (member === 'loaded' && value?.ok) character.forget();
      listeners.get(member)?.forEach((handler) => handler(value));
    }
  }

  // ---- Tabs ----

  const groupOf = (tab) => (tab.mod ? 'Added by mods' : tab.kind === 'paint' || tab.id === 'colors' ? 'Color and paint' : 'Character');
  // All is every control: the film's own ALL leaves out mod sliders that are only in a mod's tab.
  const inTab = (control, tab) => tab.kind === 'all' || !!control.tabs?.includes(tab.id);

  const tabs = $derived.by(() => {
    if (!model) return [];
    const out = (model.tabs ?? []).map((tab) => {
      const count = tab.kind === 'race' ? (model.races?.length ?? 0) : tab.kind === 'paint' ? (model.layers ?? []).filter((layer) => layer.area === tab.area).length : (model.controls ?? []).filter((control) => inTab(control, tab)).length;
      return { ...tab, group: groupOf(tab), count };
    });
    out.push({ id: 'presets', label: 'Presets', kind: 'presets', group: 'Workshop' });
    if (model.sculpt?.available) out.push({ id: 'sculpt', label: 'Sculpt', kind: 'sculpt', group: 'Workshop' });
    return out;
  });

  const FACE_TABS = new Set(['head', 'face', 'eyes', 'brow', 'mouth', 'hair', 'expressions', 'colors', 'makeup', 'facepaint']);

  // ---- Persisted filters (survive tab switches, drawer closes, and showracemenu sessions until cleared) ----

  const FILTER_STORE_KEY = 'lodestar:racemenu:filters:v1';
  function loadFilterStore() {
    try {
      const raw = typeof localStorage !== 'undefined' ? localStorage.getItem(FILTER_STORE_KEY) : null;
      const parsed = raw ? JSON.parse(raw) : null;
      if (parsed && typeof parsed === 'object') {
        return {
          tabs: parsed.tabs && typeof parsed.tabs === 'object' ? parsed.tabs : {},
          pickers: parsed.pickers && typeof parsed.pickers === 'object' ? parsed.pickers : {},
          modFilters: parsed.modFilters && typeof parsed.modFilters === 'object' ? parsed.modFilters : {},
          partMods: parsed.partMods && typeof parsed.partMods === 'object' ? parsed.partMods : {},
        };
      }
    } catch {
      // Ignore storage errors.
    }
    return { tabs: {}, pickers: {}, modFilters: {}, partMods: {} };
  }
  function saveFilterStore(data) {
    try {
      if (typeof localStorage !== 'undefined') localStorage.setItem(FILTER_STORE_KEY, JSON.stringify(data));
    } catch {
      // Ignore storage errors.
    }
  }

  const initialFilters = loadFilterStore();
  let tabFilters = $state(initialFilters.tabs);
  let pickerFilters = $state(initialFilters.pickers);
  let modFilters = $state(initialFilters.modFilters);
  // The mod each part control is narrowed to in its list, by control id ('' or absent: every mod).
  let partMods = $state(initialFilters.partMods);

  $effect(() => {
    saveFilterStore({ tabs: tabFilters, pickers: pickerFilters, modFilters, partMods });
  });

  function setTabFilter(id, text) {
    if (!id) return;
    if (text) tabFilters = { ...tabFilters, [id]: text };
    else if (id in tabFilters) {
      const next = { ...tabFilters };
      delete next[id];
      tabFilters = next;
    }
  }

  let tabId = $state('');
  let loadedTab = '';
  const tab = $derived(tabs.find((one) => one.id === tabId) ?? tabs[0]);

  function goTab(id) {
    if (!id || id === tab?.id) return;
    if (tab?.kind === 'sculpt') game.send('sculpt|0');
    if (tab?.id) setTabFilter(tab.id, filter.text);
    closeDrawer();
    filter.stop();
    tabId = id;
    at = 0;
    filter.load(tabFilters[id] ?? '');
    loadedTab = id;
    if (tab?.kind === 'race') at = Math.max(0, races.findIndex((race) => race.id === model.race));
    // The face tabs and Sculpt bring the camera to the face; every other tab takes it back to the body.
    zoomTo(tab?.kind === 'sculpt' || FACE_TABS.has(tab?.id));
  }

  function turnTab(by) {
    const i = tabs.findIndex((one) => one.id === tab?.id);
    goTab(tabs[(i + by + tabs.length) % tabs.length]?.id);
  }

  const mode = $derived(tab?.kind === 'presets' || tab?.kind === 'sculpt' ? tab.kind : '');

  // ---- The list of the open tab ----

  let at = $state(0);
  let list = $state();
  const filter = new Filter({
    armed: () => up && !drawer && !mode && !finishing,
    remember: true,
    onchange: () => {
      if (tab?.id) setTabFilter(tab.id, filter.text);
      at = 0;
    },
  });

  $effect(() => {
    const id = tab?.id;
    if (id && id !== loadedTab && !filter.typing) {
      loadedTab = id;
      filter.load(tabFilters[id] ?? '');
    }
  });

  const tabName = (id) => tabs.find((one) => one.id === id)?.label ?? '';

  const controls = $derived(tab && tab.kind !== 'race' && tab.kind !== 'paint' && !mode ? (model?.controls ?? []).filter((control) => inTab(control, tab)) : []);
  const races = $derived(model?.races ?? []);
  const layers = $derived(tab?.kind === 'paint' ? (model?.layers ?? []).filter((layer) => layer.area === tab.area).map((layer) => character.layers[layer.id] ?? layer) : []);

  const items = $derived.by(() => {
    const text = filter.text.trim();
    if (tab?.kind === 'race') return text ? races.filter((race) => filter.test(race.name)) : races;
    if (tab?.kind === 'paint') return text ? layers.filter((layer) => filter.test(`${layerName(layer)} ${layer.textureName ?? ''}`)) : layers;
    return text ? controls.filter((control) => filter.test(control.label)) : controls;
  });

  const current = $derived(items[at]);
  const changedCount = $derived(controls.filter((control) => character.changed(control)).length);

  const layerName = (layer) => `Layer ${layer.slot + 1}`;
  const partName = (control) => character.parts[control.id]?.[Math.round(character.values[control.id])]?.name ?? (character.values[control.id] === control.value ? control.part : undefined);

  // A step of a control's value by the keys or the pad. (Done here, not by the row: a row's component goes
  // with its tab, and one held by its place in the list was cleared by the row it replaced.)
  function step(control, by) {
    const now = character.values[control.id] ?? control.value;
    if (control.kind === 'sex') return character.set(control.id, by > 0 ? 1 : 0);
    const subset = control.kind === 'part' ? subsetOf(control) : null;
    if (subset) {
      // Narrowed to one mod: to its next part on the side stepped to, from wherever the value is.
      const next = by > 0 ? subset.find((one) => one > now) : subset.findLast((one) => one < now);
      if (next !== undefined) character.set(control.id, next);
      return;
    }
    const size = control.step || 0.01;
    const places = Math.min(6, Math.max(0, Math.ceil(-Math.log10(size) - 1e-9)));
    const next = +Math.min(control.max, Math.max(control.min, control.min + Math.round((now + by * size - control.min) / size) * size)).toFixed(places);
    if (next !== now) character.set(control.id, next);
  }

  // ---- The drawer: the open row's picker ----

  let drawer = $state(null); // { kind: 'part' | 'color' | 'layer', id }

  // A part control narrowed to one mod: the values of that mod's parts, for its groove. Null when it is not, or
  // when its list has not come yet.
  function subsetOf(control) {
    const mod = partMods[control.id];
    const parts = character.parts[control.id];
    if (!mod || !parts) return null;
    const out = [];
    parts.forEach((part, index) => part.plugin === mod && out.push(index));
    return out.length ? out : null;
  }
  let drawerPart = $state();

  const drawerControl = $derived(drawer && drawer.kind !== 'layer' ? model?.controls?.find((control) => control.id === drawer.id) : null);
  const drawerLayer = $derived(drawer?.kind === 'layer' ? character.layers[drawer.id] : null);

  function open(row = current) {
    if (!row) return;
    if (tab?.kind === 'race') return becomeRace(row);
    if (tab?.kind === 'paint') {
      drawer = { kind: 'layer', id: row.id };
      if (!character.catalogs[row.area]) game.send(`catalog|${row.area}`);
      return;
    }
    if (row.kind === 'part') {
      drawer = { kind: 'part', id: row.id };
      if (!character.parts[row.id]) game.send(`parts|${row.id}`);
    } else if (row.kind === 'tint') drawer = { kind: 'color', id: row.id };
    else if (row.kind === 'sex') character.set(row.id, character.values[row.id] >= 0.5 ? 0 : 1);
  }

  function closeDrawer() {
    drawer = null;
  }

  // ---- Race ----

  let racing = $state(false); // a race or sex change is being made: the sliders come again
  function becomeRace(race) {
    if (!race || race.id === model.race) return;
    racing = true;
    game.send(`race|${race.id}`);
  }
  $effect(() => {
    if (model && !model.pending) racing = false;
  });

  const raceOf = $derived(races.find((race) => race.id === model?.race));
  const shownRace = $derived(tab?.kind === 'race' ? (current ?? raceOf) : raceOf);
  const sexControl = $derived(model?.controls?.find((control) => control.kind === 'sex'));
  const sexName = $derived(sexControl ? SEXES[character.values[sexControl.id] >= 0.5 ? 1 : 0] : SEXES[model?.sex ?? 0]);
  const isFemale = $derived(sexName === 'Female');
  const sexedRaceArt = (art, female) => (art && female && art.startsWith('race-') && !art.endsWith('-f') ? `${art}-f` : art);

  // ---- The stage ----

  // Left-drag over the free part of the screen moves the head; right-drag turns the body; middle-click or double-click resets the head.
  let stageDragging = $state(false);
  let stageMove = null;
  let stageDrop = null;
  function clearStageDrag() {
    if (stageMove) window.removeEventListener('mousemove', stageMove);
    if (stageDrop) window.removeEventListener('mouseup', stageDrop);
    stageMove = null;
    stageDrop = null;
    stageDragging = false;
  }

  function grabStage(event) {
    if (event.target !== event.currentTarget) return;
    if (mode === 'sculpt') return;
    if (event.button === 1) {
      event.preventDefault();
      game.send('look|reset');
      return;
    }
    if (event.button !== 0 && event.button !== 2) return;
    event.preventDefault();
    clearStageDrag();
    stageDragging = true;
    const turningBody = event.button === 2;
    let x = event.clientX;
    let y = event.clientY;
    let last = 0;
    let owedX = 0;
    let owedY = 0;
    const flush = (force) => {
      const now = Date.now();
      if (!force && now - last < 16) return;
      if (turningBody) {
        const deg = owedX * 0.45;
        if (Math.abs(deg) >= 0.5) {
          game.send(`turn|${deg.toFixed(1)}`);
          owedX = 0;
          last = now;
        }
      } else if (Math.abs(owedX) >= 0.5 || Math.abs(owedY) >= 0.5) {
        game.send(`look|${owedX.toFixed(1)}|${owedY.toFixed(1)}`);
        owedX = 0;
        owedY = 0;
        last = now;
      }
    };
    stageMove = (next) => {
      owedX += next.clientX - x;
      owedY += next.clientY - y;
      x = next.clientX;
      y = next.clientY;
      flush(false);
    };
    stageDrop = () => {
      flush(true);
      clearStageDrag();
    };
    window.addEventListener('mousemove', stageMove);
    window.addEventListener('mouseup', stageDrop);
  }

  function zoomTo(nearer) {
    if (!!character.stage.zoomed === nearer) return;
    character.stage = { ...character.stage, zoomed: nearer };
    game.send(`zoom|${nearer ? 1 : 0}`);
  }

  function wheelStage(event) {
    if (mode === 'sculpt') return;
    zoomTo(event.deltaY < 0);
  }

  const switches = $derived([
    {
      id: 'zoomed',
      label: character.stage.zoomed ? 'Body' : 'Face',
      title: character.stage.zoomed ? 'Switch to body view' : 'Switch to face view',
      icon: 'eye',
      on: false,
      send: 'zoom',
      toggleValue: !character.stage.zoomed,
    },
    { id: 'light', label: 'Light', icon: 'magicka', on: !!character.stage.light, send: 'light' },
    ...('undressed' in (model?.stage ?? {}) ? [{ id: 'undressed', label: 'Undress', icon: 'armor', on: !!character.stage.undressed, send: 'undress' }] : []),
    ...('frozen' in (model?.stage ?? {}) ? [{ id: 'frozen', label: 'Hold still', icon: 'lock', on: !!character.stage.frozen, send: 'freeze' }] : []),
    ...('compare' in (model?.stage ?? {}) ? [{ id: 'compare', label: 'Compare', icon: 'person', on: !!character.stage.compare, send: 'compare' }] : []),
  ]);

  function flip(one) {
    const next = typeof one.toggleValue === 'boolean' ? one.toggleValue : !one.on;
    character.stage = { ...character.stage, [one.id]: next };
    game.send(`${one.send}|${next ? 1 : 0}`);
  }

  // The part of the screen the page leaves free, for the camera.
  let panelsEnd = $state();
  let modeBox = $state();
  let lastFrame = '';
  let frameRaf = 0;
  function tellFrame() {
    if (!up || mode === 'sculpt' || !window.innerWidth) return;
    const plates = panelsEnd ? [panelsEnd] : [...(modeBox?.querySelectorAll('[data-plate]') ?? [])];
    if (!plates.length) return;
    const right = Math.max(...plates.map((plate) => plate.getBoundingClientRect().right));
    const left = Math.min(0.9, Math.max(0, right / window.innerWidth));
    const msg = `frame|${left.toFixed(3)}|1`;
    if (msg === lastFrame) return;
    lastFrame = msg;
    game.send(msg);
  }
  function scheduleFrame() {
    if (frameRaf) cancelAnimationFrame(frameRaf);
    frameRaf = requestAnimationFrame(() => {
      frameRaf = requestAnimationFrame(() => {
        frameRaf = 0;
        tellFrame();
      });
    });
  }
  $effect(() => {
    const el = panelsEnd;
    if (!el || mode === 'sculpt') return;
    const seen = window.ResizeObserver ? new ResizeObserver(tellFrame) : null;
    seen?.observe(el);
    return () => seen?.disconnect();
  });
  $effect(() => {
    drawer;
    mode;
    up;
    tab;
    if (mode !== 'sculpt') lastFrame = '';
    tick().then(() => {
      tellFrame();
      scheduleFrame();
    });
  });

  // ---- Finish ----

  let finishing = $state(false);
  let named = $state('');
  let refused = $state('');
  let field = $state();

  function startFinish() {
    named = model?.name ?? '';
    refused = '';
    finishing = true;
    tick().then(() => finishing && field?.focus());
  }

  function closeFinish() {
    field?.blur();
    finishing = false;
  }

  function finish(yes) {
    if (!yes) {
      closeFinish();
      return;
    }
    const name = named.trim();
    if (!name) {
      refused = 'name';
      return;
    }
    refused = '';
    game.send(`finish|${name}`);
  }

  // ---- Keys and the pad ----

  let modePart = $state();
  let modeHints = $state([]);
  let topNav = $state();

  function onAction(action, event) {
    if (!up) return;
    if (finishing) {
      if (action === 'back') closeFinish();
      else if (action === 'accept') finish(true);
      return;
    }
    if (mode && modePart?.act?.(action, event)) return;
    if (action === 'tertiary' && !event.repeat) return startFinish();
    if (action === 'previousTab' || action === 'nextTab') {
      if (drawer && drawerPart?.act?.(action, event)) return;
      return turnTab(action === 'previousTab' ? -1 : 1);
    }
    if (mode) {
      if (action === 'pageUp' || action === 'pageDown') return;
      return;
    }
    if (drawer) {
      if (drawerPart?.act?.(action, event)) return;
      if (action === 'back') closeDrawer();
      return;
    }
    if (action === 'pageUp' || action === 'pageDown') return game.send(`turn|${action === 'pageUp' ? -TURN_STEP : TURN_STEP}`);
    if (action === 'up' || action === 'down') return list?.act(action, event);
    if (action === 'left' || action === 'right') {
      if (tab?.kind === 'race' || tab?.kind === 'paint') return;
      return current && step(current, action === 'left' ? -1 : 1);
    }
    if (action === 'accept' && !event.repeat) return open();
    if (action === 'secondary' && !event.repeat) {
      if (tab?.kind === 'paint' && current) character.restoreLayer(current.id);
      else if (current && tab?.kind !== 'race') character.restore(current);
    }
  }

  // The keyboard's own keys (KEYS), and Ctrl+Z and Ctrl+Y for the page's own history. Not while a name or a
  // filter is typed. Sculpt has the sculpt's history on Ctrl+Z and Ctrl+Y.
  function onKey(event) {
    // Tab never moves the browser's focus round the page's buttons (in the game it did, through the hints).
    if (event.code === 'Tab' && !(event.target instanceof HTMLInputElement)) event.preventDefault();
    if (!up || event.target instanceof HTMLInputElement || isFilterTyping() || event.altKey) return;
    if (event.ctrlKey) {
      if (mode === 'sculpt' || event.repeat) return;
      if (event.code === 'KeyZ' && !event.shiftKey) character.undo();
      else if (event.code === 'KeyY' || (event.code === 'KeyZ' && event.shiftKey)) character.redo();
      else return;
      event.preventDefault();
      return;
    }
    if (event.shiftKey && !event.ctrlKey && (event.code === KEYS.previousTab || event.code === KEYS.nextTab)) {
      topNav?.stepGroup(event.code === KEYS.previousTab ? -1 : 1);
      event.preventDefault();
      return;
    }
    const as = { [KEYS.previousTab]: 'previousTab', [KEYS.nextTab]: 'nextTab', [KEYS.finish]: 'tertiary' };
    const own = { [KEYS.turnLeft]: -TURN_STEP, [KEYS.turnRight]: TURN_STEP };
    if (as[event.code]) onAction(as[event.code], event);
    else if (event.code === KEYS.restore && !finishing) onAction('secondary', event);
    else if (own[event.code] && !finishing) game.send(`turn|${own[event.code]}`);
    else return;
    event.preventDefault();
  }

  const hints = $derived.by(() => {
    const activeTyping = typingFilter();
    if (activeTyping) return activeTyping.hints();
    if (finishing) return [{ action: 'accept', label: 'Finish', onpick: () => finish(true) }, { action: 'back', keys: ['Esc'], label: 'Back', onpick: closeFinish }];
    const done = { action: 'tertiary', keys: [keyLabel(KEYS.finish)], pad: ['Y'], label: 'Finish', onpick: startFinish };
    const back = (row) => ({ action: 'secondary', keys: [keyLabel(KEYS.restore)], pad: ['X'], label: 'As it was', onpick: row });
    if (mode) return [...modeHints, done];
    if (drawer) {
      const lines = [{ action: ['up', 'down'], label: drawer.kind === 'part' ? 'Part' : 'Choose' }];
      if (drawer.kind === 'part') {
        lines.push({ action: 'accept', label: 'Wear it' });
        const plugins = new Set((character.parts[drawer.id] ?? []).map((part) => part.plugin).filter(Boolean));
        if (plugins.size > 1) lines.push({ action: 'secondary', keys: [keyLabel(KEYS.restore)], pad: ['X'], label: partMods[drawer.id] ? 'Mod: ' + partMods[drawer.id] : 'Mod', onpick: () => drawerPart?.act?.('secondary', {}) });
      }
      else if (drawer.kind === 'layer') lines.push({ action: ['previousTab', 'nextTab'], label: drawerLayer?.area === 'warpaint' ? 'Texture, color' : 'Texture, color, glow' });
      else lines.push({ action: ['left', 'right'], label: 'Adjust' });
      lines.push({ action: 'back', keys: ['Esc'], label: 'Close', onpick: closeDrawer });
      if (drawer.kind === 'layer') lines[1] = { ...lines[1], keys: ['PgUp', 'PgDn'], pad: ['LB', 'RB'] };
      return [...lines, done];
    }
    const lines = [{ action: ['previousTab', 'nextTab'], keys: ['PgUp', 'PgDn'], pad: ['LB', 'RB'], label: 'Tab' }];
    if (tab?.kind === 'race') lines.push({ action: 'accept', label: 'Become', onpick: () => open() });
    else if (tab?.kind === 'paint') lines.push({ action: 'accept', label: 'Edit layer', onpick: () => open() }, back(() => current && character.restoreLayer(current.id)));
    else {
      lines.push({ action: ['left', 'right'], label: 'Adjust' });
      if (current?.kind === 'part') lines.push({ action: 'accept', label: 'List', onpick: () => open() });
      if (current?.kind === 'tint') lines.push({ action: 'accept', label: 'Color', onpick: () => open() });
      if (current?.kind === 'sex') lines.push({ action: 'accept', label: 'Switch', onpick: () => open() });
      lines.push(back(() => current && character.restore(current)));
    }
    lines.push({ keys: ['LMB'], pad: [], label: 'Head' });
    lines.push({ action: ['pageUp', 'pageDown'], keys: ['RMB', keyLabel(KEYS.turnLeft), keyLabel(KEYS.turnRight)], pad: ['LT', 'RT'], label: 'Turn' });
    return [...lines, done];
  });

  // ---- Coming up ----

  function onShow(state, bound) {
    keys = bound;
    const fresh = !up;
    if (state && state.controls) {
      if (fresh || !model) character.open(state);
      else character.take(state);
    }
    if (fresh) {
      tabId = '';
      loadedTab = '';
      at = 0;
      drawer = null;
      closeFinish();
    }
    up = true;
    lastFrame = '';
    menu.holdEscape(true);
    tick().then(() => {
      tellFrame();
      scheduleFrame();
    });
  }

  function onHide() {
    clearStageDrag();
    character.cancelTimers();
    up = false;
    closeFinish();
    drawer = null;
  }

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    const unbindClipboard = bindColorClipboard(game);
    window.addEventListener('keydown', onKey, true);
    window.addEventListener('resize', tellFrame);
    return () => {
      unbindClipboard();
      clearStageDrag();
      if (frameRaf) cancelAnimationFrame(frameRaf);
      window.removeEventListener('keydown', onKey, true);
      window.removeEventListener('resize', tellFrame);
    };
  });

  // A layer with no texture is empty; one whose texture the catalog lacks still has its name.
  const painted = (layer) => layer.texture >= 0 || !!layer.textureName;
  const layerChip = (layer) => (painted(layer) ? css(parse(layer.color)) : 'transparent');
  const strength = (layer) => `${Math.round(parse(layer.color).a * 100)}%`;
</script>

{#if up && model}
  <Screen scrim={false}>
    <!-- Sculpt darkens round its own window: the head picture is drawn under the page. -->
    {#if mode !== 'sculpt'}<div class="shade"></div>{/if}

    {#if mode !== 'sculpt'}
      <!-- svelte-ignore a11y_no_static_element_interactions -->
      <div class="stage" class:dragging={stageDragging} onmousedown={grabStage} ondblclick={() => mode !== 'sculpt' && game.send('look|reset')} oncontextmenu={(e) => e.preventDefault()} onwheel={wheelStage}></div>
    {/if}

    <div class="topnav">
      <TopNav bind:this={topNav} entries={tabs.map((one) => ({ id: one.id, label: one.label, group: one.group, count: one.kind === 'presets' || one.kind === 'sculpt' ? undefined : one.count }))} selected={tab?.id} onselect={goTab} />
    </div>

    {#if mode === 'presets'}
      <div class="mode presets" bind:this={modeBox}><Presets bind:this={modePart} bind:hints={modeHints} {game} {character} active={up && !finishing} /></div>
    {:else if mode === 'sculpt'}
      <div class="mode"><Sculpt bind:this={modePart} bind:hints={modeHints} {game} {character} {switches} onflip={flip} active={up && !finishing} /></div>
    {:else}
      <div class="panels" class:drawn={!!drawer} bind:this={panelsEnd}>
        <div class="panel">
          <Panel title={tab?.label ?? ''} kicker={tab?.kind === 'paint' ? 'Paint' : tab?.mod ? 'Added by a mod' : 'Character'} flush>
            {#snippet aside()}
              <div class="tools">
                <button class="tool" title="Undo (Ctrl+Z)" disabled={!character.past.length} onclick={() => character.undo()}><Icon name="left" size={18} /><span>Undo</span></button>
                <button class="tool" title="Redo (Ctrl+Y)" disabled={!character.future.length} onclick={() => character.redo()}><span>Redo</span><Icon name="right" size={18} /></button>
              </div>
            {/snippet}
            <div class="body">
              <div class="find">
                <FilterField {filter} count={items.length} total={tab?.kind === 'race' ? races.length : tab?.kind === 'paint' ? layers.length : controls.length} label={tab?.kind === 'race' ? 'Filter races' : tab?.kind === 'paint' ? 'Filter layers' : 'Filter sliders'} inset={34} />
              </div>
              {#if model.pending || racing}
                <div class="pending"><span class="dots"><span></span><span></span><span></span></span>{racing ? 'The race changes: the sliders are made again' : 'Mods are still adding their sliders'}</div>
              {:else if tab?.kind !== 'race' && tab?.kind !== 'paint' && changedCount}
                <div class="pending quiet">{changedCount} changed in this tab</div>
              {/if}
              <div class="rows">
                {#if tab?.kind === 'race'}
                  <List bind:this={list} {items} bind:selected={at} rowHeight={72} label="Races" key={(race) => race.id} place="racemenu/race" onpick={(race) => becomeRace(race)}>
                    {#snippet row(race, { selected })}
                      <Row art={sexedRaceArt(race.art, isFemale) ?? 'person'} artSize={50} label={race.name} find={filter.text} {selected} mark={race.id === model.race ? 'check' : ''} tone={race.id === model.race ? 'ice' : ''} value={race.id === model.race ? 'Yours' : ''} />
                    {/snippet}
                    {#snippet empty()}<Empty title="No race matches" note="No race's name holds what was typed." />{/snippet}
                  </List>
                {:else if tab?.kind === 'paint'}
                  <List bind:this={list} {items} bind:selected={at} rowHeight={72} label={tab.label} key={(layer) => layer.id} onpick={(layer) => open(layer)}>
                    {#snippet row(layer, { selected })}
                      <div class="layer" class:selected class:changed={character.layerChanged(layer.id)}>
                        <span class="bead"></span>
                        <span class="chip" class:none={!painted(layer)} style:background={layerChip(layer)}></span>
                        <span class="names">
                          <span class="what">{layerName(layer)}</span>
                          <span class="texture">{!painted(layer) ? 'Empty' : layer.textureName || `Texture ${layer.texture + 1}`}</span>
                        </span>
                        {#if painted(layer)}<span class="strength">{strength(layer)}</span>{/if}
                      </div>
                    {/snippet}
                    {#snippet empty()}<Empty title="No layers" note="RaceMenu has no {AREA_NAMES[tab.area]?.toLowerCase() ?? 'paint'} layers in this load order." />{/snippet}
                  </List>
                {:else}
                  <List bind:this={list} {items} bind:selected={at} rowHeight={78} label={tab?.label ?? ''} key={(control) => control.id} place="racemenu/{tab?.id}" onpick={(control) => (control.kind === 'part' || control.kind === 'tint') && open(control)}>
                    {#snippet row(control, { index, selected })}
                      <ControlRow
                        {control}
                        value={character.values[control.id]}
                        color={character.values[`${control.id}.color`] ?? ''}
                        partName={partName(control)}
                        subset={control.kind === 'part' ? subsetOf(control) : null}
                        mod={partMods[control.id] ?? ''}
                        changed={character.changed(control)}
                        tab={tab?.kind === 'all' || filter.text.trim() ? (control.tabs?.find((id) => id !== 'all') ? tabName(control.tabs.find((id) => id !== 'all')) : 'No tab') : ''}
                        find={filter.text}
                        {selected}
                        onvalue={(value, final) => character.set(control.id, value, final)}
                        oncommit={() => character.commit(control.id)}
                        onpick={() => ((at = index), open(control))}
                        onrestore={() => character.restore(control)}
                      />
                    {/snippet}
                    {#snippet empty()}
                      {#if model.pending}
                        <div class="wait"><Spinner label="Waiting for the mods' sliders" size={64} /></div>
                      {:else if filter.text.trim()}
                        <Empty title="Nothing matches" note="No slider's name holds what was typed." />
                      {:else}
                        <Empty title="Nothing here" note="RaceMenu lists this tab, but nothing in this load order adds to it." />
                      {/if}
                    {/snippet}
                  </List>
                {/if}
              </div>
            </div>
          </Panel>
        </div>

        {#if tab?.kind === 'race' && shownRace}
          <div class="drawer race-card">
            <Panel flush>
              <div class="race">
                <div class="medal"><span class="halo"></span><Art name={sexedRaceArt(shownRace.art, isFemale) ?? 'person'} size={190} glow lit /></div>
                <div class="kicker">{shownRace.id === model.race ? 'Your race' : 'Race'}</div>
                <h2>{shownRace.name}</h2>
                {#if shownRace.description}<p class="about">{shownRace.description}</p>{/if}
                {#if shownRace.id !== model.race}
                  <div class="become"><Button label="Become {shownRace.name}" art={sexedRaceArt(shownRace.art, isFemale) ?? ''} onpick={() => becomeRace(shownRace)} /></div>
                  <p class="warn">The sliders are made again for the new race.</p>
                {/if}
              </div>
            </Panel>
          </div>
        {:else if drawer}
          <div class="drawer">
            <Panel title={drawerControl?.label ?? (drawerLayer ? `${AREA_NAMES[drawerLayer.area] ?? 'Paint'}, ${layerName(drawerLayer)}` : '')} kicker={drawer.kind === 'part' ? 'Choose a part' : drawer.kind === 'color' ? 'Color' : 'Paint layer'} flush>
              {#snippet aside()}<button class="tool" title="Close" onclick={closeDrawer}><Icon name="close" size={18} /></button>{/snippet}
              <div class="body drawn">
                {#if drawer.kind === 'part' && drawerControl}
                  {#key drawerControl.id}
                    <Picker
                      bind:this={drawerPart}
                      items={(character.parts[drawerControl.id] ?? []).map((part, index) => ({ value: index, name: part.name, sub: [part.editorId, part.plugin].filter(Boolean).join('  ·  '), group: part.plugin }))}
                      bind:mod={partMods[drawerControl.id]}
                      bind:query={pickerFilters[`part:${drawerControl.id}`]}
                      bind:modQuery={modFilters[`part:${drawerControl.id}`]}
                      chosen={Math.round(character.values[drawerControl.id])}
                      loading={!character.parts[drawerControl.id]}
                      armed={() => up && !!drawer && !finishing}
                      label="Parts"
                      onpick={(index, final = true) => character.set(drawerControl.id, index, final)}
                      oncommit={() => character.commit(drawerControl.id)}
                    />
                  {/key}
                {:else if drawer.kind === 'color' && drawerControl}
                  <div class="color">
                    <div class="preset">
                      <span>Preset color</span>
                      <span class="figure">{shownValue(drawerControl, character.values[drawerControl.id])} of {Math.round(drawerControl.max - drawerControl.min) + 1}</span>
                    </div>
                    <ColorPicker
                      bind:this={drawerPart}
                      color={character.values[`${drawerControl.id}.color`] ?? '#FF808080'}
                      alpha
                      alphaLabel="Strength"
                      onchange={(argb, final) => character.color(drawerControl.id, argb, final)}
                      oncommit={() => character.commitColor(drawerControl.id)}
                    />
                  </div>
                {:else if drawerLayer}
                  <LayerEditor
                    bind:this={drawerPart}
                    layer={drawerLayer}
                    catalog={character.catalogs[drawerLayer.area] ?? null}
                    bind:query={pickerFilters[`paint:${drawerLayer.area}`]}
                    armed={() => up && !!drawer && !finishing}
                    ontexture={(index, final = true) => character.texture(drawerLayer.id, index, final)}
                    oncolor={(argb, final) => character.color(drawerLayer.id, argb, final)}
                    onglow={(rgb, strength, final) => character.glow(drawerLayer.id, rgb, strength, final)}
                    oncommit={(what) => (what === 'glow' ? character.commitGlow(drawerLayer.id) : what === 'texture' ? character.commitTexture(drawerLayer.id) : character.commitColor(drawerLayer.id))}
                  />
                {/if}
              </div>
            </Panel>
          </div>
        {/if}
      </div>
    {/if}

    <!-- Who the character is, and the way out. -->
    <div class="who">
      <div class="plate">
        <span class="sigil"><Art name={sexedRaceArt(raceOf?.art, isFemale) ?? 'character'} size={64} glow /></span>
        <div class="named">
          <div class="name">{model.name || 'Unnamed'}</div>
          <div class="what">{[raceOf?.name, sexName].filter(Boolean).join('  ·  ')}</div>
        </div>
      </div>
      <div class="done"><Button label="Finish" icon="check" onpick={startFinish} /></div>
    </div>

    {#if mode !== 'sculpt'}
      <div class="switches" role="toolbar" aria-label="The character">
        <button class="turn" title="Turn left" tabindex="-1" onclick={() => game.send(`turn|${-TURN_STEP}`)}><Icon name="left" size={18} /></button>
        {#each switches as one (one.id)}
          <button class="switch" class:on={one.on} aria-pressed={one.on} title={one.title} tabindex="-1" onclick={() => flip(one)}>
            <span class="lamp"></span>{one.label}
          </button>
        {/each}
        {#if character.stage.headTurned}
          <button class="switch on" title="Reset head look (middle-click or double-click)" tabindex="-1" onclick={() => game.send('look|reset')}>
            <span class="lamp"></span>Reset head
          </button>
        {/if}
        <button class="turn" title="Turn right" tabindex="-1" onclick={() => game.send(`turn|${TURN_STEP}`)}><Icon name="right" size={18} /></button>
      </div>
    {/if}

    <div class="foot"><HintBar bound={keys} {hints} /></div>

    <Dialog open={finishing} art="character" kicker={model.newGame ? 'Your story begins' : 'The character'} title="Who are you?" buttons={[{ label: 'Finish' }, { label: 'Back', kind: 'ghost' }]} selected={0} onpick={(to) => finish(to === 0)} width={720}>
      <input class="entry" aria-label="Name" bind:this={field} bind:value={named} maxlength="60" spellcheck="false" />
      {#if refused}
        <p class="refused">{refused === 'name' ? 'A name is needed: type one.' : refused}</p>
      {:else}
        <p class="said">{[raceOf?.name, sexName].filter(Boolean).join('  ·  ')}{character.past.length ? `  ·  ${character.past.length} changes made` : ''}</p>
      {/if}
    </Dialog>
  </Screen>
{/if}

<style>
  /* Where the plates stand and how large they are is the frame's, in full units (--uf); what is in them is in
     --u, at the UI scale. The character stands in the right of the screen and the world there is left bright:
     the shade darkens the left behind the plates and the foot behind the hints. */
  .shade {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      linear-gradient(0deg, rgba(var(--ls-canvas-rgb), .85), rgba(var(--ls-canvas-rgb), 0) calc(var(--uf) * 200)),
      linear-gradient(90deg, rgba(var(--ls-canvas-rgb), .72), rgba(var(--ls-canvas-rgb), .42) 26%, rgba(var(--ls-canvas-rgb), 0) 48%),
      linear-gradient(180deg, rgba(var(--ls-canvas-rgb), .68), rgba(var(--ls-canvas-rgb), .32) calc(var(--uf) * 110), rgba(var(--ls-canvas-rgb), 0) calc(var(--uf) * 220));
    pointer-events: none;
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* The free part of the screen: left-drag moves the head, right-drag turns the body, wheel zooms. */
  .stage {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    cursor: grab;
  }

  .stage.dragging {
    cursor: grabbing;
  }

  .topnav {
    position: absolute;
    top: calc(var(--uf) * 18);
    left: calc(var(--uf) * 44);
    max-width: min(calc(var(--uf) * 1020), calc(100% - var(--uf) * 560));
    z-index: 5;
    animation: ls-fade var(--ls-t4) ease both;
  }

  .panels {
    position: absolute;
    top: calc(var(--uf) * 114);
    bottom: calc(var(--uf) * 96);
    left: calc(var(--uf) * 44);
    display: flex;
    gap: calc(var(--uf) * 18);
    pointer-events: none;
  }

  .panels.drawn {
    gap: calc(var(--uf) * 14);
    pointer-events: auto;
  }

  .panel,
  .drawer {
    display: flex;
    flex-direction: column;
    min-height: 0;
    pointer-events: auto;
  }

  .panel {
    width: calc(var(--uf) * 560);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .panels.drawn .panel {
    width: calc(var(--uf) * 290);
  }

  .drawer {
    width: calc(var(--uf) * 470);
  }

  .panels.drawn .drawer:not(.race-card) {
    width: calc(var(--uf) * 410);
  }

  .panels.drawn .layer {
    padding: 0 calc(var(--u) * 14) 0 calc(var(--u) * 22);
    gap: var(--ls-s2);
  }

  .panels.drawn :global(.control) {
    padding: 0 calc(var(--u) * 14) 0 calc(var(--u) * 22);
  }

  .panels.drawn .panel :global(.tools .tool span) {
    display: none;
  }

  .panels.drawn .panel :global(.tools .tool) {
    padding: 0 calc(var(--u) * 6);
  }

  /* The race's card is as tall as what it says. */
  .race-card {
    align-self: flex-start;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .drawer:not(.race-card) {
    animation: ls-edge-in var(--ls-t3) var(--ls-ease-out) both;
  }

  .panel > :global(.panel),
  .drawer:not(.race-card) > :global(.panel) {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .panel :global(.panel > .body),
  .drawer :global(.panel > .body) {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .body {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .body.drawn {
    padding: var(--ls-s4) var(--ls-s5) var(--ls-s5);
  }

  .find {
    padding: var(--ls-s2) var(--ls-s4) 0;
  }

  .rows {
    position: relative;
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
    margin-top: var(--ls-s2);
  }

  .wait {
    display: flex;
    align-items: center;
    justify-content: center;
    height: 100%;
  }

  .pending {
    display: flex;
    align-items: center;
    gap: var(--ls-s3);
    margin: var(--ls-s2) var(--ls-s5) 0;
    padding: calc(var(--u) * 8) calc(var(--u) * 14);
    font-size: var(--ls-text-small);
    color: var(--ls-ice);
    background: rgba(var(--ls-ice-rgb), .08);
    border: 1px solid rgba(var(--ls-ice-rgb), .25);
    border-radius: var(--ls-radius);
  }

  .pending.quiet {
    color: var(--ls-mute);
    background: none;
    border-color: transparent;
    padding-top: 0;
    padding-bottom: 0;
  }

  .dots {
    display: flex;
    gap: calc(var(--u) * 4);
  }

  .dots span {
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    border-radius: 50%;
    background: var(--ls-ice);
    animation: ls-breathe 1.2s ease-in-out infinite;
  }

  .dots span:nth-child(2) {
    animation-delay: .2s;
  }

  .dots span:nth-child(3) {
    animation-delay: .4s;
  }

  .tools {
    display: flex;
    gap: var(--ls-s1);
  }

  .tool {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 4);
    height: calc(var(--u) * 32);
    margin: 0;
    padding: 0 calc(var(--u) * 10);
    font: inherit;
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    background: none;
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    cursor: pointer;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease;
  }

  .tool:hover:not(:disabled) {
    color: var(--ls-ink);
    border-color: var(--ls-metal);
  }

  .tool:disabled {
    opacity: .35;
    cursor: default;
  }

  /* A paint layer: its colour as a chip, its texture's name, how strong it is. */
  .layer {
    position: relative;
    width: 100%;
    display: flex;
    align-items: center;
    gap: var(--ls-s4);
    height: 100%;
    padding: 0 calc(var(--u) * 22) 0 calc(var(--u) * 34);
    box-sizing: border-box;
  }

  .layer .bead {
    position: absolute;
    top: 50%;
    left: calc(var(--u) * 13);
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin-top: calc(var(--u) * -3.5);
    transform: rotate(45deg) scale(0);
    background: var(--ls-ice);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-ice-rgb), .9);
    transition: transform var(--ls-t2) var(--ls-ease-spring);
  }

  .layer.changed .bead {
    transform: rotate(45deg) scale(1);
  }

  .chip {
    flex: 0 0 auto;
    width: calc(var(--u) * 36);
    height: calc(var(--u) * 36);
    border-radius: 50%;
    border: 1px solid var(--ls-metal);
    box-shadow: 0 0 0 calc(var(--u) * 2) rgba(var(--ls-shadow-rgb), .6);
  }

  .chip.none {
    border-style: dashed;
    border-color: var(--ls-metal-soft);
  }

  .names {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-width: 0;
  }

  .what {
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
  }

  .layer.selected .what {
    color: var(--ls-ink);
  }

  .texture {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .strength {
    font-size: var(--ls-text-small);
    font-variant-numeric: tabular-nums;
    color: var(--ls-ice);
  }

  .color {
    display: flex;
    flex-direction: column;
    gap: var(--ls-s4);
  }

  .preset {
    display: flex;
    justify-content: space-between;
    padding: 0 calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .preset .figure {
    color: var(--ls-ice);
    font-variant-numeric: tabular-nums;
  }

  /* The race's card: its medal, its name and what the game says of it. */
  .race {
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: center;
    padding: calc(var(--u) * 48) calc(var(--u) * 40) calc(var(--u) * 40);
    text-align: center;
    background: radial-gradient(ellipse 70% 40% at 50% 18%, rgba(var(--ls-ice-rgb), .12), rgba(var(--ls-ice-rgb), 0));
  }

  .medal {
    position: relative;
    animation: ls-pop var(--ls-t4) var(--ls-ease-out) both;
  }

  .halo {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 420);
    height: calc(var(--u) * 420);
    margin: calc(var(--u) * -210) 0 0 calc(var(--u) * -210);
    background: radial-gradient(circle closest-side, rgba(var(--ls-ice-rgb), .22), rgba(var(--ls-ice-rgb), 0));
    pointer-events: none;
    animation: ls-breathe 5s ease-in-out infinite;
  }

  .race .kicker {
    margin-top: var(--ls-s4);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
  }

  .race h2 {
    margin: var(--ls-s1) 0 0;
    font-size: var(--ls-text-title);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
  }

  .about {
    margin: var(--ls-s4) 0 0;
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    color: var(--ls-ink-2);
  }

  .become {
    margin-top: var(--ls-s5);
  }

  .warn {
    margin: var(--ls-s3) 0 0;
    font-size: var(--ls-text-caption);
    color: var(--ls-faint);
  }

  /* Who the character is, and Finish, at the top right. */
  .who {
    position: absolute;
    top: calc(var(--uf) * 24);
    right: calc(var(--uf) * 64);
    display: flex;
    align-items: center;
    gap: calc(var(--uf) * 20);
    animation: ls-fade var(--ls-t4) ease both;
  }

  .plate {
    display: flex;
    align-items: center;
    gap: var(--ls-s3);
    text-align: right;
  }

  .named {
    order: -1;
    min-width: 0;
    max-width: calc(var(--uf) * 560);
  }

  .named .name,
  .named .what {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .name {
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .plate .what {
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
    text-shadow: var(--ls-text-shadow);
  }

  /* The stage's switches: lamps on a strip at the foot of the free part. */
  .switches {
    position: absolute;
    bottom: calc(var(--uf) * 96);
    right: calc(var(--uf) * 64);
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 6);
    padding: calc(var(--u) * 6);
    background: var(--ls-plate);
    border: 1px solid var(--ls-hairline);
    border-radius: calc(var(--u) * 24);
    box-shadow: var(--ls-elevation);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) .08s both;
  }

  .switch,
  .turn {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 8);
    height: calc(var(--u) * 36);
    margin: 0;
    padding: 0 calc(var(--u) * 14);
    font: inherit;
    font-size: var(--ls-text-small);
    letter-spacing: var(--ls-track);
    color: var(--ls-mute);
    background: none;
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 18);
    cursor: pointer;
    transition: color var(--ls-t1) ease, background-color var(--ls-t1) ease, border-color var(--ls-t1) ease;
  }

  .turn {
    padding: 0 calc(var(--u) * 9);
  }

  .switch:hover,
  .turn:hover {
    color: var(--ls-ink);
    background: rgba(255, 255, 255, .05);
  }

  .switch.on {
    color: var(--ls-ink);
    border-color: rgba(var(--ls-ice-rgb), .35);
    background: rgba(var(--ls-ice-rgb), .1);
  }

  .lamp {
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    border-radius: 50%;
    background: rgba(255, 255, 255, .18);
    transition: background-color var(--ls-t1) ease, box-shadow var(--ls-t1) ease;
  }

  .on .lamp {
    background: var(--ls-ice);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-ice-rgb), .9);
  }

  /* Presets leaves the character free between its plates and the edge: a drag there still turns it. */
  .mode.presets {
    pointer-events: none;
  }

  .mode {
    position: absolute;
    top: calc(var(--uf) * 114);
    bottom: calc(var(--uf) * 96);
    left: calc(var(--uf) * 44);
    right: calc(var(--uf) * 64);
  }

  .foot {
    position: absolute;
    right: calc(var(--uf) * 64);
    bottom: calc(var(--uf) * 18);
    left: calc(var(--uf) * 44);
  }

  .entry {
    display: block;
    width: 100%;
    margin: 0;
    padding: calc(var(--u) * 10) 0;
    border: 0;
    outline: 0;
    box-sizing: border-box;
    font: inherit;
    font-size: var(--ls-text-heading);
    letter-spacing: inherit;
    text-align: center;
    color: var(--ls-ink);
    background:
      linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0), rgba(var(--ls-ice-rgb), .9) 20%, rgba(var(--ls-ice-rgb), .9) 80%, rgba(var(--ls-ice-rgb), 0)) left bottom / 100% 1px no-repeat,
      linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .05));
  }

  .entry::selection {
    color: var(--ls-ink);
    background: rgba(var(--ls-ice-rgb), .32);
  }

  .said,
  .refused {
    margin: var(--ls-s3) 0 0;
    text-align: center;
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .refused {
    color: var(--ls-loss);
  }
</style>
