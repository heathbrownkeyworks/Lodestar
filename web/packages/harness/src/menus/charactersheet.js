// The plugin's side of Skyrim Character Sheet's two full-screen menus, ShowStats and ShowFactions, for the harness:
// what Lodestar reads back of the mod's movies and sends the page, and what it does for the page's answers
// (docs/contracts/charactersheet.md, docs/design/12-character-sheet.md; src/surfaces/charactersheet/Model.cpp does
// the same conversion).
//
// The scenario's data is what the plugin holds, the movies' contents, not what the page is sent:
//   open      the menu the game has open to begin with: 'stats' (ShowStats) or 'factions' (ShowFactions)
//   input     the mod's open and close key combinations (SkyrimCharacterSheet_Input.json), as scan codes:
//             { open: [[22]], close: [[22]] }
//   stats     ShowStats's movie: { headers: { player, defence, attack, magic, warrior, thief }, facts: { name,
//             level, race, perks, beast, xp: [label, value] }, lists: { player, defence, ... : [{ displayName,
//             displayValue, iconKey }] } }; a field the mod wrote nothing in is '' and [ '', '' ]
//   factions  ShowFactions's movie: { headers: { faction, thane, champion }, lists: { faction, thane, champion } }

// DirectInput scan codes to the browser's key names, for the keys a player is likely to give the mod. The plugin's is
// Core::KeyName.
const scanCodes = {
  1: 'Escape', 15: 'Tab', 28: 'Enter', 29: 'ControlLeft', 42: 'ShiftLeft', 54: 'ShiftRight', 56: 'AltLeft', 57: 'Space', 157: 'ControlRight', 184: 'AltRight',
  16: 'KeyQ', 17: 'KeyW', 18: 'KeyE', 19: 'KeyR', 20: 'KeyT', 21: 'KeyY', 22: 'KeyU', 23: 'KeyI', 24: 'KeyO', 25: 'KeyP',
  30: 'KeyA', 31: 'KeyS', 32: 'KeyD', 33: 'KeyF', 34: 'KeyG', 35: 'KeyH', 36: 'KeyJ', 37: 'KeyK', 38: 'KeyL',
  44: 'KeyZ', 45: 'KeyX', 46: 'KeyC', 47: 'KeyV', 48: 'KeyB', 49: 'KeyN', 50: 'KeyM',
  2: 'Digit1', 3: 'Digit2', 4: 'Digit3', 5: 'Digit4', 6: 'Digit5', 7: 'Digit6', 8: 'Digit7', 9: 'Digit8', 10: 'Digit9', 11: 'Digit0',
  59: 'F1', 60: 'F2', 61: 'F3', 62: 'F4', 63: 'F5', 64: 'F6', 65: 'F7', 66: 'F8', 67: 'F9', 68: 'F10', 87: 'F11', 88: 'F12',
  200: 'ArrowUp', 208: 'ArrowDown', 203: 'ArrowLeft', 205: 'ArrowRight',
};

// A combination of scan codes as key names; null for one with a key that has no name (a pad or mouse button: 256
// and up).
const comboOf = (codes) => {
  const names = (codes ?? []).map((code) => scanCodes[code]);
  return names.length && names.every(Boolean) ? names : null;
};

const text = (value) => (typeof value === 'string' ? value : '');

// A movie's list as rows: an element with no name and no value is left out; a field that is missing is ''.
const rowsOf = (list) =>
  (Array.isArray(list) ? list : [])
    .map((e) => ({ name: text(e?.displayName), value: text(e?.displayValue), icon: text(e?.iconKey) }))
    .filter((row) => row.name || row.value);

// The columns in the movie's order; one with no rows and no heading is left out.
function columnsOf(ids, headers, lists) {
  return ids
    .map((id) => ({ id, title: text(headers?.[id]), rows: rowsOf(lists?.[id]) }))
    .filter((col) => col.rows.length || col.title);
}

const kStats = ['player', 'defence', 'attack', 'magic', 'warrior', 'thief'];
const kFactions = ['faction', 'thane', 'champion'];
const kFacts = ['name', 'level', 'race', 'perks', 'beast', 'xp'];

export default {
  title: 'Skyrim Character Sheet',
  page: 'charactersheet',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    let screen = data.open === 'factions' ? 'factions' : 'stats';
    let serial = 0;
    // The open and close combinations, each once.
    const closeKeys = [...(data.input?.open ?? []), ...(data.input?.close ?? [])]
      .map(comboOf)
      .filter((combo, at, all) => combo && all.findIndex((other) => other?.join('+') === combo.join('+')) === at);

    // What the page is sent for the menu that is open: Model.cpp's State.
    function state() {
      serial += 1;
      const stats = screen === 'stats';
      const facts = stats
        ? kFacts
            .map((id) => ({ id, name: text(data.stats?.facts?.[id]?.[0]), value: text(data.stats?.facts?.[id]?.[1]) }))
            .filter((fact) => fact.name || fact.value)
        : [];
      return {
        serial,
        screen,
        closeKeys,
        facts,
        columns: stats
          ? columnsOf(kStats, data.stats?.headers, data.stats?.lists)
          : columnsOf(kFactions, data.factions?.headers, data.factions?.lists),
      };
    }

    return {
      state() {
        game.note(`${screen === 'stats' ? 'ShowStats' : 'ShowFactions'} opens: its movie is hidden and read back, Lodestar's own menu opens, the page comes up`);
        return state();
      },

      onPage(text) {
        const [kind, at, target] = text.split('|');
        if (kind !== 'screen') return game.note(`not understood: ${text}`);
        if (Number(at) !== serial) return game.note(`screen ${target} for serial ${at}: not the latest (${serial}), ignored`);
        if (target === screen || !['stats', 'factions'].includes(target)) return game.note(`screen ${target}: already shown or unknown, ignored`);
        const callback = screen === 'stats' ? 'NextMenu' : 'PrevMenu';
        game.note(`the movie's ${callback}: the mod closes ${screen === 'stats' ? 'ShowStats' : 'ShowFactions'} and opens ${target === 'stats' ? 'ShowStats' : 'ShowFactions'}`);
        // The mod sends its two UI messages one after the other; the plugin reads the new menu two frames on.
        setTimeout(() => {
          screen = target;
          game.update(state());
        }, 250);
      },

      // The shell's `close` (the stage ends the menu itself) is, in the plugin, the movie's CloseMenu on the
      // menu that is open, with Lodestar's own menu closing after it.
      closed() {
        game.note(`the movie's CloseMenu was called on ${screen === 'stats' ? 'ShowStats' : 'ShowFactions'}: the mod closed it`);
      },

      events: [
        {
          id: 'surfaceOff',
          label: "Lodestar's Character Sheet setting is switched off with the sheet up",
          run() {
            game.note("the surface is off: the page goes, and the mod's own movie comes into view");
            game.close();
          },
        },
      ],
    };
  },
};
