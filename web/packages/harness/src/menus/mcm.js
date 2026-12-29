// The plugin's side of the mod configuration menu, for the harness (src/surfaces/mcm). It stands in for the
// plugin and for each mod's script at once: a mod's `menu` in the fixture says what its script builds and does,
// and this builds the pages from it by SkyUI's rules (Page.h), as the plugin does from the real script.
// docs/contracts/mcm.md has every message. Opened from the Journal's Mod Configuration entry; going back
// returns to the Journal.
//
// The scenario's data is the game's state:
//   state   { mods, registering }
//           mods         every mod that has registered a menu: { id, name, file, pages, menu }, in the order they
//                        registered. menu: what its script builds and does (fixtures/build/mcm.mjs):
//                        { pages: { "<page>": { fill, logo?, options: [item] } } }, "" the opening page
//           registering  how many mods have yet to register theirs
//   later   the mods still registering, in the order they finish: the "registered" event adds the next
//   memory  the plugin's store of the options the player changed, in profiles (fixtures/build/mcm.mjs says what
//           it holds); the page is sent what the contract's "The memory" says, worked out from it

// SkyUI's numbers for the option types (Page.h).
const types = { empty: 0, header: 1, text: 2, toggle: 3, slider: 4, menu: 5, color: 6, keymap: 7, input: 8 };

// The plugin's names for SKSE's key codes (src/core/KeyNames.cpp, and Page.cpp for the mouse and the pad).
const keyboard = {
  0x01: 'Escape', 0x02: 'Digit1', 0x03: 'Digit2', 0x04: 'Digit3', 0x05: 'Digit4', 0x06: 'Digit5', 0x07: 'Digit6', 0x08: 'Digit7',
  0x09: 'Digit8', 0x0a: 'Digit9', 0x0b: 'Digit0', 0x0c: 'Minus', 0x0d: 'Equal', 0x0e: 'Backspace', 0x0f: 'Tab', 0x10: 'KeyQ',
  0x11: 'KeyW', 0x12: 'KeyE', 0x13: 'KeyR', 0x14: 'KeyT', 0x15: 'KeyY', 0x16: 'KeyU', 0x17: 'KeyI', 0x18: 'KeyO', 0x19: 'KeyP',
  0x1a: 'BracketLeft', 0x1b: 'BracketRight', 0x1c: 'Enter', 0x1d: 'ControlLeft', 0x1e: 'KeyA', 0x1f: 'KeyS', 0x20: 'KeyD',
  0x21: 'KeyF', 0x22: 'KeyG', 0x23: 'KeyH', 0x24: 'KeyJ', 0x25: 'KeyK', 0x26: 'KeyL', 0x27: 'Semicolon', 0x28: 'Quote',
  0x29: 'Backquote', 0x2a: 'ShiftLeft', 0x2b: 'Backslash', 0x2c: 'KeyZ', 0x2d: 'KeyX', 0x2e: 'KeyC', 0x2f: 'KeyV', 0x30: 'KeyB',
  0x31: 'KeyN', 0x32: 'KeyM', 0x33: 'Comma', 0x34: 'Period', 0x35: 'Slash', 0x36: 'ShiftRight', 0x37: 'NumpadMultiply',
  0x38: 'AltLeft', 0x39: 'Space', 0x3a: 'CapsLock', 0x3b: 'F1', 0x3c: 'F2', 0x3d: 'F3', 0x3e: 'F4', 0x3f: 'F5', 0x40: 'F6',
  0x41: 'F7', 0x42: 'F8', 0x43: 'F9', 0x44: 'F10', 0x45: 'NumLock', 0x46: 'ScrollLock', 0x47: 'Numpad7', 0x48: 'Numpad8',
  0x49: 'Numpad9', 0x4a: 'NumpadSubtract', 0x4b: 'Numpad4', 0x4c: 'Numpad5', 0x4d: 'Numpad6', 0x4e: 'NumpadAdd', 0x4f: 'Numpad1',
  0x50: 'Numpad2', 0x51: 'Numpad3', 0x52: 'Numpad0', 0x53: 'NumpadDecimal', 0x57: 'F11', 0x58: 'F12', 0x9c: 'NumpadEnter',
  0x9d: 'ControlRight', 0xb5: 'NumpadDivide', 0xb8: 'AltRight', 0xc7: 'Home', 0xc8: 'ArrowUp', 0xc9: 'PageUp', 0xcb: 'ArrowLeft',
  0xcd: 'ArrowRight', 0xcf: 'End', 0xd0: 'ArrowDown', 0xd1: 'PageDown', 0xd2: 'Insert', 0xd3: 'Delete',
};
const pad = ['DpadUp', 'DpadDown', 'DpadLeft', 'DpadRight', 'Start', 'Back', 'LeftStick', 'RightStick', 'LB', 'RB', 'A', 'B', 'X', 'Y', 'LT', 'RT'];

