// The plugin's side of the character menu (src/surfaces/racemenu/, not written yet), for the harness, and behind
// it RaceMenu's film and skee, which the plugin drives. The contract is docs/contracts/racemenu.md: this is it in
// runnable form.
//
// The scenario's data is what the film and skee hold:
//   model        the model, as the contract has it (show's state, and every 'model' update)
//   catalogs     { <area>: [{ name, texture }] }: every paint catalog, whole (the model has only their sizes)
//   parts        { <control id>: [{ name, editorId, plugin }] }: each part control's list, in the slider's order
//   presets      [{ file, name, modified, details }]: the .jslot files, details what 'preset' answers
//   editor       skee's sculpt editor as 'sculpt' sends it: { width, height, brush, brushes, meshes, history }
//   imports      { <path>: [{ index, name, vertices }] }: the shapes of each .nif that can be imported
//   importFiles  [{ path, name }]
//   late         { tabs, controls }: the model's once the mod sliders arrive, for a model sent pending
//   lateMods     { tabs, controls }: what the 'Mod sliders arrive' event adds
const MOD_DELAY = 600; // after a race or sex change, the mod sliders come back (RaceMenu's timer, then Papyrus)
const LATE_DELAY = 1500; // a menu opened before its mod sliders: they arrive this long after the page is shown

// Where the head is in skee's picture (src/backdrops/head.svg), as fractions of it: a brush meets the mesh in here.
const head = { x: 0.51, y: 0.47, rx: 0.28, ry: 0.34 };

// A tint preset's colour: the race's presets are not in the data, so a ramp the preset's place walks along.
const ramp = ['A0806A', '8C6A5A', 'C2A08A', '6E4E3C', 'D8B8A0', '503828', 'B89070', '7A5A48'];

