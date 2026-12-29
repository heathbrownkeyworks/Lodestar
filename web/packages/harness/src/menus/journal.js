// The plugin's side of the Journal (src/surfaces/journal), for the harness: the frame (Journal.cpp), the three
// tabs (Quests.cpp, Stats.cpp, System.cpp with Saves.cpp) and the system tab's pages (Settings.cpp,
// LodestarSettings.cpp, Controls.cpp, Help.cpp). The page sends "tab|<0 to 2>" and "<tab>|<anything>"; every answer is an update
// with "tab", and the system tab's with "menu" too. docs/contracts/journal.md has every message.
//
// The scenario's data is the game's state, not the page's:
//   tab, tabsDisabled, closeKeys   what the game opens the Journal with (the tab it was closed on)
//   translations                   the game's text for a "$" key, where the plugin has the game translate one
//   player    { name, level, progress, date } for the stats tab's foot, and for a save made here
//             { raceName, location, cell, played (minutes), character (8 hex digits) }
//   quests    { showOnMap, miscShown, kept: { formID, instance }, list, misc, waiting }
//             list     the quests in the game's order: { text, formID, instance, active, completed, type,
//                      description, objectives: [{ text, completed, failed, questTargetID, hidden }] }; an
//                      objective marked "hidden" has yet to be given
//             misc     the miscellaneous objectives, each a quest of its own: { text, formID, instance, active,
//                      completed, failed, questTargetID }
//             waiting  quests that have yet to start, for the game event
//   stats     { categories: [{ text, stats: [{ text, value }] }] }, the game's six
//   system    { shut: { save, load, settings, controls, quit }, own: { saves, settings, controls, help }, mcm,
//               onPC, batch, clock, allRow, saves, settings, controls, help }
//             saves     the engine's saves, newest first: { file, text, fileNum, read, warning, shot }. "file"
//                       is the file's name, which says whose the save is; "read" is what the game writes to a
//                       row once it has read the save ({ name, raceName, level, playTime, dateString }, or
//                       { corrupt } or { obsolete }); "warning" a message the game asks before it may be loaded
//             settings  [{ text, entries }] for Gameplay, Display and Audio, an entry as the game leaves it in
//                       the movie's list: { text, movieType, value, options, disabled, defaultVal, ID }, and
//                       "asks", a message the game opens before it takes a change
//             controls  { device, keyboard, gamepad, reserved }: the bindings the game lists for each device,
//                       { text, name, buttonName, sortIndex, fixed, defaultButton }, and the buttons it takes
//                       for no action
//             help      { topics: [{ index, text, title, body }], buttons }: "body" as the movie's text field
//                       holds it, a control in square brackets; "buttons" for controls no binding is listed of
//             lodestar  the Lodestar Settings page's panel, as SettingsStore::Panel gives it: [{ section, title,
//                       fields: [{ key, label, value, min, max, step, unit, choices }] }]

import { fromName, local, picture } from '../fake/saves.js';

const tabNames = ['quests', 'stats', 'system'];
const none = -1; // no quest is selected
const everyCharacter = 4294967295; // the flags, and the id, of "every character's saves"
const newSave = '$[NEW SAVE]'; // the text of the row the movie puts first in a list to save in
const kindNames = ['slider', 'steps', 'check']; // a setting's control, by the movie's number for it

// Every plain value (text, number, yes or no) of an object the game hands a movie (core/GfxJson.h).
function plain(object, without = []) {
  const values = {};
  for (const [name, value] of Object.entries(object ?? {})) {
    if (['string', 'number', 'boolean'].includes(typeof value) && !without.includes(name)) values[name] = value;
  }
  return values;
}

const number = (value, otherwise) => (typeof value === 'number' ? value : otherwise);

// A yes or no of the game's, taken as the movie takes it: anything but false and 0 is yes.
const truth = (value) => (typeof value === 'boolean' ? value : typeof value === 'number' && value !== 0);

// The number a text starts with, as std::from_chars reads one. null when it starts with none.
const leading = (text) => {
  const digits = /^-?\d+/.exec(text ?? '');
  return digits ? Number(digits[0]) : null;
};

// The whole of a text as a row's number, or as a value. null when it is not one.
const whole = (text) => (/^\d+$/.test(text ?? '') ? Number(text) : null);
const decimal = (text) => (/^-?(\d+\.?\d*|\.\d+)(e[-+]?\d+)?$/i.test(text ?? '') ? Number(text) : null);

// Whether a save named so can be a row's, by the row's "fileNum" (Saves.h, Fits).
function fits(named, row) {
  if (!('fileNum' in row)) return false;
  if (typeof row.fileNum === 'number') return named.kind !== 'auto' && row.fileNum === named.number;
  return typeof row.fileNum === 'string' && named.kind === (row.fileNum === 'AUTO' ? 'auto' : 'quick');
}

// The minutes in a time played as the game writes it, "hhh.mm.ss" (Saves.h, Minutes).
function minutesOf(played) {
  const parts = /^(\d+)\.(\d+)\./.exec(played ?? '');
  return parts ? Number(parts[1]) * 60 + Number(parts[2]) : null;
}

// A minute after "YYYYMMDDhhmmss".
function minuteAfter(made) {
  const [, y, mo, d, h, mi, s] = /^(\d{4})(\d\d)(\d\d)(\d\d)(\d\d)(\d\d)$/.exec(made).map(Number);
  return new Date(Date.UTC(y, mo - 1, d, h, mi + 1, s)).toISOString().replace(/\D/g, '').slice(0, 14);
}

// The game's name for a key the harness read, as its control map has the names.
const keyNames = {
  ShiftLeft: 'L-Shift', ShiftRight: 'R-Shift', ControlLeft: 'L-Ctrl', ControlRight: 'R-Ctrl', AltLeft: 'L-Alt', AltRight: 'R-Alt',
  Escape: 'Esc', Backquote: 'Tilde', Minus: 'Minus', Equal: 'Equals', BracketLeft: 'Bracketleft', BracketRight: 'Bracketright',
  Semicolon: 'Semicolon', Quote: 'Apostrophe', Comma: 'Comma', Period: 'Period', Slash: 'Slash', Backslash: 'Backslash',
  ArrowUp: 'Up', ArrowDown: 'Down', ArrowLeft: 'Left', ArrowRight: 'Right', PageUp: 'PgUp', PageDown: 'PgDown',
};
const keyName = (code) => keyNames[code] ?? code.replace(/^(Key|Digit)/, '').replace(/^Numpad/, 'NumPad');

// And for a button of the pad.
const padNames = {
  south: '360_A', east: '360_B', west: '360_X', north: '360_Y', leftShoulder: '360_LB', rightShoulder: '360_RB',
  leftTrigger: '360_LT', rightTrigger: '360_RT', back: '360_Back', start: '360_Start', leftThumb: '360_LS', rightThumb: '360_RS',
  dpadUp: '360_DPAD_UP', dpadDown: '360_DPAD_DOWN', dpadLeft: '360_DPAD_LEFT', dpadRight: '360_DPAD_RIGHT',
};