export function keyName(code) {
  if (code < 0) return '';
  if (code < 256) return keyboard[code] ?? '';
  if (code < 264) return `Mouse${code - 255}`;
  if (code === 264) return 'WheelUp';
  if (code === 265) return 'WheelDown';
  return pad[code - 266] ?? '';
}

export function keyCode(name) {
  if (!name) return -1;
  const found = Object.entries(keyboard).find(([, n]) => n === name);
  if (found) return Number(found[0]);
  const mouse = /^Mouse(\d)$/.exec(name);
  if (mouse) return 255 + Number(mouse[1]);
  if (name === 'WheelUp') return 264;
  if (name === 'WheelDown') return 265;
  const at = pad.indexOf(name);
  return at >= 0 ? 266 + at : -1;
}

// The game's controls on some keys, for the question a mod asks before it takes one (SkyUI's manager finds
// them through Input.GetMappedControl).
const gameControls = { KeyE: 'Activate', KeyR: 'Ready Weapon', KeyZ: 'Shout', KeyC: 'Toggle POV', Tab: 'Tween Menu', KeyJ: 'Journal', KeyI: 'Quick Inventory', KeyM: 'Quick Map', KeyP: 'Quick Magic', KeyT: 'Wait', KeyW: 'Forward', KeyA: 'Strafe Left', KeyS: 'Back', KeyD: 'Strafe Right', Space: 'Jump' };

const numberOf = (item) => {
  if (item.type === 'toggle') return item.value ? 1 : 0;
  if (item.type === 'slider' || item.type === 'color' || item.type === 'keymap') return Number(item.value) || 0;
  return 0;
};

// An option as the plugin sends it (Page::OptionJson).
function optionJson(index, item) {
  if (!item || item.type === 'empty') return { index, type: 0 };
  const json = { index, type: types[item.type] ?? 0, text: item.text ?? '', value: '', number: numberOf(item), flags: (item.flags ?? 0) | (item.unmap ? 4 : 0) };
  if (item.type === 'slider') json.value = item.format ?? '{0}';
  else if (item.type === 'text' || item.type === 'menu' || item.type === 'input') json.value = String(item.value ?? '');
  if (item.type === 'keymap') json.key = keyName(json.number);
  return json;
}