export default {
  title: 'Character (RaceMenu)',
  page: 'racemenu',
  kind: 'menu',
  pad: 'actions',
  backdrop: 'character',

  start(data, game) {
    const model = data.model ?? {};
    const catalogs = data.catalogs ?? {};
    const parts = data.parts ?? {};
    const presets = data.presets ?? [];
    const imports = data.imports ?? {};
    const importFiles = data.importFiles ?? [];
    const editor = { on: false, width: 768, height: 768, brush: 2, brushes: [], meshes: [], ...data.editor };
    const firstHistory = structuredClone(editor.history ?? { at: -1, limit: 512, items: [] });
    editor.history = structuredClone(firstHistory);
    model.serial ??= 1;

    const timers = new Set();
    let late = data.late ?? null; // the mod sliders still to come
    let whole = null; // after a race or sex change: the tabs and controls the mod sliders come back to
    let lateScheduled = false;
    let lateModsAdded = false;
    let view = null; // where the page leaves room for the head picture
    let stroke = false; // a stroke is under way
    let importing = null; // the .nif read for import
    let cameraRadius = 25;
    let frame = '';
    let turned = 0;
    let turnNote = null;
    let finishing = false;
    let exports = 0;
    let saves = 0;
    let presetsApplied = 0;

    const later = (ms, run) => {
      const timer = setTimeout(() => {
        timers.delete(timer);
        run();
      }, ms);
      timers.add(timer);
    };
    const control = (id) => model.controls?.find((one) => one.id === id);
    const layer = (id) => model.layers?.find((one) => one.id === id);
    const sexWord = () => (model.sex ? 'Female' : 'Male');
    // The part lists are the male ones: for a woman the game lists the female parts of the same names.
    const partsOf = (id) => (parts[id] ?? []).map((one) => (model.sex ? { ...one, name: one.name.replace(/\bMale\b/g, 'Female'), editorId: one.editorId.replace(/Male/g, 'Female') } : one));
    const clamp = (value, min, max) => Math.min(max, Math.max(min, value));

    // Each model sent has a serial of its own.
    function sendModel() {
      model.serial += 1;
      game.update({ model: structuredClone(model) });
    }

    function sculpt() {
      return structuredClone({ on: editor.on, width: editor.width, height: editor.height, brush: editor.brush, brushes: editor.brushes, meshes: editor.meshes, history: editor.history });
    }

    function showHead() {
      if (editor.on && view) game.scene('head', view);
    }

    function release() {
      if (!editor.on) return;
      editor.on = false;
      editor.history = { ...structuredClone(firstHistory), at: -1, items: [] };
      game.scene(null);
    }

    // A control's value as the race's default would leave it.
    function reset(one) {
      if (one.kind === 'sex') return;
      if (one.kind === 'slider') one.value = one.min > 0 ? clamp(1, one.min, one.max) : clamp(0, one.min, one.max);
      else one.value = one.min;
      if (one.kind === 'part') one.part = partsOf(one.id)[one.value]?.name;
      if (one.kind === 'tint') one.color = `#00${ramp[0]}`;
    }

    // The face's mesh is named for the race and sex.
    function renameFace() {
      const race = model.races?.find((one) => one.id === model.race)?.name ?? 'Nord';
      const face = editor.meshes.find((mesh) => /Head/.test(mesh.name) && mesh.index === 0);
      if (face) face.name = `${sexWord()}Head${race.replace(/[^A-Za-z]/g, '')}`;
    }

    // A race or sex change: the film rebuilds its sliders, the mod sliders come back later.
    function rebuild(why) {
      release();
      // The lists the mod sliders come back to: those of a change still under way, or the ones still to come.
      whole ??= late ?? { tabs: model.tabs, controls: model.controls };
      late = null;
      for (const one of whole.controls) reset(one);
      const sex = whole.controls.find((one) => one.kind === 'sex');
      if (sex) sex.value = model.sex;
      model.tabs = whole.tabs.filter((tab) => !tab.mod);
      model.controls = whole.controls.filter((one) => one.source !== 'mod');
      model.pending = true;
      renameFace();
      game.note(`${why}: the film rebuilds its sliders, the mod sliders come back in ${MOD_DELAY} ms`);
      sendModel();
      later(MOD_DELAY, () => {
        if (!modsBack()) return;
        game.note('the mod sliders are back (RSM_Initialized answered)');
        sendModel();
      });
    }

    function modsBack() {
      if (!whole) return false;
      model.tabs = whole.tabs;
      model.controls = whole.controls;
      model.pending = false;
      whole = null;
      return true;
    }

    function arriveLate() {
      if (!late) return false;
      model.tabs = late.tabs;
      model.controls = late.controls;
      model.pending = false;
      late = null;
      game.note('the mod sliders arrive: the film answered RSM_Initialized');
      sendModel();
      return true;
    }

    // A deterministic spread of values: a preset or a race preset moves these.
    function spread(seed, count, filter) {
      const changed = {};
      const chosen = (model.controls ?? []).filter(filter).slice(0, count);
      chosen.forEach((one, at) => {
        const t = Math.sin((seed + 1) * 12.9898 + at * 78.233) * 43758.5453;
        const fraction = t - Math.floor(t);
        const value = one.kind === 'slider' ? Math.round((one.min + fraction * (one.max - one.min)) / one.step) * one.step : Math.round(one.min + fraction * (one.max - one.min));
        one.value = Number(value.toFixed(4));
        if (one.kind === 'part') one.part = partsOf(one.id)[one.value]?.name;
        changed[one.id] = one.value;
        if (one.kind === 'tint') {
          one.color = `#80${ramp[at % ramp.length]}`;
          changed[`${one.id}.color`] = one.color;
        }
      });
      return changed;
    }

    function historySend() {
      game.update({ history: structuredClone(editor.history) });
    }

    function pushHistory(item) {
      const history = editor.history;
      history.items = history.items.slice(0, history.at + 1);
      history.items.push(item);
      while (history.items.length > history.limit) history.items.shift();
      history.at = history.items.length - 1;
      historySend();
    }

    const sculptable = () => editor.meshes.filter((mesh) => mesh.morphable);

    function finish(name) {
      if (finishing) return;
      if (!name.trim()) {
        game.update({ finish: { ok: false, why: 'name' } });
        return;
      }
      finishing = true;
      model.name = name;
      game.messageBox(`Are you sure you want to be ${name}?`, ['Yes', 'No']).then((button) => {
        finishing = false;
        if (button === 0) {
          game.note(`the character is named "${name}" and the menu ends (ConfirmDone)`);
          game.close();
        } else if (button > 0) {
          game.reopen();
        }
      });
    }

    function onCharacter(fields, message) {
      const [what, ...rest] = fields;
      switch (what) {
        case 'set': {
          const [id, text, final] = rest;
          const one = control(id);
          const value = Number(text);
          if (!one || !Number.isFinite(value)) return game.note(`set: no control "${id}"`);
          if (one.kind === 'sex') {
            if (final !== '1' || value === model.sex) return;
            one.value = value;
            model.sex = value;
            return rebuild(`the sex is now ${value ? 'female' : 'male'}`);
          }
          one.value = clamp(value, one.min, one.max);
          if (one.kind === 'part') one.part = partsOf(id)[Math.round(one.value)]?.name;
          if (final !== '1') return;
          if (one.kind === 'tint') {
            // The preset's colour, which the page cannot know.
            one.color = `#${one.value > 0 ? 'A0' : '00'}${ramp[Math.round(one.value) % ramp.length]}`;
            game.update({ values: { [`${id}.color`]: one.color } });
          } else if (id === '0') {
            // The head preset moves the face's sliders.
            const changed = spread(one.value, 12, (c) => c.kind === 'slider' && c.source === 'game' && !c.tabs.includes('body'));
            game.update({ values: changed });
          }
          return;
        }
        case 'color': {
          const [id, color] = rest;
          const target = id.includes(':') ? layer(id) : control(id);
          if (target) target.color = color;
          return;
        }
        case 'glow': {
          const [id, glow, strength] = rest;
          const one = layer(id);
          if (one && one.area !== 'warpaint') Object.assign(one, { glow, glowStrength: clamp(Number(strength) || 0, 0, 25) });
          return;
        }
        case 'texture': {
          const [id, text] = rest;
          const one = layer(id);
          if (!one) return;
          const index = Number(text);
          const texture = catalogs[one.area]?.[index];
          one.texture = texture ? index : -1;
          if (texture) one.textureName = texture.name;
          else delete one.textureName;
          return;
        }
        case 'race': {
          const id = Number(rest[0]);
          if (model.limited) return game.note('race: the menu is limited, the film has no race change');
          if (!model.races?.some((race) => race.id === id) || id === model.race) return;
          model.race = id;
          return rebuild(`the race is now ${model.races.find((race) => race.id === id).name} (ChangeRace)`);
        }
        case 'parts': {
          const id = rest[0];
          return game.update({ parts: { id, items: partsOf(id) } });
        }
        case 'catalog': {
          const area = rest[0];
          return game.update({ catalog: { area, items: structuredClone(catalogs[area] ?? []) } });
        }
        case 'body': {
          const name = message.slice('body|'.length);
          if (model.bodyPresets) model.bodyPresets.current = name;
          return game.note(`OBody applies the preset "${name}" to the character`);
        }
        case 'finish':
          return finish(message.slice('finish|'.length));
      }
    }

    function onPresets(what, message) {
      if (what === 'presets') {
        const items = presets.map(({ file, name, modified }) => ({ file, name, modified })).sort((a, b) => b.modified - a.modified);
        return game.update({ presets: { items } });
      }
      if (what === 'preset') {
        const file = message.slice('preset|'.length);
        const preset = presets.find((one) => one.file === file);
        if (!preset) return game.note(`preset: no file "${file}"`);
        return game.update({ preset: { file, ...structuredClone(preset.details ?? {}) } });
      }
      if (what === 'load') {
        const file = message.slice('load|'.length);
        const preset = presets.find((one) => one.file === file);
        if (!preset) return game.update({ loaded: { file, ok: false, why: 'missing' } });
        release();
        const details = preset.details ?? {};
        const race = model.races?.find((one) => one.name === details.race);
        if (race && !model.limited) model.race = race.id;
        if (details.sex === 0 || details.sex === 1) {
          model.sex = details.sex;
          const sex = control('-1');
          if (sex) sex.value = details.sex;
        }
        spread(++presetsApplied, 40, (one) => one.kind !== 'sex');
        renameFace();
        const missing = (details.mods ?? []).filter((one) => !one.loaded).map((one) => one.name);
        game.note(`the film clears skin overrides and loads "${file}"${missing.length ? `; it needs ${missing.join(', ')}, which the load order lacks: those parts are skipped` : ''}`);
        sendModel();
        return game.update({ loaded: { file, ok: true } });
      }
      if (what === 'save') {
        const [, overwrite] = message.split('|');
        const name = message.split('|').slice(2).join('|');
        const file = `${name}.jslot`;
        if (!name.trim()) return game.update({ saved: { file, ok: false, why: 'name' } });
        const at = presets.findIndex((one) => one.file.toLowerCase() === file.toLowerCase());
        if (at >= 0 && overwrite !== '1') return game.update({ saved: { file, ok: false, why: 'exists' } });
        const newest = presets.reduce((most, one) => Math.max(most, one.modified), 1784000000);
        const race = model.races?.find((one) => one.id === model.race)?.name;
        const saved = {
          file,
          name,
          modified: newest + 60 * ++saves,
          details: {
            race,
            sex: model.sex,
            parts: (model.controls ?? []).filter((one) => one.kind === 'part').map((one) => partsOf(one.id)[one.value]?.editorId ?? ''),
            tints: (model.controls ?? []).filter((one) => one.kind === 'tint').length,
            morphs: (model.controls ?? []).filter((one) => one.kind === 'slider' && one.value !== 0).length,
            sculpt: editor.history.at >= 0,
            mods: [],
          },
        };
        if (at >= 0) presets.splice(at, 1);
        presets.push(saved);
        game.note(`written: Data\\SKSE\\Plugins\\CharGen\\Presets\\${file}`);
        game.update({ saved: { file, ok: true } });
        return onPresets('presets', 'presets');
      }
    }

    function onStage(what, rest) {
      if (what === 'frame') {
        const next = `${rest[0]}|${rest[1]}`;
        if (next !== frame) game.note(`the camera centres the character between ${Math.round(rest[0] * 100)}% and ${Math.round(rest[1] * 100)}% of the screen's width`);
        frame = next;
        return;
      }
      if (what === 'turn') {
        turned += Number(rest[0]) || 0;
        if (!turnNote) {
          turnNote = setTimeout(() => {
            turnNote = null;
            game.note(`the character turns by ${Math.round(turned)}° (SetPlayerRotation)`);
            turned = 0;
          }, 400);
        }
        return;
      }
      const field = { zoom: 'zoomed', light: 'light', undress: 'undressed', freeze: 'frozen', compare: 'compare' }[what];
      if (!model.stage || !(field in model.stage)) return game.note(`${what}: the game cannot do it here`);
      const on = rest[0] === '1';
      if (model.stage[field] === on) return;
      model.stage[field] = on;
      const words = {
        zoomed: on ? 'the camera goes to the face' : 'the camera goes back to the body',
        light: on ? "RaceMenu's light is on" : "RaceMenu's light is off",
        undressed: on ? 'the character is undressed' : 'the character is dressed again',
        frozen: on ? 'the idle animation and blinking stop' : 'the idle animation and blinking start again',
        compare: on ? 'a copy of the character as it was stands beside it' : 'the copy is taken away',
      }[field];
      game.note(words);
      game.update({ stage: structuredClone(model.stage) });
    }

    function onSculpt(what, rest, message) {
      switch (what) {
        case 'sculpt':
          if (rest[0] === '1') {
            if (!model.sculpt?.available) {
              game.note('sculpt: skee has bEnableSculpting off');
              return game.update({ sculpt: sculpt() });
            }
            if (!editor.on) {
              editor.on = true;
              editor.history = structuredClone(firstHistory);
              game.note('skee makes its editor (CreateMorphEditor)');
            }
            showHead();
          } else {
            release();
            game.note('skee releases its editor: the history is lost');
          }
          return game.update({ sculpt: sculpt() });
        case 'view':
          view = { left: Number(rest[0]), top: Number(rest[1]), width: Number(rest[2]), height: Number(rest[3]) };
          return showHead();
        case 'hover':
          return;
        case 'paint': {
          if (!editor.on) return;
          const [step, x, y] = rest;
          if (step === 'begin') {
            const dx = (Number(x) - head.x) / head.rx;
            const dy = (Number(y) - head.y) / head.ry;
            stroke = dx * dx + dy * dy <= 1;
            return game.update({ hit: stroke });
          }
          if (step === 'end' && stroke) {
            stroke = false;
            const brush = editor.brushes.find((one) => one.type === editor.brush);
            const face = editor.meshes.find((mesh) => !mesh.locked) ?? editor.meshes[0];
            const t = Math.sin(editor.history.items.length * 3.7 + editor.brush) * 10000;
            pushHistory({
              brush: editor.brush,
              vertices: 20 + Math.floor((t - Math.floor(t)) * 300),
              mirror: !!brush?.mirror,
              part: face?.name ?? 'face',
              kind: editor.brush < 2 ? 'mask' : 'stroke',
            });
            if (face?.morphable) game.note(`the stroke is written to the game's head (${face.name})`);
          }
          return;
        }
        case 'orbit':
        case 'pan':
          if (rest[0] === 'begin') game.note(what === 'orbit' ? "skee's camera turns round the head" : "skee's camera moves sideways");
          return;
        case 'distance':
          cameraRadius = Math.max(1, cameraRadius + (Number(rest[0]) || 0));
          return game.note(`skee's camera is ${cameraRadius.toFixed(1)} from the head`);
        case 'brush': {
          const type = Number(rest[0]);
          if (editor.brushes.some((one) => one.type === type)) editor.brush = type;
          return;
        }
        case 'brushData': {
          const [type, radius, strength, falloff, mirror] = rest;
          const brush = editor.brushes.find((one) => one.type === Number(type));
          if (!brush) return;
          const set = (property, text) => {
            if (property.max === 0) return;
            property.value = clamp(Number(text), property.min, property.max);
          };
          set(brush.radius, radius);
          set(brush.strength, strength);
          set(brush.falloff, falloff);
          brush.mirror = mirror === '1';
          return;
        }
        case 'mesh': {
          const [index, visible, wireframe, locked] = rest;
          const mesh = editor.meshes.find((one) => one.index === Number(index));
          if (mesh) Object.assign(mesh, { visible: visible === '1', wireframe: wireframe === '1', locked: locked === '1' });
          return;
        }
        case 'history': {
          const at = clamp(Number(rest[0]), -1, editor.history.items.length - 1);
          if (at === editor.history.at) return;
          editor.history.at = at;
          return historySend();
        }
        case 'undo':
          if (editor.history.at < 0) return;
          editor.history.at -= 1;
          return historySend();
        case 'redo':
          if (editor.history.at >= editor.history.items.length - 1) return;
          editor.history.at += 1;
          return historySend();
        case 'clear': {
          if (!editor.on) return;
          const vertices = editor.meshes.filter((mesh) => !mesh.locked).reduce((sum, mesh) => sum + mesh.vertices, 0);
          return pushHistory({ brush: editor.brush, vertices, mirror: false, part: 'all', kind: 'clear' });
        }
        case 'export': {
          if (!model.sculpt?.export) return game.update({ exported: { ok: false, path: '' } });
          exports += 1;
          const name = `Head_2026-07-16_17-12-${String(exports).padStart(2, '0')}`;
          const path = `SKSE\\Plugins\\CharGen\\${name}.nif`;
          if (!importFiles.some((one) => one.path === path)) {
            importFiles.push({ path, name: `${name}.nif` });
            imports[path] = editor.meshes.map(({ name: shape, vertices }, index) => ({ index, name: shape, vertices }));
          }
          game.note(`skee writes Data\\${path} and its .dds`);
          return game.update({ exported: { ok: true, path } });
        }
        case 'importFiles':
          return game.update({ importFiles: structuredClone(importFiles) });
        case 'import': {
          const path = message.slice('import|'.length);
          const shapes = imports[path];
          if (!shapes) return game.update({ importing: { path, shapes: [], meshes: sculptable().map((mesh) => ({ index: mesh.index, match: -1 })) } });
          importing = { path, shapes };
          const meshes = sculptable().map((mesh) => ({ index: mesh.index, match: shapes.find((shape) => shape.vertices === mesh.vertices)?.index ?? -1 }));
          return game.update({ importing: { path, shapes: structuredClone(shapes), meshes } });
        }
        case 'importMatch': {
          if (!importing) return;
          const chosen = rest.map(Number);
          const meshes = sculptable();
          let vertices = 0;
          chosen.forEach((shape, at) => {
            if (shape >= 0 && meshes[at]) vertices += meshes[at].vertices;
          });
          game.note(`skee imports ${importing.path} onto ${chosen.filter((shape) => shape >= 0).length} meshes`);
          importing = null;
          return pushHistory({ brush: editor.brush, vertices, mirror: false, part: meshes[0]?.name ?? 'face', kind: 'import' });
        }
        case 'importCancel':
          importing = null;
          return;
      }
    }

    const character = ['set', 'color', 'glow', 'texture', 'race', 'parts', 'catalog', 'body', 'finish'];
    const presetWords = ['presets', 'preset', 'load', 'save'];
    const stageWords = ['frame', 'turn', 'zoom', 'light', 'undress', 'freeze', 'compare'];

    return {
      state() {
        // A menu opened before its mod sliders: they arrive a little after the page is shown.
        if (late && !lateScheduled) {
          lateScheduled = true;
          later(LATE_DELAY, arriveLate);
        }
        model.serial += 1;
        return structuredClone(model);
      },

      onPage(message) {
        const split = message.split('|');
        const [what, ...rest] = split;
        if (character.includes(what)) return onCharacter(split, message);
        if (presetWords.includes(what)) return onPresets(what, message);
        if (stageWords.includes(what)) return onStage(what, rest);
        return onSculpt(what, rest, message);
      },

      closed() {
        for (const timer of timers) clearTimeout(timer);
        timers.clear();
        clearTimeout(turnNote);
        turnNote = null;
        lateScheduled = false;
        finishing = false;
        modsBack(); // the film finishes the change while the menu is shut
        release();
      },

      events: [
        {
          id: 'modSliders',
          label: 'Mod sliders arrive',
          run() {
            if (arriveLate()) return;
            if (lateModsAdded || !data.lateMods) return game.note('no more mod sliders to come');
            lateModsAdded = true;
            // While a race or sex change is under way they come back with the rest.
            const into = whole ?? model;
            into.tabs.push(...structuredClone(data.lateMods.tabs));
            into.controls.push(...structuredClone(data.lateMods.controls));
            if (!whole) sendModel();
          },
        },
        {
          id: 'racePreset',
          label: 'Race preset applied',
          run() {
            const changed = spread(++presetsApplied + 100, 15, (one) => (one.kind === 'slider' || one.kind === 'tint') && one.source !== 'mod');
            game.update({ values: changed });
          },
        },
        {
          id: 'sliderRange',
          label: "A mod changes a slider's range",
          run() {
            const one = (model.controls ?? []).find((c) => c.source === 'mod' && c.kind === 'slider');
            if (!one) return game.note('no mod slider to change');
            one.max = Number((one.max * 1.5).toFixed(2));
            one.min = Number((one.min - 0.5).toFixed(2));
            game.note(`SetSliderParameters: "${one.label}" now runs ${one.min} to ${one.max}`);
            sendModel();
          },
        },
      ],
    };
  },
};