export default {
  title: 'Journal',
  page: 'journal',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const player = data.player ?? {};
    const translations = data.translations ?? {};
    const timers = new Set();

    let built = false; // a Journal is open: the page that comes up again is the same Journal's
    let tab = 0; // the tab the page is on
    let closedOn = null; // the tab the game closed the Journal on itself
    let menus = 0; // counts the Journals built

    // What the game does a moment later, or on another thread: the answer comes after the call has returned.
    function later(what, ms = 0) {
      const timer = setTimeout(() => {
        timers.delete(timer);
        what();
      }, ms);
      timers.add(timer);
      return timer;
    }

    // Tell (Journal.cpp): to the page's part for a tab. Dropped when the page is not up.
    const tell = (name, message) => later(() => game.update({ ...message, tab: name }));

    // What a text field of the movie makes of a key ("$Help"): the player's language, or the key without its
    // "$". Any other text as it is.
    const shown = (text) => (text.startsWith('$') ? (translations[text] ?? text.slice(1)) : text);

    // The game closes the Journal itself (CloseMenu), on that tab.
    function closeOn(onTab) {
      closedOn = onTab;
      game.close();
    }

    // The quests tab (Quests.cpp).
    const quests = { showOnMap: true, miscShown: true, list: [], misc: [], waiting: [], ...data.quests };
    let questList = null; // the tab's list in the movie: [{ fields, quest, objectives, description }]
    let questId = none; // the quest selected on the page, as the game knows it: its form ID and instance
    let questInstance = 0;
    let showOnMap = false;

    // "open": the game lists the quests, with the Miscellaneous entry last when there are such objectives.
    function listQuests() {
      questList = quests.list.map((quest) => ({ fields: plain(quest, ['description']), quest }));
      if (quests.misc.length) {
        questList.push({ fields: { text: '$MISCELLANEOUS', formID: 0, instance: 0, active: truth(quests.miscShown), completed: false, type: 0 } });
      }
      showOnMap = truth(quests.showOnMap);
      const id = questId !== none ? questId : number(quests.kept?.formID, none);
      const instance = questId !== none ? questInstance : number(quests.kept?.instance, 0);
      let at = -1;
      const rows = questList.map(({ fields }, index) => {
        const row = { ...fields, index };
        if (number(fields.formID, none) === 0) {
          row.text = translations.$MISCELLANEOUS ?? 'Miscellaneous';
          row.misc = true;
        }
        if (number(fields.formID, none) === id && number(fields.instance, 0) === instance) at = index;
        return row;
      });
      tell('quests', { quests: rows, at, showOnMap });
    }

    // RequestObjectivesData: the game writes the selected entry its text and its objectives, once.
    function askObjectives(entry) {
      if (number(entry.fields.formID, none) === 0) {
        entry.objectives = quests.misc.map((objective) => plain(objective));
      } else if (Array.isArray(entry.quest?.objectives)) {
        entry.description = entry.quest.description;
        entry.objectives = entry.quest.objectives
          .filter((objective) => !objective.hidden)
          .map((objective) => ({
            ...plain(objective),
            active: objective.active ?? (truth(entry.fields.active) && !objective.completed && !objective.failed),
          }));
      } else {
        game.note(`the game gave "${entry.fields.text}" no objectives when asked: none are shown`);
      }
    }

    // "select|<quest>"
    function selectQuest(index) {
      const entry = questList?.[index];
      if (!entry) return;
      questId = number(entry.fields.formID, 0);
      questInstance = number(entry.fields.instance, 0);
      if (!entry.objectives) askObjectives(entry);
      const objectives = (entry.objectives ?? []).map((objective, at) => ({ ...objective, index: at, target: objective.questTargetID !== undefined }));
      tell('quests', { of: index, description: typeof entry.description === 'string' ? entry.description : '', objectives });
    }

    // ToggleQuestActiveStatus: the game tracks a quest or stops, says which, and the movie plays its sound.
    // null when the game does not know the quest.
    function track(formID, instance) {
      const found = [...quests.list, ...quests.misc].filter((quest) => quest.formID === formID && number(quest.instance, 0) === number(instance, 0));
      if (typeof formID !== 'number' || !found.length) {
        game.note('ToggleQuestActiveStatus was not answered: nothing changes');
        return null;
      }
      const active = !truth(found[0].active);
      for (const quest of found) quest.active = active;
      game.note(`sound: ${active ? 'UIQuestActive' : 'UIQuestInactive'}`);
      return active;
    }

    // "toggle|<quest>"
    function toggleQuest(index) {
      const entry = questList?.[index];
      if (!entry || truth(entry.fields.completed)) return;
      let active = !truth(entry.fields.active);
      if (entry.fields.formID === 0) {
        quests.miscShown = active;
        game.note(`the game ${active ? 'shows' : 'hides'} the miscellaneous objectives during play`);
      } else {
        const now = track(entry.fields.formID, entry.fields.instance);
        if (now === null) return;
        active = now;
      }
      entry.fields.active = active;
      tell('quests', { quest: { index, active } });
    }

    // "objective|<quest>|<objective>": an objective under Miscellaneous, whose quest is tracked or no longer.
    function toggleObjective(index, at) {
      const entry = questList?.[index];
      const objective = entry?.objectives?.[at];
      if (!entry || number(entry.fields.formID, none) !== 0 || !objective) return;
      const active = track(objective.formID, objective.instance);
      if (active === null) return;
      for (const other of entry.objectives) {
        if (number(other.formID, none) === number(objective.formID, none) && number(other.instance, 0) === number(objective.instance, 0)) other.active = active;
      }
      selectQuest(index);
    }

    // "map|<quest>|<objective, or -1>": the Journal closes on the quests tab and the game opens the map.
    function mapQuest(index, at) {
      const entry = questList?.[index];
      if (!showOnMap || !entry?.objectives) return;
      const target = (at >= 0 ? entry.objectives[at]?.questTargetID : undefined) ?? entry.objectives[0]?.questTargetID;
      if (target === undefined) return;
      game.note(`the game closes the Journal and opens the map on the quest's target (${target})`);
      closeOn(0);
    }

    function onQuests(message) {
      // The numbers after the message's name: two at most, and nothing is done when one is not a number.
      const [name, ...parts] = message.split('|');
      const numbers = [];
      for (let at = 0; at < parts.length && numbers.length < 2; at += 1) {
        if (at === parts.length - 1 && parts[at] === '') break;
        const read = leading(parts[at]);
        if (read === null) return;
        numbers.push(read);
      }
      if (name === 'open') listQuests();
      else if (!numbers.length || numbers[0] < 0) return;
      else if (name === 'select') selectQuest(numbers[0]);
      else if (name === 'toggle') toggleQuest(numbers[0]);
      else if (name === 'objective' && numbers.length === 2 && numbers[1] >= 0) toggleObjective(numbers[0], numbers[1]);
      else if (name === 'map' && numbers.length === 2) mapQuest(numbers[0], numbers[1]);
    }

    // The stats tab (Stats.cpp). "list": every stat at once, and what the Journal's bottom bar shows.
    const stats = { categories: [], ...data.stats };

    function onStats(message) {
      if (message !== 'list') return;
      const who = { name: player.name ?? '', level: player.level ?? 1 };
      if (typeof player.progress === 'number') who.progress = Math.min(1, Math.max(0, player.progress));
      if (typeof player.date === 'string') who.date = player.date;
      tell('stats', {
        categories: stats.categories.map((category) => ({
          text: category.text,
          stats: (category.stats ?? []).map((stat) => ({ text: stat.text, value: stat.value ?? null })),
        })),
        player: who,
      });
    }

    // The system tab (System.cpp).
    const system = { mcm: false, onPC: true, batch: 30, clock: '20260101120000', saves: [], settings: [], ...data.system };
    const shut = { save: false, load: false, settings: false, controls: false, quit: false, ...system.shut };
    const own = { saves: true, settings: true, controls: true, help: true, ...system.own };
    const saves = system.saves; // the engine's
    const saveOf = new WeakMap(); // a row of the movie's list: the save it is of
    let panel = []; // the movie's list of saves, or of characters, as the game and the movie leave it
    let listing; // the movie's list as the page has it (System.cpp, Listing)
    let reading = 0; // the timer of the next batch
    let apart = false; // a row was found that is not the engine's save of that number (Saves.cpp)
    // The engine's list as the plugin reads it: oldest first, the other way from the movie's, as AE 1.6.1170
    // has it. The event 'savesApart' puts it in an order that is neither (its first save last), and every row
    // is then told nothing by its file.
    let otherOrder = false;
    let order = 'unknown'; // which way the plugin has found the engine's list runs: 'same', 'reversed' (Saves::Order)
    const engineAsSeen = () => {
      const list = [...engine()].reverse();
      return otherOrder && list.length > 1 ? [...list.slice(1), list[0]] : list;
    };
    const engineIndex = (save, size, way) => (save >= size ? -1 : way === 'reversed' ? size - 1 - save : save);

    function forgetListing() {
      clearTimeout(reading);
      listing = { open: false, saving: false, holds: 'nothing', filter: null, sent: 0, first: '', last: '', processed: 0, total: 0, asked: -1, mayLoad: -1, detail: -1 };
    }
    forgetListing();

    // Say: to the page now, with the count of Journals built. Send: once the game is done calling the movie.
    const say = (message) => tell('system', { ...message, menu: menus });
    const send = (message) => later(() => say(message));

    // TellPage: to one of the tab's pages.
    const tellPage = (page, message) => say({ [page]: message });

    // The page asked for what cannot be done: it stops waiting.
    function refuse(why) {
      game.note(`not done: ${why}`);
      say({ idle: true });
    }

    // GiveBack, HandBack: the open Journal is the game's own from here on. The harness has no such movie.
    function handBack(why) {
      game.note(`the game's own Journal is shown from here on (${why}): the harness has none, so the menu closes`);
      forgetListing();
      game.close();
    }

    // The tab's list, with what the game last marked as shut.
    const entries = () => [
      { id: 'save', disabled: shut.save, game: !own.saves },
      { id: 'load', disabled: shut.load, game: !own.saves },
      { id: 'settings', disabled: shut.settings, game: !own.settings },
      { id: 'lodestar', disabled: false, game: false },
      ...(system.mcm ? [{ id: 'mcm', disabled: false, game: true }] : []),
      { id: 'controls', disabled: shut.controls, game: !own.controls },
      { id: 'help', disabled: false, game: !own.help },
      { id: 'about', disabled: false, game: false },
      { id: 'quit', disabled: shut.quit, game: false },
    ];

    // Whose a save is: the character's id, from the name of its file or as the fixture says.
    const characterOf = (save) => (save.character ?? fromName(save.file)?.character ?? '').toUpperCase();

    // The engine's own list of saves, as the game last filtered it.
    const engine = () => (listing.filter === null ? saves : saves.filter((save) => characterOf(save) === listing.filter));

    // Saves::Tell: what the names of the saves' files tell of the rows, from row `from` on. Until a row has
    // told which way the engine's list runs, the batch is read the same way as the list, then the other.
    function tellAs(rows, from, way) {
      const first = listing.saving ? 1 : 0;
      const list = engineAsSeen();
      const files = new Map();
      let why = '';
      let told = 0;
      rows.forEach((row, i) => {
        const at = from + i;
        if (why || at < first || !('fileNum' in row)) return;
        const index = engineIndex(at - first, list.length, way);
        const save = list[index];
        if (!save) why = `the engine's list of ${list.length} saves has none for row ${at}`;
        else if (list.length > listing.total || (way === 'reversed' && list.length !== listing.total)) why = `the engine's list has ${list.length} saves and the game counts ${listing.total}`;
        else {
          const named = fromName(save.file);
          if (!named) return;
          if (!fits(named, row)) why = `row ${at} is not the engine's save ${index}, '${save.file}'`;
          else {
            files.set(row, { name: named.name, level: named.level, played: named.minutes, saved: local(named.made) });
            told += 1;
          }
        }
      });
      return { files, why, told };
    }

    function tellNames(rows, from) {
      if (from === 0) {
        apart = false;
        order = 'unknown';
      }
      if (apart || !rows.length) return;
      let result = tellAs(rows, from, order === 'unknown' ? 'same' : order);
      if (order === 'unknown') {
        if (!result.why && result.told) order = 'same';
        else if (result.why) {
          const other = tellAs(rows, from, 'reversed');
          if (!other.why) {
            result = other;
            if (other.told) order = 'reversed';
          }
        }
      }
      if (result.why) {
        apart = true;
        game.note(`saves: ${result.why}: nothing is told of the rows from ${from} on`);
        return;
      }
      for (const [row, file] of result.files) row.file = file;
    }

    // Row: a row of the movie's list for the page.
    const rowOf = (entry) => ({ ...plain(entry), ...(entry.text === newSave ? { isNew: true } : {}) });

    // Rows: the page gets the rows of the movie's list it has not got yet.
    function sendRows(holds, all) {
      const size = panel.length;
      const text = (at) => (typeof panel[at]?.text === 'string' ? panel[at].text : '');
      if (all || listing.holds !== holds || listing.sent === 0 || listing.sent > size || text(0) !== listing.first || text(listing.sent - 1) !== listing.last) {
        listing.sent = 0;
      }
      const from = listing.sent;
      const batch = panel.slice(from).map(rowOf);
      if (holds === 'saves') tellNames(batch, from);
      Object.assign(listing, { holds, sent: size, first: text(0), last: size ? text(size - 1) : '' });
      send({ saves: { saving: listing.saving, characters: holds === 'characters', from, rows: batch, processed: listing.processed, total: listing.total } });
    }

    // PopulateCharacterList, and the game's onFillCharacterListComplete: the characters there are saves of.
    function fillCharacters() {
      const seen = new Map();
      for (const save of saves) {
        const id = characterOf(save);
        if (id && !seen.has(id)) seen.set(id, { text: save.read?.name ?? fromName(save.file)?.name ?? '', id: parseInt(id, 16), flags: 0 });
      }
      panel = [...(system.allRow ? [{ text: '$ShowAllSave', id: everyCharacter, flags: everyCharacter }] : []), ...seen.values()];
      if (!listing.open) return;
      listing.processed = 0;
      listing.total = 0;
      sendRows('characters', true);
    }

    // SAVE, LOAD and CharacterSelected: the game fills the movie's list a batch at a time, and tells the movie
    // after each (onSaveLoadBatchComplete: is this the first batch, the saves read so far, the saves there are).
    function fill(filter) {
      clearTimeout(reading);
      listing.filter = filter;
      panel = [];
      const found = [...engine()];
      let read = 0;
      const batch = () => {
        const first = read === 0;
        for (const save of found.slice(read, read + system.batch)) {
          const entry = plain(save, ['file', 'warning', 'character', 'shot']);
          saveOf.set(entry, save);
          panel.push(entry);
        }
        read = Math.min(found.length, read + system.batch);
        if (first && listing.saving) panel.unshift({ text: newSave });
        if (!listing.open) return;
        listing.processed = read;
        listing.total = found.length;
        if (first && !listing.saving && !found.length) {
          // No saves to load: the movie asks for the characters instead, and they come.
          fillCharacters();
          return;
        }
        sendRows('saves', first);
        if (read < found.length) reading = later(batch, system.batchMs ?? 60);
      };
      reading = later(batch);
    }

    // "saves|save", "saves|load": the saves of the character being played.
    function listSaves(saving) {
      if (!own.saves) return handBack("the movie's answers about saves cannot be listened to");
      if (shut[saving ? 'save' : 'load']) return refuse('the game has it shut');
      forgetListing();
      listing.open = true;
      listing.saving = saving;
      fill((player.character ?? '').toUpperCase());
    }

    // "characters"
    function listCharacters() {
      if (!listing.open || listing.saving) return refuse('no list to load from is open');
      clearTimeout(reading);
      Object.assign(listing, { holds: 'nothing', asked: -1, mayLoad: -1 });
      later(fillCharacters);
    }

    // "character|<row>", "character|all"
    function listCharacter(row) {
      if (!listing.open || listing.holds !== 'characters' || (row !== null && !panel[row])) return refuse('no such character in the list');
      const id = row === null ? undefined : panel[row].id;
      listing.holds = 'nothing';
      fill(id === undefined || id === everyCharacter ? null : id.toString(16).toUpperCase().padStart(8, '0'));
    }

    // "detail|<row>": PrepSaveGameScreenshot. The game reads the save, writes what it found to the row, and
    // tells the movie (ScreenshotReady); the page gets the row asked about last.
    function detail(row) {
      const first = listing.saving ? 1 : 0;
      const entry = panel[row];
      if (!listing.open || listing.holds !== 'saves' || row < first || !entry) return;
      listing.detail = row;
      later(() => {
        Object.assign(entry, plain(saveOf.get(entry)?.read));
        const at = listing.detail;
        if (!listing.open || listing.holds !== 'saves' || at < 0 || !panel[at]) return;
        const read = { ...rowOf(panel[at]), row: at };
        const list = engineAsSeen();
        const save = order === 'unknown' || at < first ? undefined : list[engineIndex(at - first, list.length, order)];
        const named = !apart && save ? fromName(save.file) : null;
        // Saves::Agrees: is what the file's name told what the game has now read.
        let agrees = true;
        if (named && typeof read.name === 'string') {
          agrees = fits(named, read) && read.name === named.name && read.level === named.level && minutesOf(read.playTime) === named.minutes;
          if (!agrees) {
            apart = true;
            game.note(`saves: row ${at} disagrees with the name of '${save.file}': nothing more is told of this list`);
          }
        }
        // Saves::Shot: the screenshot, when the file is surely the row's.
        const sure = !apart && named && fits(named, read) && typeof read.text === 'string' && save.text === read.text && save.shot !== false;
        send({ detail: read, shot: sure ? { row: at, src: picture(save.file), width: 320, height: 192 } : null, fileless: !agrees });
      }, system.readMs ?? 30);
    }

    // The row of the list of saves the page names, when the list is one to save in or to load from as asked.
    const has = (saving, row) => listing.open && listing.saving === saving && listing.holds === 'saves' && row < panel.length && (panel[0]?.text === newSave) === saving;

    // A save of the game as it is now, in the engine's list.
    function makeSave(kind, fileNum) {
      const name = player.name ?? '';
      const hex = [...new TextEncoder().encode(name)].map((byte) => byte.toString(16).padStart(2, '0')).join('').toUpperCase();
      const played = player.played ?? 0;
      const made = (system.clock = minuteAfter(system.clock));
      const numbered = saves.map((save) => fromName(save.file)).filter((named) => named?.kind === 'save');
      const count = typeof fileNum === 'number' ? fileNum : kind === 'Save' ? Math.max(0, ...numbered.map((named) => named.number)) + 1 : 1;
      const save = {
        file: `${kind}${count}_${(player.character ?? '00000000').toUpperCase()}_0_${hex}_${player.cell ?? 'Tamriel'}_${String(Math.floor(played / 60)).padStart(4, '0')}${String(played % 60).padStart(2, '0')}_${made}_${player.level ?? 1}_1`,
        text: player.location ?? 'Skyrim',
        fileNum: kind === 'Save' ? count : kind === 'Autosave' ? 'AUTO' : 'QUICK',
        read: {
          name,
          raceName: player.raceName ?? '',
          level: player.level ?? 1,
          playTime: `${String(Math.floor(played / 60)).padStart(3, '0')}.${String(played % 60).padStart(2, '0')}.00`,
          dateString: local(made),
        },
      };
      saves.unshift(save);
      return save;
    }

    // "save|<row>": SaveGame, and the Journal closes on the system tab.
    function saveGame(row) {
      if (!has(true, row)) return refuse('no such row to save in');
      const over = saveOf.get(panel[row]);
      if (over) saves.splice(saves.indexOf(over), 1);
      const save = makeSave('Save', over && typeof over.fileNum === 'number' ? over.fileNum : undefined);
      forgetListing();
      game.note('sound: UIMenuOK');
      game.note(`the game saves ${over ? `over '${over.file}'` : 'a new game'} as '${save.file}' and closes the Journal`);
      closeOn(2);
    }

    // ConfirmOKToLoad: the game says the save it was asked about may be loaded.
    function mayLoad(told) {
      if (!listing.open || listing.asked < 0) return;
      listing.mayLoad = listing.asked;
      listing.asked = -1;
      if (told) send({ mayLoad: listing.mayLoad });
    }

    // BackOutFromLoadGame: it may not, or the player said no to the game's message.
    function backOut(told) {
      listing.asked = -1;
      listing.mayLoad = -1;
      if (told) send({ idle: true });
    }

    // "ask|<row>": IsOKtoLoad. The game answers at once, or after a message of its own, which the page steps
    // aside for: what the game answered then is in the next "hello".
    function askLoad(row) {
      if (!has(false, row)) return refuse('no such save to load');
      const save = saveOf.get(panel[row]);
      listing.asked = row;
      listing.mayLoad = -1;
      if (save?.read?.corrupt) {
        game.messageBox('This save appears to be corrupt and cannot be loaded.', ['OK']).then((chosen) => {
          if (chosen < 0) return;
          backOut(false);
          game.reopen();
        });
      } else if (save?.warning) {
        game.messageBox(save.warning, ['Yes', 'No']).then((chosen) => {
          if (chosen < 0) return;
          if (chosen === 0) mayLoad(false);
          else backOut(false);
          game.reopen();
        });
      } else {
        mayLoad(true);
      }
    }

    // "load|<row>": LoadGame. The loading screen ends the menu.
    function loadGame(row) {
      if (!has(false, row) || listing.mayLoad !== row) return refuse('the game has not said this save may be loaded');
      listing.mayLoad = -1;
      game.note('sound: UIMenuOK');
      game.note(`the game loads '${saveOf.get(panel[row])?.file}': a loading screen, which ends the menu. The harness keeps the game it has`);
      game.close();
    }

    // "delete|<row>": DeleteSave. The row goes from the movie's list too, and the page gets the list again.
    function deleteSave(row) {
      const first = listing.saving ? 1 : 0;
      if (!has(listing.saving, row) || row < first) return refuse('no such save to delete');
      const save = saveOf.get(panel[row]);
      if (saves.includes(save)) saves.splice(saves.indexOf(save), 1);
      panel.splice(row, 1);
      game.note(`the game deletes '${save?.file}'`);
      Object.assign(listing, { asked: -1, mayLoad: -1, detail: -1 });
      say({ idle: true });
      sendRows('saves', true);
    }

    // The settings page (Settings.cpp).
    let category = -1; // the category Lodestar's list in the movie is of
    let settingsList = null; // that list: the game's entries as they were when it was asked

    // Row: what the page gets for an entry of the list. The movie's controls keep to their range.
    function settingRow(entry) {
      const kind = entry.movieType === 0 ? 0 : entry.movieType === 1 ? 1 : 2;
      const raw = typeof entry.value === 'number' ? entry.value : entry.value === true ? 1 : 0;
      const choices = kind === 1 && Array.isArray(entry.options) ? entry.options.map((choice) => shown(typeof choice === 'string' ? choice : '')) : [];
      const value = kind === 0 ? Math.min(1, Math.max(0, raw)) : kind === 1 ? Math.min(Math.max(choices.length - 1, 0), Math.max(0, Math.floor(raw))) : raw !== 0 ? 1 : 0;
      return {
        text: shown(typeof entry.text === 'string' ? entry.text : ''),
        kind: kindNames[kind],
        value,
        choices,
        disabled: truth(entry.disabled),
        default: entry.defaultVal !== undefined && entry.defaultVal !== null,
      };
    }

    // Rows: the list as it is now.
    function settingRows() {
      if (category < 0 || !settingsList) return;
      tellPage('settings', { list: { category, rows: settingsList.map(({ entry }) => settingRow(entry)) } });
    }

    // "list|<category>": the game writes its settings to a list as the movie makes it. What it gives no id is
    // taken out.
    function listSettings(which) {
      const found = system.settings[which];
      if (!found) return;
      settingsList = (found.entries ?? []).filter((entry) => entry.ID !== undefined).map((source) => ({ entry: { ...source }, source }));
      category = which;
      if (!settingsList.length) {
        category = -1;
        return handBack('the game listed no settings when asked');
      }
      game.note('sound: UIMenuOK');
      settingRows();
    }

    // "set|<row>|<value>": OptionChange. The game has it at once.
    function setSetting(at, value) {
      const held = settingsList?.[at];
      const row = held && settingRow(held.entry);
      const takes = row && (row.kind === 'slider' ? value >= 0 && value <= 1 : row.kind === 'steps' ? value >= 0 && value < row.choices.length && Number.isInteger(value) : value === 0 || value === 1);
      if (category < 0 || !row || row.disabled || !takes) {
        game.note(`settings: not done: ${!row ? 'no such setting in the list' : row.disabled ? 'the game marks the setting as not to be changed' : 'not a value the setting takes'}`);
        settingRows();
        return;
      }
      const was = held.entry.value;
      held.entry.value = value;
      held.source.value = value;
      game.note('sound: UIMenuPrevNext');
      if (!held.source.asks) return;
      // The game opens a message of its own before it takes the change, and the page steps aside for it.
      game.messageBox(held.source.asks, ['Yes', 'No']).then((chosen) => {
        if (chosen < 0) return;
        if (chosen !== 0) {
          held.entry.value = was;
          held.source.value = was;
        }
        game.reopen();
      });
    }

    // "reset": every entry the game gave a default takes it.
    function resetSettings() {
      if (category < 0 || !settingsList) return;
      game.note('sound: UIMenuOK');
      for (const { entry, source } of settingsList) {
        if (entry.defaultVal === undefined || entry.defaultVal === null) continue;
        entry.value = entry.defaultVal;
        source.value = entry.defaultVal;
      }
      settingRows();
    }

    function onSettings(message) {
      if (!own.settings) return handBack("the settings page is not Lodestar's with this Journal");
      const [what, first, ...more] = message.split('|');
      const row = whole(first);
      const value = more.length ? decimal(more.join('|')) : null;
      if (what === 'open') tellPage('settings', { categories: system.settings.map((found) => shown(found.text)) });
      else if (what === 'list' && row !== null) listSettings(row);
      else if (what === 'set' && row !== null && value !== null) setSetting(row, value);
      else if (what === 'reset') resetSettings();
      // SaveSettings: the game writes them and says SettingsSaved.
      else if (what === 'save') later(() => tellPage('settings', { saved: true }), system.saveMs ?? 100);
    }

    // The controls page (Controls.cpp).
    const controls = { device: 'keyboard', keyboard: [], gamepad: [], reserved: ['Esc', 'Tilde'], ...system.controls };
    for (const device of ['keyboard', 'gamepad']) {
      for (const row of controls[device]) row.defaultButton ??= row.buttonName ?? '';
    }
    let binding = false; // the game waits for a press for the page

    // The bindings the game lists: those of the device it takes the player to use.
    const bindings = () => controls[controls.device] ?? [];

    // RequestInputMappings: the bindings in the movie's order, with `more`.
    function listControls(more) {
      const list = bindings()
        .filter((row) => typeof row.text === 'string')
        .map((row) => ({ ...plain(row, ['defaultButton', 'name', 'fixed']), name: row.name ?? row.text, fixed: truth(row.fixed) }))
        .sort((a, b) => number(a.sortIndex, 0) - number(b.sortIndex, 0));
      if (!list.length) return handBack('the game listed no controls');
      tellPage('controls', { ...more, rows: list });
    }

    // The game has read a press for an action: does it take it. A button of the other device, one the game
    // keeps for itself, and any for an action it keeps as it is, are not taken. The action that had the button
    // gets the one this action had.
    function bind(action, press) {
      const pad = press.startsWith('pad:');
      const name = pad ? padNames[press.slice(4)] : keyName(press);
      const row = bindings().find((found) => found.text === action);
      const other = bindings().find((found) => found !== row && found.buttonName === name);
      if (!row || row.fixed || other?.fixed || !name || pad !== (controls.device === 'gamepad') || controls.reserved.includes(name)) return false;
      if (other) other.buttonName = row.buttonName ?? '';
      row.buttonName = name;
      return true;
    }

    // "rebind|<the action's text>": StartRemapMode. The game has the keyboard and the pad until it has read a
    // press, and then says how that went (FinishRemapMode).
    function rebind(action) {
      if (binding) return tellPage('controls', { bound: null });
      binding = true;
      const mine = menus;
      game.note(`the game waits for a press to bind to '${action}'`);
      game.readKey().then((press) => {
        if (mine !== menus) return;
        binding = false;
        if (!press) return handBack('a control is to be bound');
        const bound = bind(action, press);
        game.note(bound ? `the game binds ${press} to '${action}' and writes the bindings (SaveControls)` : `the game does not take ${press} for '${action}'`);
        listControls({ bound });
      });
    }

    function onControls(message) {
      if (!own.controls) return handBack("the movie's controls are not as Lodestar knows them");
      const bar = message.indexOf('|');
      const what = bar < 0 ? message : message.slice(0, bar);
      if (what === 'list') {
        listControls({ reset: false });
      } else if (what === 'reset') {
        // ResetControlsToDefaults, then SaveControls.
        for (const row of bindings()) row.buttonName = row.defaultButton;
        game.note('the game puts every binding back and writes them (SaveControls)');
        listControls({ reset: true });
      } else if (what === 'rebind' && bar >= 0) {
        rebind(message.slice(bar + 1));
      }
    }

    // The help page (Help.cpp).
    const help = { topics: [], buttons: {}, ...system.help };
    let topics = []; // the topics as the page has them: { index, text, source }

    // GetButtonFromUserEvent: the button the game has on a control, by the game's name for it, or ''.
    const buttonOf = (control) => bindings().find((row) => row.text === control)?.buttonName || help.buttons[control] || '';

    // Lines: a text as the page draws it. Its lines that are not empty, each a list of pieces, a piece plain
    // text or { key } where the text names a control in square brackets.
    function linesOf(text) {
      const lines = [];
      for (let line of text.split('\n')) {
        if (!/[^ \t]/.test(line)) continue;
        const pieces = [];
        let words = '';
        for (;;) {
          const open = line.indexOf('[');
          const close = open < 0 ? -1 : line.indexOf(']', open);
          if (close < 0) break;
          words += line.slice(0, open);
          const button = close > open + 1 ? buttonOf(line.slice(open + 1, close)) : '';
          if (!button) {
            words += line.slice(open, close + 1);
          } else {
            if (words) pieces.push(words);
            words = '';
            pieces.push({ key: button });
          }
          line = line.slice(close + 1);
        }
        words += line;
        if (words) pieces.push(words);
        lines.push(pieces);
      }
      return lines;
    }

    // "open": PopulateHelpTopics. The topics in the movie's order: by their texts as they came.
    function listTopics() {
      const came = help.topics;
      const good = came.every((topic) => typeof topic.text === 'string' && typeof topic.index === 'number');
      if (!came.length || !good) {
        topics = [];
        return handBack('the help topics could not be listed');
      }
      topics = came
        .map((source) => ({ index: source.index, text: source.text, source }))
        .sort((a, b) => (a.text < b.text ? -1 : a.text > b.text ? 1 : 0));
      for (const topic of topics) topic.text = shown(topic.text);
      tellPage('help', { topics: topics.map(({ index, text }) => ({ index, text })) });
    }

    // "text|<index>": RequestHelpText. What the movie's two fields hold once the game has written to them.
    function topicText(index) {
      const topic = topics.find((found) => found.index === index);
      if (!topic) return;
      const held = (text) => String(text ?? '').replace(/\r\n?/g, '\n');
      const title = shown(held(topic.source.title));
      const body = held(topic.source.body);
      if (!title && !body) return handBack('the help text did not come');
      tellPage('help', { text: { index, title: title || topic.text, lines: linesOf(body) } });
    }

    function onHelp(message) {
      if (!own.help) return handBack('the help text cannot be asked for');
      if (message === 'open') listTopics();
      else if (/^text\|-?\d+$/.test(message)) topicText(Number(message.slice(5)));
    }

    // The Lodestar Settings page (LodestarSettings.cpp): the UI scale, and every setting the settings store
    // describes (system.lodestar, SettingsStore::Panel). A change of the UI scale is put inside its bounds and on
    // its step, and every page is sent it with the theme (Host::SetScale). A described setting changes as
    // SettingsStore::Set changes it: only one the store has, of its own kind, and not to the value it has.
    const scaleBounds = { scaleMin: 0.5, scaleMax: 1.1, scaleStep: 0.05 };
    const lodestar = { scale: Number(new URLSearchParams(location.search).get('scale') ?? 0.8) };
    const lodestarPanel = structuredClone(data.system?.lodestar ?? []);
    const lodestarPortraits = structuredClone(data.system?.portraits ?? []);
    const themes = ['skyrim', 'regal', 'obsidian', 'frost', 'ostim']; // the themes Lodestar ships, the default first (kThemes)
    const lodestarAnswer = () => ({
      values: { scale: lodestar.scale, ...scaleBounds },
      settings: structuredClone(lodestarPanel),
      portraits: structuredClone(lodestarPortraits),
    });
    // The theme the stage opened in is the one the settings say, and the one sent again with a new scale.
    const themeField = lodestarPanel.find((group) => group.section === 'core')?.fields?.find((f) => f.key === 'theme');
    const openedIn = new URLSearchParams(location.search).get('theme');
    if (themeField && themes.includes(openedIn)) themeField.value = openedIn;
    const themeNow = () => (themes.includes(themeField?.value) ? themeField.value : themes[0]);

    function setLodestar(section, key, value) {
      const field = lodestarPanel.find((group) => group.section === section)?.fields?.find((f) => f.key === key);
      if (section === 'journal' || !field || field.value === undefined) return false;
      const sameKind = typeof field.value === 'number' ? typeof value === 'number' : value !== null && typeof value === typeof field.value;
      if (!sameKind || field.value === value) return false;
      field.value = value;
      if (section === 'core' && key === 'theme') game.send('theme', { theme: themes.includes(value) ? value : themes[0], scale: lodestar.scale });
      return true;
    }

    function onLodestar(message) {
      if (message.startsWith('set|scale|')) {
        const asked = Number(message.slice(10));
        if (!Number.isFinite(asked)) return;
        const { scaleMin, scaleMax, scaleStep } = scaleBounds;
        const scale = Math.round(Math.round(Math.min(scaleMax, Math.max(scaleMin, asked)) / scaleStep) * scaleStep * 100) / 100;
        if (scale !== lodestar.scale) {
          lodestar.scale = scale;
          game.note(`the UI scale is ${Math.round(scale * 100)}%: every page is sent it, and Lodestar.json keeps it`);
          game.send('theme', { theme: themeNow(), scale });
        }
        return; // not answered: the page has the value
      } else if (message.startsWith('set|')) {
        let change = null;
        try {
          change = JSON.parse(message.slice(4));
        } catch {
          change = null;
        }
        if (change && typeof change === 'object' && setLodestar(String(change.section ?? ''), String(change.key ?? ''), change.value ?? null)) {
          const what = change.key === 'enabled' ? `${change.section} is switched ${change.value ? 'on' : 'off'}` : `${change.section}.${change.key} = ${JSON.stringify(change.value)}`;
          game.note(`${what}, at once: Lodestar.json keeps it`);
        }
        return; // not answered: the page has the value
      } else if (message.startsWith('readkey|')) {
        // A key setting (a field of kind "key"): the game reads the next press itself, as the controls page's
        // rebinding does, and answers with the whole panel. A keyboard key other than Escape is taken; Escape or
        // the pad leaves the key as it was (the pad's buttons are fixed).
        let which = null;
        try {
          which = JSON.parse(message.slice(8));
        } catch {
          which = null;
        }
        const field = which && lodestarPanel.find((group) => group.section === which.section)?.fields?.find((f) => f.key === which.key && f.kind === 'key');
        if (!field) {
          tellPage('lodestar', lodestarAnswer());
          return;
        }
        game.note(`the game reads the next press for ${which.section}.${which.key}`);
        game.readKey().then((press) => {
          // Refused: the keys on the game's Activate (Take is Activate), and another key setting's key in the
          // same section, which the two would then share.
          const taken = [...(system.activate ?? ['KeyE']), ...lodestarPanel.find((group) => group.section === which.section).fields.filter((f) => f.kind === 'key' && f.key !== which.key).map((f) => f.value)];
          if (press && taken.includes(press)) {
            game.note(`${press} is refused for ${which.section}.${which.key}: it is Activate's or another quick loot key's`);
          } else if (press && press !== 'Escape' && !press.startsWith('pad:') && setLodestar(which.section, which.key, press)) {
            game.note(`${which.section}.${which.key} = ${JSON.stringify(press)}, at once: Lodestar.json keeps it`);
          }
          tellPage('lodestar', lodestarAnswer());
        });
        return;
      } else if (message.startsWith('act|')) {
        // An action field (kind "action"): the plugin runs the deed the section registered, on the game thread,
        // and answers with the whole panel as for "open", whether it ran or not.
        let which = null;
        try {
          which = JSON.parse(message.slice(4));
        } catch {
          which = null;
        }
        const field = which && lodestarPanel.find((group) => group.section === which.section)?.fields?.find((f) => f.key === which.key && f.kind === 'action');
        if (field) {
          if (which.section === 'portraits' && which.key === 'retake') {
            const followersOn = lodestarPanel.find((g) => g.section === 'followers')?.fields?.find((f) => f.key === 'enabled')?.value !== false;
            for (const p of lodestarPortraits) if (!p.locked && (p.player || followersOn)) p.pending = true;
          }
          game.note(`${which.section}.${which.key} is done: ${field.act}`);
        }
        setTimeout(() => tellPage('lodestar', lodestarAnswer()), 150);
        return;
      } else if (message.startsWith('retake|')) {
        let which = null;
        try {
          which = JSON.parse(message.slice(7));
        } catch {
          which = null;
        }
        const one = which && lodestarPortraits.find((p) => p.form === which.form);
        if (one && !one.locked) {
          one.pending = true;
          game.note(`${one.name}'s portrait will be taken again`);
        }
        setTimeout(() => tellPage('lodestar', lodestarAnswer()), 150);
        return;
      } else if (message.startsWith('unlockRetake|')) {
        let which = null;
        try {
          which = JSON.parse(message.slice(13));
        } catch {
          which = null;
        }
        const one = which && lodestarPortraits.find((p) => p.form === which.form);
        if (one) {
          one.locked = false;
          one.custom = false;
          one.pending = true;
          game.note(`${one.name}'s portrait unlocked and queued for retake`);
          setTimeout(() => tellPage('lodestar', { ...lodestarAnswer(), cp: { kind: 'retaken', ok: true, form: one.form } }), 60);
        } else {
          setTimeout(() => tellPage('lodestar', { ...lodestarAnswer(), cp: { kind: 'retaken', ok: false, form: which?.form ?? 0 } }), 60);
        }
        return;
      } else if (message.startsWith('cp|')) {
        onCustomPortraits(message.slice(3));
        return;
      } else if (message.startsWith('lock|')) {
        let which = null;
        try {
          which = JSON.parse(message.slice(5));
        } catch {
          which = null;
        }
        const one = which && lodestarPortraits.find((p) => p.form === which.form);
        if (one && typeof which.locked === 'boolean') {
          one.locked = which.locked;
          if (one.locked) one.pending = false;
          else one.custom = false;
          game.note(`${one.name}'s portrait is ${one.locked ? 'locked' : 'unlocked'}`);
        }
        setTimeout(() => tellPage('lodestar', lodestarAnswer()), 150);
        return;
      } else if (message === 'arrange') {
        // The Widgets page's entry: the Journal closes as its own way out does, and the view where widgets are
        // moved opens once it has (docs/contracts/widgets.md). Nothing is answered.
        game.note('the Journal closes, and the arrange view (widgetarrange) opens over the paused game');
        game.close();
        return;
      } else if (message !== 'open') return;
      tellPage('lodestar', lodestarAnswer());
    }

    // Mock filesystem & portrait thumbnails for the Custom Portraits screen in the harness.
    const mockArt = (bg1, bg2, accent, label) => {
      const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 512 512">
        <defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="${bg1}"/><stop offset="100%" stop-color="${bg2}"/></linearGradient></defs>
        <rect width="512" height="512" fill="url(#g)"/>
        <circle cx="256" cy="196" r="84" fill="${accent}" opacity="0.88"/>
        <path d="M116 468 C134 344, 378 344, 396 468 Z" fill="${accent}" opacity="0.72"/>
        <text x="256" y="492" text-anchor="middle" fill="#eef4ff" font-family="sans-serif" font-size="24" opacity="0.7">${label}</text>
      </svg>`;
      return `data:image/svg+xml;charset=utf-8,${encodeURIComponent(svg)}`;
    };

    const cpPlaces = [
      { id: 'pictures', label: 'Pictures', path: 'C:\\Users\\Dragonborn\\Pictures', kind: 'folder' },
      { id: 'desktop', label: 'Desktop', path: 'C:\\Users\\Dragonborn\\Desktop', kind: 'folder' },
      { id: 'downloads', label: 'Downloads', path: 'C:\\Users\\Dragonborn\\Downloads', kind: 'folder' },
      { id: 'skyrim', label: 'Skyrim', path: 'D:\\Skyrim Special Edition', kind: 'folder' },
      { id: 'drives', label: 'This PC', path: '::drives::', kind: 'drive' },
    ];

    const cpThumbs = {
      'C:\\Users\\Dragonborn\\Pictures\\Vulkus_Portrait.png': { ok: true, src: mockArt('#1c2a3a', '#0c121b', '#8ec5e8', 'VULKUS'), width: 1024, height: 1024 },
      'C:\\Users\\Dragonborn\\Pictures\\Halja_Winter.jpg': { ok: true, src: mockArt('#2d2238', '#110d17', '#d8a96a', 'HALJA'), width: 1080, height: 1440 },
      'C:\\Users\\Dragonborn\\Pictures\\Kelsa_Armor.png': { ok: true, src: mockArt('#193330', '#0b1615', '#7dd8c2', 'KELSA'), width: 1920, height: 1080 },
      'C:\\Users\\Dragonborn\\Pictures\\Followers\\Lydia_Whiterun.png': { ok: true, src: mockArt('#33251e', '#140f0c', '#e5b86d', 'LYDIA'), width: 1024, height: 1024 },
      'C:\\Users\\Dragonborn\\Pictures\\Followers\\Serana_Dawnguard.dds': { ok: true, src: mockArt('#381822', '#12080c', '#e47c8e', 'SERANA'), width: 512, height: 512 },
    };

    const cpFs = {
      '::drives::': {
        isDrives: true,
        parent: '',
        crumbs: [],
        entries: [
          { name: 'System (C:)', path: 'C:\\', kind: 'drive', ext: '', size: 0, modified: 0 },
          { name: 'Games (D:)', path: 'D:\\', kind: 'drive', ext: '', size: 0, modified: 0 },
        ],
      },
      'C:\\Users\\Dragonborn\\Pictures': {
        isDrives: false,
        parent: 'C:\\Users\\Dragonborn',
        crumbs: [
          { label: 'C:', path: 'C:\\' },
          { label: 'Users', path: 'C:\\Users' },
          { label: 'Dragonborn', path: 'C:\\Users\\Dragonborn' },
          { label: 'Pictures', path: 'C:\\Users\\Dragonborn\\Pictures' },
        ],
        entries: [
          { name: 'Followers', path: 'C:\\Users\\Dragonborn\\Pictures\\Followers', kind: 'dir', ext: '', size: 0, modified: 0 },
          { name: 'Vulkus_Portrait.png', path: 'C:\\Users\\Dragonborn\\Pictures\\Vulkus_Portrait.png', kind: 'image', ext: 'PNG', size: 421888, modified: 1734100000 },
          { name: 'Halja_Winter.jpg', path: 'C:\\Users\\Dragonborn\\Pictures\\Halja_Winter.jpg', kind: 'image', ext: 'JPG', size: 618496, modified: 1734190000 },
          { name: 'Kelsa_Armor.png', path: 'C:\\Users\\Dragonborn\\Pictures\\Kelsa_Armor.png', kind: 'image', ext: 'PNG', size: 1284096, modified: 1734050000 },
        ],
      },
      'C:\\Users\\Dragonborn\\Pictures\\Followers': {
        isDrives: false,
        parent: 'C:\\Users\\Dragonborn\\Pictures',
        crumbs: [
          { label: 'C:', path: 'C:\\' },
          { label: 'Users', path: 'C:\\Users' },
          { label: 'Dragonborn', path: 'C:\\Users\\Dragonborn' },
          { label: 'Pictures', path: 'C:\\Users\\Dragonborn\\Pictures' },
          { label: 'Followers', path: 'C:\\Users\\Dragonborn\\Pictures\\Followers' },
        ],
        entries: [
          { name: 'Lydia_Whiterun.png', path: 'C:\\Users\\Dragonborn\\Pictures\\Followers\\Lydia_Whiterun.png', kind: 'image', ext: 'PNG', size: 392192, modified: 1734220000 },
          { name: 'Serana_Dawnguard.dds', path: 'C:\\Users\\Dragonborn\\Pictures\\Followers\\Serana_Dawnguard.dds', kind: 'image', ext: 'DDS', size: 524288, modified: 1734200000 },
        ],
      },
      'C:\\Users\\Dragonborn\\Desktop': {
        isDrives: false,
        parent: 'C:\\Users\\Dragonborn',
        crumbs: [
          { label: 'C:', path: 'C:\\' },
          { label: 'Users', path: 'C:\\Users' },
          { label: 'Dragonborn', path: 'C:\\Users\\Dragonborn' },
          { label: 'Desktop', path: 'C:\\Users\\Dragonborn\\Desktop' },
        ],
        entries: [],
      },
    };

    let cpLastPath = 'C:\\Users\\Dragonborn\\Pictures';
    let cpImportSeq = 1;

    function onCustomPortraits(rest) {
      if (rest === 'places') {
        tellPage('lodestar', {
          portraits: structuredClone(lodestarPortraits),
          cp: { kind: 'places', places: cpPlaces, startPath: cpLastPath },
        });
        return;
      }
      if (rest === 'cancel') return;
      if (rest.startsWith('list|')) {
        let req = null;
        try {
          req = JSON.parse(rest.slice(5));
        } catch {
          return;
        }
        const target = req.path || '::drives::';
        const node = cpFs[target];
        if (!node) {
          later(() => tellPage('lodestar', { cp: { kind: 'list', req: req.req ?? 0, path: target, parent: '::drives::', isDrives: false, crumbs: [], entries: [], error: 'Folder not found.' } }), 30);
          return;
        }
        cpLastPath = target;
        const dirs = node.entries.filter((e) => e.kind !== 'image');
        const imgs = [...node.entries.filter((e) => e.kind === 'image')];
        if (req.sort === 'newest') imgs.sort((a, b) => b.modified - a.modified);
        else imgs.sort((a, b) => a.name.localeCompare(b.name));
        later(
          () =>
            tellPage('lodestar', {
              cp: { kind: 'list', req: req.req ?? 0, path: target, parent: node.parent, isDrives: node.isDrives, crumbs: node.crumbs, entries: [...dirs, ...imgs], error: '' },
            }),
          30,
        );
        return;
      }
      if (rest.startsWith('thumbs|')) {
        let req = null;
        try {
          req = JSON.parse(rest.slice(7));
        } catch {
          return;
        }
        for (const p of req.paths ?? []) {
          const hit = cpThumbs[p] ?? { ok: false, src: '', width: 0, height: 0 };
          later(() => tellPage('lodestar', { cp: { kind: 'thumb', req: req.req ?? 0, path: p, ...hit } }), 25);
        }
        return;
      }
      if (rest.startsWith('preview|')) {
        let req = null;
        try {
          req = JSON.parse(rest.slice(8));
        } catch {
          return;
        }
        const hit = cpThumbs[req.path];
        later(
          () =>
            tellPage('lodestar', {
              cp: hit
                ? { kind: 'preview', req: req.req ?? 0, path: req.path, ...hit, error: '' }
                : { kind: 'preview', req: req.req ?? 0, path: req.path, ok: false, src: '', width: 0, height: 0, error: 'Could not decode image file.' },
            }),
          30,
        );
        return;
      }
      if (rest.startsWith('import|')) {
        let req = null;
        try {
          req = JSON.parse(rest.slice(7));
        } catch {
          return;
        }
        const one = lodestarPortraits.find((p) => p.form === req.form);
        if (!one || !cpThumbs[req.path]) {
          later(() => tellPage('lodestar', { ...lodestarAnswer(), cp: { kind: 'imported', ok: false, form: req.form ?? 0, file: '', error: 'Could not import image.' } }), 40);
          return;
        }
        one.locked = true;
        one.custom = true;
        one.pending = false;
        one.file = `Lodestar/portraits/custom-${one.form}-${cpImportSeq++}.png`;
        game.note(`imported custom portrait for ${one.name} from ${req.path} (locked)`);
        later(() => tellPage('lodestar', { ...lodestarAnswer(), cp: { kind: 'imported', ok: true, form: one.form, file: one.file, error: '' } }), 60);
      }
    }

    // What the system tab's part sends (System.cpp, OnPage).
    function onSystem(message) {
      const bar = message.indexOf('|');
      const what = bar < 0 ? message : message.slice(0, bar);
      const rest = bar < 0 ? '' : message.slice(bar + 1);
      const row = whole(rest);
      if (what === 'open') say({ hello: true, entries: entries(), asked: listing.asked, mayLoad: listing.mayLoad, version: '0.94.0' });
      else if (what === 'saves' && (rest === 'save' || rest === 'load')) listSaves(rest === 'save');
      else if (what === 'list') {
        if (listing.open && listing.holds !== 'nothing') sendRows(listing.holds, true);
      }
      else if (what === 'characters') listCharacters();
      else if (what === 'character' && (row !== null || rest === 'all')) listCharacter(row);
      else if (what === 'detail' && row !== null) detail(row);
      else if (what === 'stop') forgetListing();
      else if (what === 'save' && row !== null) saveGame(row);
      else if (what === 'ask' && row !== null) askLoad(row);
      else if (what === 'load' && row !== null) loadGame(row);
      else if (what === 'delete' && row !== null) deleteSave(row);
      else if (what === 'noload') backOut(false);
      else if (what === 'quitlist') {
        // RequestIsOnPC: on a PC the movie offers the desktop too.
        if (shut.quit) refuse('the game has quitting shut');
        else say({ quit: { desktop: truth(system.onPC) } });
      } else if (what === 'quit' && (rest === 'menu' || rest === 'desktop')) {
        if (shut.quit) return refuse('the game has quitting shut');
        game.note('sound: UIMenuOK');
        game.note(`the game quits to the ${rest === 'menu' ? 'main menu' : 'desktop'}: the harness closes the menu`);
        game.close();
      } else if (what === 'mcm') {
        if (system.mcm) handBack("the movie's mod configuration panel was asked for, and the movie opens it");
        else say({ idle: true });
      } else if (what === 'settings') onSettings(rest);
      else if (what === 'lodestar') onLodestar(rest);
      else if (what === 'controls') onControls(rest);
      else if (what === 'help') onHelp(rest);
      else if (what === 'game') handBack('the page asked for it');
    }

    // The game has built a Journal: what was known of the last one is forgotten.
    function newJournal() {
      menus += 1;
      questList = null;
      questId = none;
      questInstance = 0;
      showOnMap = false;
      panel = [];
      forgetListing();
      category = -1;
      settingsList = null;
      binding = false;
    }

    const unfinished = (objective) => !objective.hidden && !objective.completed && !objective.failed;
    const untold = (what, ask) => game.note(`${what}. The plugin tells the page nothing: it shows the next time the page asks ("${ask}")`);

    return {
      // The tab the game opened the Journal on, whether it has shut the other tabs, and the keys that close the
      // Journal as they opened it. A page that comes back up is on the tab the player left it on.
      state() {
        const fresh = !built;
        if (fresh) {
          built = true;
          newJournal();
          tab = data.tab >= 0 && data.tab < tabNames.length ? data.tab : 0;
        }
        return { tab, tabsDisabled: truth(data.tabsDisabled), closeKeys: data.closeKeys ?? [] };
      },

      // "tab|<0 to 2>": the page went to that tab. "<tab>|<anything>": for that tab's own code.
      onPage(message) {
        if (message.startsWith('tab|')) {
          const to = leading(message.slice(4));
          if (to !== null && to >= 0 && to < tabNames.length) tab = to;
          return;
        }
        const bar = message.indexOf('|');
        const name = bar < 0 ? message : message.slice(0, bar);
        const rest = bar < 0 ? '' : message.slice(bar + 1);
        if (name === 'quests') onQuests(rest);
        else if (name === 'stats') onStats(rest);
        else if (name === 'system') onSystem(rest);
      },

      // The game keeps the tab the Journal closed on and the quest selected, and opens the Journal on them
      // next time.
      closed() {
        for (const timer of timers) clearTimeout(timer);
        timers.clear();
        data.tab = closedOn ?? tab;
        closedOn = null;
        if (questId !== none) quests.kept = { formID: questId, instance: questInstance };
        built = false;
      },

      events: [
        {
          id: 'objectiveCompleted',
          label: 'A quest moves on: an objective is completed',
          run() {
            const quest = quests.list.find((q) => q.active && !q.completed && q.objectives?.some(unfinished)) ?? quests.list.find((q) => !q.completed && q.objectives?.some(unfinished));
            if (!quest) return game.note('no quest has an objective to complete');
            const objective = quest.objectives.find(unfinished);
            objective.completed = true;
            const next = quest.objectives.find((o) => o.hidden);
            if (next) delete next.hidden;
            else if (!quest.objectives.some(unfinished)) Object.assign(quest, { completed: true, active: false });
            untold(`"${objective.text}" of "${quest.text}" is completed${next ? `, and "${next.text}" is given` : quest.completed ? ', and so is the quest' : ''}`, 'quests|open');
          },
        },
        {
          id: 'questAdded',
          label: 'A quest is added',
          run() {
            const quest = quests.waiting.shift();
            if (!quest) return game.note('no quest waits to start in this scenario');
            quests.list.unshift(quest);
            untold(`"${quest.text}" is added to the quests`, 'quests|open');
          },
        },
        {
          id: 'statChanged',
          label: 'A stat goes up',
          run() {
            const all = stats.categories.flatMap((category) => category.stats ?? []);
            const stat = all.find((found) => found.text === 'Locations Discovered') ?? all.find((found) => typeof found.value === 'number');
            if (!stat) return game.note('there is no stat to count up');
            stat.value = number(stat.value, 0) + 1;
            untold(`"${stat.text}" is now ${stat.value}`, 'stats|list');
          },
        },
        {
          id: 'settingChanged',
          label: 'A setting is changed outside the page',
          run() {
            const all = system.settings.flatMap((found) => found.entries ?? []);
            const entry = all.find((found) => found.text === '$Difficulty') ?? all.find((found) => found.movieType === 1 && found.options?.length);
            if (!entry) return game.note('there is no setting with choices to change');
            entry.value = (number(entry.value, 0) + 1) % entry.options.length;
            untold(`"${shown(entry.text)}" is now "${shown(entry.options[entry.value])}"`, 'system|settings|list|<category>');
          },
        },
        {
          id: 'partyPortraits',
          label: 'Party portraits appear in Lodestar Settings',
          run() {
            lodestarPortraits.splice(
              0,
              lodestarPortraits.length,
              { form: 20, name: 'Vulkus', file: '', player: true, nearby: true, pending: false, locked: false, custom: false },
              { form: 0x01000803, name: 'Halja Wolf-Sister', file: '', player: false, nearby: true, pending: false, locked: false, custom: false },
              { form: 0x02001018, name: 'Kelsa Iceheart', file: '', player: false, nearby: false, pending: false, locked: false, custom: false },
            );
            tellPage('lodestar', lodestarAnswer());
          },
        },
        {
          id: 'saveAppeared',
          label: 'The game makes an autosave',
          run() {
            const save = makeSave('Autosave');
            untold(`'${save.file}' is the engine's newest save`, 'system|saves|load');
          },
        },
        {
          id: 'savesApart',
          label: "The engine's list of saves is in another order than the list's, or back",
          run() {
            otherOrder = !otherOrder;
            untold(`the engine's list is ${otherOrder ? 'in another order: the rows are told nothing by their files' : "in the list's order again"}`, 'system|saves|load');
          },
        },
        {
          id: 'saveShut',
          label: 'The game shuts saving, or opens it again',
          run() {
            // RefreshSystemButtons: the movie asks what is shut, and the page gets the tab's list anew.
            shut.save = !shut.save;
            say({ entries: entries() });
          },
        },
        {
          id: 'deviceChanged',
          label: 'The player goes from the keyboard to the pad, or back',
          run() {
            controls.device = controls.device === 'gamepad' ? 'keyboard' : 'gamepad';
            untold(`the game lists the bindings of the ${controls.device}`, 'system|controls|list');
          },
        },
      ],
    };
  },
};