export default {
  title: 'Mod Configuration',
  page: 'mcm',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const state = { mods: [], registering: 0, ...data.state };
    const later = [...(data.later ?? [])];

    // The mod shown, the page it shows (its name and its places: index to item, the fixture's own objects,
    // so a change to one is kept when the page is built again), the option whose dialog is open and the
    // question waiting for an answer.
    let shown = null;
    let page = null;
    let dialogAt = -1;
    let asked = null;
    let slow = 0; // ms the mod takes over a choice (the "slow" control)
    let stuck = false; // the mod's choices wait for the menu to close, as Fertility Mode+'s on and off do ("stuck")
    let hanging = []; // the places of choices waiting so

    const list = () => ({ mods: state.mods.map(({ id, name, file, pages, star = 0 }) => ({ id, name, file, pages, star })), registering: state.registering, memory: memoryState() });

    // ---- The memory (MCM memory) ----
    // The store: each profile's count of remembered options by mod, the options of mods with no menu in this game,
    // and how many of a mod's a restore cannot put back. A mod's remembered settings themselves are made from its
    // menu the first time they are needed (`settings`), as many as its count: from its last page back, so the
    // options a scenario starts on are not among them. Each may carry why the last restore could not put it back
    // (`failed`). An option changed here is remembered in the active profile: in its place if it is there already.
    const store = data.memory ?? { profile: 'Default', profiles: { Default: { mods: {}, elsewhere: 0, failing: {} } }, last: null, excluded: {} };
    store.excluded ??= {};
    let restoring = null; // { queue: [mod], done, total, restored, failed, timer }
    const pace = store.pace ?? 450;

    const active = () => store.profiles[store.profile];
    const isRegistered = (id) => state.mods.some((m) => m.id === Number(id));
    const lower = (text) => text.toLowerCase();
    const names = () => Object.keys(store.profiles).sort((a, b) => (lower(a) < lower(b) ? -1 : lower(a) > lower(b) ? 1 : 0));

    // What the plugin keeps of an option (Memory::Setting), as `remembered` sends it.
    const keeps = new Set(['toggle', 'slider', 'menu', 'color', 'keymap', 'input', 'text']);
    function settingOf(pageName, item) {
      const number = numberOf(item);
      const text = item.type === 'text' || item.type === 'menu' || item.type === 'input' ? String(item.value ?? '') : '';
      return { page: pageName, label: item.text ?? '', type: item.type, number, text, key: item.type === 'keymap' ? keyName(number) : '', failed: null };
    }
    const sameOption = (a, b) => a.page.toLowerCase() === b.page.toLowerCase() && a.type === b.type && a.label === b.label;

    // Why a restore could not put a setting back, in turn (Recall.cpp's reasons).
    const whys = ['the option is not on its page', 'the mod did not take the value', 'the option is disabled', 'the mod did not answer'];

    function settingsOf(profile, id) {
      profile.settings ??= {};
      if (!profile.settings[id]) {
        const mod = [...state.mods, ...later].find((m) => m.id === Number(id));
        const want = profile.mods[id] ?? 0;
        const made = [];
        const pages = Object.entries(mod?.menu?.pages ?? {}).reverse();
        for (const [name, def] of pages) {
          for (const item of def.options ?? []) {
            if (made.length >= want) break;
            if (keeps.has(item.type) && item.text && !(item.type === 'text' && !item.cycle?.length)) made.push(settingOf(name, item));
          }
        }
        while (made.length < want) made.push({ page: '', label: `Setting ${made.length + 1}`, type: 'toggle', number: 1, text: '', key: '', failed: null });
        profile.settings[id] = made;
      }
      return profile.settings[id];
    }

    // The last restore of the mod could not put back its last `failing` settings.
    function markFailed(profile, id) {
      const settings = settingsOf(profile, id);
      for (const s of settings) s.failed = null;
      const failing = Math.min(profile.failing?.[id] ?? 0, settings.length);
      settings.slice(settings.length - failing).forEach((s, i) => (s.failed = whys[i % whys.length]));
      return failing;
    }

    function failedCounts(profile) {
      const counts = {};
      for (const [id, settings] of Object.entries(profile.settings ?? {})) {
        const n = settings.filter((s) => s.failed).length;
        if (n && isRegistered(id)) counts[id] = n;
      }
      return counts;
    }

    function memoryState() {
      const profile = active();
      const counts = Object.entries(profile.mods);
      const excluded = Object.fromEntries(Object.entries(store.excluded ?? {}).filter(([id, kind]) => kind && isRegistered(id)));
      return {
        profile: store.profile,
        profiles: names(),
        settings: counts.reduce((sum, [, n]) => sum + n, 0) + (profile.elsewhere ?? 0),
        mods: Object.fromEntries(counts.filter(([id, n]) => n > 0 && isRegistered(id))),
        restoring: restoring && { done: restoring.done, total: restoring.total, mod: restoring.queue[0]?.name ?? '' },
        last: store.last ?? null,
        failed: failedCounts(profile),
        excluded,
        autoRestore: store.autoRestore ?? 'both',
      };
    }

    const tellMemory = () => game.update({ memory: memoryState() });
    const tellRemembered = (id) => game.update({ remembered: { id: Number(id), settings: active().mods[id] ? settingsOf(active(), id).map((s) => ({ ...s })) : [] } });

    // The player changed an option of the mod shown: the active profile remembers it, in its place if it is there.
    function remember(index) {
      if (!shown || !page || store.excluded?.[shown.id]) return;
      const item = page.places.get(index);
      if (!item || !keeps.has(item.type)) return;
      const profile = active();
      const settings = settingsOf(profile, shown.id);
      const setting = settingOf(page.name, item);
      const at = settings.findIndex((s) => sameOption(s, setting));
      if (at >= 0) settings[at] = setting;
      else settings.push(setting);
      profile.mods[shown.id] = settings.length;
      tellMemory();
    }

    // The scenario starts after a restore that could not put some settings back.
    if (store.failedBefore) {
      delete store.failedBefore;
      for (const id of Object.keys(active().failing ?? {})) if (active().mods[id]) markFailed(active(), id);
    }

    // A restore: the mods one after another, a step of `pace` each, then what it did. It goes on while the menu
    // is closed, as the plugin's does.
    function restore(ids) {
      if (restoring) return game.note('a restore is under way already');
      const profile = active();
      const queue = state.mods.filter((m) => (ids ? ids.includes(m.id) : true) && profile.mods[m.id] > 0 && !store.excluded?.[m.id]);
      if (!queue.length) return game.note(`${store.profile} holds nothing of ${ids ? 'that mod' : 'the mods registered'}`);
      restoring = { queue, done: 0, total: queue.length, restored: 0, failed: 0, timer: 0 };
      tellMemory();
      restoring.timer = setTimeout(step, pace);
    }

    function step() {
      if (!restoring) return;
      const profile = active();
      const mod = restoring.queue.shift();
      const count = profile.mods[mod.id] ?? 0;
      const failed = markFailed(profile, mod.id);
      restoring.failed += failed;
      restoring.restored += count - failed;
      restoring.done += 1;
      if (restoring.queue.length) {
        tellMemory();
        restoring.timer = setTimeout(step, pace);
        return;
      }
      store.last = { restored: restoring.restored, failed: restoring.failed, mods: restoring.total };
      restoring = null;
      tellMemory();
    }

    // memoryProfile's names: 1 to 40 characters, none of <>:"/\|?*.
    const goodName = (name) => name.length >= 1 && name.length <= 40 && !/[<>:"/\\|?*]/.test(name);

    function onMemory(what, arg) {
      if (what === 'memoryRestore') return restore(arg === '' ? null : [Number(arg)]);
      if (what === 'memoryForget') {
        const profile = active();
        delete profile.mods[arg];
        delete profile.failing?.[arg];
        delete profile.settings?.[arg];
        return tellMemory();
      }
      if (what === 'memorySettings') return tellRemembered(arg);
      if (what === 'memoryForgetSetting') {
        const [id, n] = arg.split('|');
        const profile = active();
        const settings = profile.mods[id] ? settingsOf(profile, id) : [];
        if (!settings[Number(n)]) return game.note(`${store.profile} has no setting ${n} of the mod ${id}`);
        const [gone] = settings.splice(Number(n), 1);
        if (gone.failed && profile.failing?.[id]) profile.failing[id] -= 1;
        if (settings.length) profile.mods[id] = settings.length;
        else {
          delete profile.mods[id];
          delete profile.settings[id];
        }
        tellMemory();
        return tellRemembered(id);
      }
      if (what === 'memoryClear') {
        const profile = active();
        Object.assign(profile, { mods: {}, elsewhere: 0, failing: {}, settings: {} });
        return tellMemory();
      }
      if (what === 'memoryProfile') {
        if (!goodName(arg)) return game.note(`"${arg}" is no name for a profile`);
        store.profiles[arg] ??= { mods: {}, elsewhere: 0, failing: {} };
        store.profile = arg;
        return tellMemory();
      }
      if (what === 'memoryExclude') {
        store.excluded[arg] = 'user';
        delete active().failing?.[arg];
        for (const s of active().settings?.[arg] ?? []) s.failed = null;
        return tellMemory();
      }
      if (what === 'memoryInclude') {
        delete store.excluded[arg];
        return tellMemory();
      }
      if (what === 'memoryDelete') {
        if (arg === 'Default' || !store.profiles[arg]) return game.note(`the profile "${arg}" cannot be deleted`);
        delete store.profiles[arg];
        if (store.profile === arg) store.profile = 'Default';
        return tellMemory();
      }
    }

    // A new game: the plugin began restoring before the menu was opened.
    if (store.restore) {
      delete store.restore;
      restore(null);
    }

    // SkyUI's placement (Page::Add): the cursor starts at 0, moves by 1 left to right or by 2 top to bottom,
    // and stops at 128.
    function build(mod, name) {
      const def = mod.menu?.pages?.[name] ?? { options: [] };
      const places = new Map();
      let cursor = 0;
      const fill = def.fill === 'top' ? 2 : 1;
      for (const item of def.options ?? []) {
        if ('at' in item) {
          if (item.at < 128) cursor = item.at;
          continue;
        }
        if (cursor < 0 || cursor >= 128) continue;
        places.set(cursor, item);
        cursor += fill;
        if (cursor >= 128) cursor = -1;
      }
      const index = name === '' ? -1 : mod.pages.indexOf(name);
      page = { name, number: index + 1, places, logo: def.logo };
      const last = Math.max(-1, ...places.keys());
      const options = Array.from({ length: last + 1 }, (_, i) => optionJson(i, places.get(i)));
      const json = { name, number: page.number, title: name || mod.name, options };
      if (def.logo) json.content = { source: def.logo.source, url: def.logo.url ?? null, width: def.logo.width ?? 0, height: def.logo.height ?? 0, x: 0, y: 0 };
      game.update({ page: json });
    }

    const tellOptions = (...indices) => game.update({ options: indices.map((i) => optionJson(i, page.places.get(i))) });

    // What a choice does once it is decided on (after a question, when it has one). True when the mod builds its
    // page again (ForcePageReset).
    function act(index) {
      const item = page.places.get(index);
      if (!item) return false;
      if (item.type === 'toggle') {
        item.value = !item.value;
        tellOptions(index);
        remember(index);
      } else if (item.cycle?.length) {
        const at = item.cycle.indexOf(item.value);
        item.value = item.cycle[(at + 1) % item.cycle.length];
        tellOptions(index);
        remember(index);
      } else if (item.reset) {
        build(shown, page.name);
        return true;
      } else {
        game.note(`${shown.name}: "${item.text}" chosen`);
      }
    }

    function onPage(message) {
      const [what, ...rest] = message.split('|');
      const arg = rest.join('|');
      if (what === 'open') {
        if (restoring) return game.note('a restore is under way: no mod is opened');
        const mod = state.mods.find((m) => m.id === Number(arg));
        if (!mod) return game.note(`no mod has the id ${arg}`);
        shown = mod;
        game.update({ config: { id: mod.id, name: mod.name, pages: mod.pages } });
        build(mod, '');
        return;
      }
      if (what === 'back') {
        shown = null;
        game.note('the Journal comes back, on its System tab');
        return game.close();
      }
      if (what === 'star') {
        const mod = state.mods.find((m) => m.id === Number(rest[0]));
        if (!mod) return game.note(`no mod has the id ${rest[0]}`);
        const tier = Number(rest[1]);
        mod.star = tier >= 1 && tier <= 3 ? tier : 0;
        game.update(list());
        return;
      }
      if (what === 'message') {
        const yes = arg === '1';
        const then = asked;
        asked = null;
        then?.(yes);
        return;
      }
      if (!shown) return;
      if (what === 'leave') {
        shown = null;
        page = null;
        return;
      }
      if (what === 'page') {
        const index = Number(arg);
        return build(shown, index >= 0 ? (shown.pages[index] ?? '') : '');
      }
      const index = Number(rest[0]);
      const item = page?.places.get(index);
      if (what === 'highlight') return game.update({ info: { index, text: item?.info ?? '' } });
      if (!item) return;
      if (what === 'select') {
        // The plugin says when the mod's SelectOption has returned, and whether it asked for its page again.
        const done = (rebuild) => game.update({ selected: { index, rebuild } });
        if (item.ask) {
          asked = (yes) => done(yes && act(index));
          return game.update({ message: { text: item.ask, accept: 'Yes', cancel: 'No' } });
        }
        if (slow) return setTimeout(() => done(act(index)), slow);
        if (stuck) {
          // The mod has set its value, but shows it only when its page is built again, and has not returned.
          if (item.type === 'toggle') item.value = !item.value;
          hanging.push(index);
          return;
        }
        return done(act(index));
      }
      if (what === 'default') {
        if ('default' in item) {
          item.value = item.type === 'menu' ? (item.options?.[item.default] ?? item.value) : item.default;
          tellOptions(index);
          remember(index);
        }
        return;
      }
      if (what === 'slider') {
        dialogAt = index;
        return game.update({ dialog: { kind: 'slider', index, start: item.value, default: item.default ?? item.value, min: item.min ?? 0, max: item.max ?? 100, interval: item.interval ?? 1 } });
      }
      if (what === 'menu') {
        dialogAt = index;
        return game.update({ dialog: { kind: 'menu', index, options: item.options ?? [], start: (item.options ?? []).indexOf(item.value), default: item.default ?? -1 } });
      }
      if (what === 'color') {
        dialogAt = index;
        return game.update({ dialog: { kind: 'color', index, start: item.value, default: item.default ?? -1 } });
      }
      if (what === 'input') {
        dialogAt = index;
        return game.update({ dialog: { kind: 'input', index, text: String(item.value ?? '') } });
      }
      if (what === 'keymap') {
        const name = rest[1] === 'none' ? '' : rest[1];
        const code = keyCode(name);
        const take = () => {
          item.value = code;
          tellOptions(index);
          remember(index);
        };
        const control = gameControls[name];
        if (control) {
          // What a mod does with the conflict it is told of: asks, as most do.
          asked = (yes) => yes && take();
          return game.update({ message: { text: `This key is already mapped to:\n"${control}" (Skyrim)\n\nAre you sure you want to continue?`, accept: 'Yes', cancel: 'No' } });
        }
        return take();
      }
    }

    // The dialogs' answers come without the option's place: the plugin keeps the one whose dialog is open.
    function onAccept(what, arg) {
      const item = page?.places.get(dialogAt);
      if (!item) return;
      if (what === 'sliderAccept') item.value = Number(arg);
      else if (what === 'menuAccept') item.value = item.options?.[Number(arg)] ?? item.value;
      else if (what === 'colorAccept') item.value = Number(arg);
      else if (what === 'inputAccept') item.value = arg;
      tellOptions(dialogAt);
      remember(dialogAt);
    }

    function registered() {
      const next = later.shift();
      if (!next) return game.note('no mod is still registering');
      state.mods = [...state.mods, next];
      state.registering = Math.max(0, state.registering - 1);
      game.update(list());
    }

    return {
      state: list,

      onPage(message) {
        const [what] = message.split('|');
        if (what.startsWith('memory')) return onMemory(what, message.slice(what.length + 1));
        if (what.endsWith('Accept')) return onAccept(what, message.slice(what.length + 1));
        onPage(message);
      },

      closed() {
        shown = null;
        page = null;
      },

      events: [
        { id: 'registered', label: 'A mod finishes registering', run: registered },
        {
          id: 'allRegistered',
          label: 'Every mod finishes registering',
          run: () => {
            while (later.length) registered();
          },
        },
        {
          id: 'panelOpen',
          label: "A mod opens its own menu through SkyUI's panel (NL_MCM's hotkey)",
          run: () => {
            const mod = state.mods.at(-1);
            if (!mod || shown?.id === mod.id) return game.note('that mod is shown already');
            shown = mod;
            game.update({ opened: mod.id });
            game.update({ config: { id: mod.id, name: mod.name, pages: mod.pages } });
            build(mod, '');
          },
        },
        {
          id: 'panelList',
          label: "The mod shown goes back to the list through SkyUI's panel (NL_MCM's CloseMCM)",
          run: () => {
            if (!shown) return game.note('no mod is shown');
            game.note(`${shown.name}: CloseConfig`);
            shown = null;
            page = null;
            game.update({ list: true });
          },
        },
        {
          id: 'newGame',
          label: 'A new game: the plugin restores the active profile by itself',
          run: () => restore(null),
        },
        {
          id: 'restoreEnd',
          label: 'The restore under way runs to its end at once',
          run: () => {
            if (!restoring) return game.note('no restore is under way');
            clearTimeout(restoring.timer);
            while (restoring) step();
          },
        },
        {
          id: 'slow',
          label: 'The mod takes 1 s over each choice, as Fertility Mode+ does going through its actors (again: quick)',
          run: () => {
            slow = slow ? 0 : 1000;
            game.note(slow ? 'the mod is slow' : 'the mod is quick');
          },
        },
        {
          id: 'stuck',
          label: "The mod's choices wait for the menu to close, as Fertility Mode+ turned on or off does (again: they answer)",
          run: () => {
            stuck = !stuck;
            if (!stuck) {
              for (const index of hanging.splice(0)) game.update({ selected: { index, rebuild: true } });
              if (shown && page) build(shown, page.name);
            }
            game.note(stuck ? 'the mod waits for the menu to close' : 'the mod answers');
          },
        },
        {
          id: 'reset',
          label: 'The mod shown builds its page again (ForcePageReset)',
          run: () => (shown && page ? build(shown, page.name) : game.note('no mod is shown')),
        },
      ],
    };
  },
};
