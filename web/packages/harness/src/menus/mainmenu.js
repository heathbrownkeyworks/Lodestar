// The plugin's side of the main menu, for the harness: what docs/contracts/mainmenu.md says the plugin does
// (src/surfaces/mainmenu), with the list of saves as the Journal's stand-in has it (journal.js), only plainer:
// the engine's list and the movie's are one here, and Load lists the saves of the character played last at
// once, where the plugin has the game list the characters first and then asks for that character's.
//
// The scenario's data:
//   entries   the menu's entries as the page is shown them: { id, text, disabled, game }
//   version   the game's version, as the game prints it
//   saves     the engine's saves, newest first, as in the Journal's fixture: { file, text, fileNum, read,
//             warning, shot }. The first is the one Continue loads. "shot": false is a save whose picture
//             cannot be read.
//   allRow    the game's list of characters has a row of its own for every character's saves
//   batch, batchMs, readMs   the saves the game lists at a time, the wait between two batches, and how long
//             it takes to read one save
import { fromName, local, picture } from '../fake/saves.js';

const everyCharacter = 4294967295; // the flags, and the id, of "every character's saves"

// Every plain value (text, number, yes or no) of an object the game hands a movie.
const plain = (object) => Object.fromEntries(Object.entries(object ?? {}).filter(([, value]) => ['string', 'number', 'boolean'].includes(typeof value)));

const whole = (text) => (/^\d+$/.test(text ?? '') ? Number(text) : null);

export default {
  title: 'Main menu',
  page: 'mainmenu',
  kind: 'menu',
  pad: 'actions',

  start(data, game) {
    const saves = data.saves ?? [];
    const size = data.batch ?? 30;
    let resumed = false; // the page is to come back up where it was
    let holds = 'nothing'; // what the list is of: 'saves', 'characters', or 'nothing' while it is closed
    let rows = []; // the list: saves of the engine's, or characters
    let activeChar = 'all'; // numeric character ID or 'all'
    let asked = -1; // the row the game was asked about
    let mayLoad = -1; // the row the game said may be loaded
    const timers = new Set();

    function later(run, ms = 0) {
      const timer = setTimeout(() => {
        timers.delete(timer);
        run();
      }, ms);
      timers.add(timer);
    }

    function forget() {
      for (const timer of timers) clearTimeout(timer);
      timers.clear();
      holds = 'nothing';
      rows = [];
      activeChar = 'all';
      asked = -1;
      mayLoad = -1;
    }

    const refuse = (why) => game.note(`refused: ${why}`);
    const characterOf = (save) => (fromName(save.file)?.character ?? '').toUpperCase();

    // Sidebar summary matching Saves::BuildCharacterSidebar + CharacterStats: newest-played first, with counts.
    function characterListOf(selected) {
      const byId = new Map();
      for (const save of saves) {
        const hex = characterOf(save);
        if (!hex) continue;
        const id = parseInt(hex, 16);
        const existing = byId.get(id);
        if (existing) existing.count += 1;
        else byId.set(id, { id, text: save.read?.name ?? fromName(save.file)?.name ?? '', count: 1 });
      }
      return { total: saves.length, selected, items: [...byId.values()] };
    }

    // A save's row for the page: its text, and what the name of its file tells.
    function rowOf(save) {
      const named = fromName(save.file);
      return {
        ...plain({ text: save.text, fileNum: save.fileNum }),
        ...(named ? { file: { name: named.name, level: named.level, played: named.minutes, saved: local(named.made) } } : {}),
      };
    }

    const shotOf = (save) => (save.shot === false ? null : { src: picture(save.file), width: 320, height: 192 });

    // The save Continue loads: the newest, as the plugin reads it from its file.
    function lastOf() {
      const newest = saves[0];
      if (!newest) return null;
      const { text, file } = rowOf(newest);
      return { text, ...(file ? { file } : {}), ...plain({ raceName: newest.read?.raceName }), shot: shotOf(newest) };
    }

    // The entries as the game's movie has them now: with no save left, Continue and Load are shut.
    const entriesOf = () => (data.entries ?? []).map((e) => ((e.id === 'continue' || e.id === 'load') && !saves.length ? { ...e, disabled: true } : e));

    // The game fills the list a batch at a time, and the page is told after each.
    function fill(character) {
      for (const timer of timers) clearTimeout(timer);
      timers.clear();
      holds = 'saves';
      rows = character === null ? [...saves] : saves.filter((save) => characterOf(save) === character);
      asked = -1;
      mayLoad = -1;
      let read = 0;
      const batch = () => {
        const from = read;
        read = Math.min(rows.length, read + size);
        game.update({ saves: { saving: false, characters: false, from, rows: rows.slice(from, read).map(rowOf), processed: read, total: rows.length } });
        if (read < rows.length) later(batch, data.batchMs ?? 60);
      };
      later(batch);
    }

    // The characters there are saves of, the one played last first.
    function fillCharacters() {
      const seen = new Map();
      for (const save of saves) {
        const id = characterOf(save);
        if (id && !seen.has(id)) seen.set(id, { text: save.read?.name ?? fromName(save.file)?.name ?? '', id: parseInt(id, 16), flags: 0 });
      }
      holds = 'characters';
      rows = [...(data.allRow ? [{ text: '$ShowAllSave', id: everyCharacter, flags: everyCharacter }] : []), ...seen.values()];
      asked = -1;
      mayLoad = -1;
      game.update({ saves: { saving: false, characters: true, from: 0, rows, processed: 0, total: 0 } });
    }

    const save = (row) => (holds === 'saves' && row !== null ? rows[row] : undefined);

    // The page steps aside for something of the game's above it, and comes back where it was.
    function aside(text, buttons, then) {
      game.messageBox(text, buttons).then((chosen) => {
        if (chosen < 0) return;
        then?.(chosen);
        resumed = true;
        game.reopen();
      });
    }

    function leave(what) {
      game.note('sound: UIMenuOK');
      game.note(`${what}: a loading screen, which ends the menu. The harness keeps the menu it has`);
      game.close();
    }

    return {
      state() {
        const state = {
          entries: entriesOf(),
          last: lastOf(),
          version: data.version ?? '',
          resumed,
          mayLoad: resumed ? mayLoad : -1,
          warnings: data.warnings ?? [],
        };
        resumed = false;
        return state;
      },

      onPage(message) {
        const [what, ...rest] = message.split('|');
        const arg = rest.join('|');
        const row = whole(arg);
        const entry = (id) => entriesOf().find((e) => e.id === id && !e.disabled);

        if (what === 'continue') {
          if (!entry('continue') || !saves.length) return refuse('there is no save to continue from');
          leave(`the game loads '${saves[0].file}'`);
        } else if (what === 'new') {
          if (!entry('new')) return refuse('the game has it shut');
          leave('the game starts a new game');
        } else if (what === 'quit') {
          if (!entry('quit')) return refuse('the game has it shut');
          game.note('the game quits to the desktop. The harness keeps the menu it has');
          game.close();
        } else if (what === 'game') {
          const own = entry(arg);
          if (!own?.game) return refuse(`'${arg}' is not an entry of the game's own`);
          aside(`The game's own menu for "${own.text ?? own.id}" is up, over the main menu.`, ['Close it']);
        } else if (what === 'saves') {
          if (arg !== 'load' || !entry('load')) return refuse('no list to load from');
          const newestHex = saves.length ? characterOf(saves[0]) : '';
          activeChar = newestHex ? parseInt(newestHex, 16) : 'all';
          game.update({ characterList: characterListOf(activeChar) });
          fill(newestHex || null);
        } else if (what === 'characters') {
          if (holds === 'nothing') return refuse('no list is open');
          later(fillCharacters);
        } else if (what === 'character' && arg === 'all') {
          if (holds === 'nothing') return refuse('no list is open');
          activeChar = 'all';
          game.update({ characterList: characterListOf('all') });
          fill(null);
        } else if (what === 'character' && arg.startsWith('id|')) {
          if (holds === 'nothing') return refuse('no list is open');
          const id = whole(arg.slice(3));
          if (id === null) return refuse('bad character id');
          activeChar = id;
          game.update({ characterList: characterListOf(id) });
          fill(id.toString(16).toUpperCase().padStart(8, '0'));
        } else if (what === 'character') {
          if (holds !== 'characters' || !rows[row]) return refuse('no such character in the list');
          const id = rows[row].id;
          activeChar = id === undefined || id === everyCharacter ? 'all' : id;
          fill(id === undefined || id === everyCharacter ? null : id.toString(16).toUpperCase().padStart(8, '0'));
        } else if (what === 'list') {
          if (holds === 'saves') game.update({ saves: { saving: false, characters: false, from: 0, rows: rows.map(rowOf), processed: rows.length, total: rows.length } });
          else if (holds === 'characters') game.update({ saves: { saving: false, characters: true, from: 0, rows, processed: 0, total: 0 } });
        } else if (what === 'detail') {
          const read = save(row);
          if (!read) return;
          later(() => {
            if (save(row) !== read) return;
            const shot = shotOf(read);
            game.update({ detail: { ...plain({ text: read.text, fileNum: read.fileNum }), ...plain(read.read), row }, shot: shot && { row, ...shot }, fileless: false });
          }, data.readMs ?? 30);
        } else if (what === 'ask') {
          const wanted = save(row);
          if (!wanted) return refuse('no such save to load');
          asked = row;
          mayLoad = -1;
          if (wanted.read?.corrupt) {
            aside('This save appears to be corrupt and cannot be loaded.', ['OK'], () => (asked = -1));
          } else if (wanted.warning) {
            aside(wanted.warning, ['Yes', 'No'], (chosen) => {
              mayLoad = chosen === 0 ? asked : -1;
              asked = -1;
            });
          } else {
            mayLoad = row;
            asked = -1;
            game.update({ mayLoad });
          }
        } else if (what === 'load') {
          if (!save(row) || mayLoad !== row) return refuse('the game has not said this save may be loaded');
          leave(`the game loads '${rows[row].file}'`);
        } else if (what === 'noload') {
          asked = -1;
          mayLoad = -1;
        } else if (what === 'delete') {
          const gone = save(row);
          if (!gone) return refuse('no such save to delete');
          saves.splice(saves.indexOf(gone), 1);
          rows.splice(row, 1);
          asked = -1;
          mayLoad = -1;
          game.note(`the game deletes '${gone.file}'`);
          game.update({ idle: true });
          game.update({ saves: { saving: false, characters: false, from: 0, rows: rows.map(rowOf), processed: rows.length, total: rows.length } });
          // The save Continue loads may be another now, and with no save left the game shuts Continue and Load.
          const nextList = characterListOf(activeChar);
          if (activeChar !== 'all' && !nextList.items.some((c) => c.id === activeChar)) {
            activeChar = 'all';
            nextList.selected = 'all';
          }
          game.update({ entries: entriesOf(), last: lastOf(), characterList: nextList });
        } else if (what === 'stop') {
          forget();
        } else {
          refuse(`the main menu has no message '${message}'`);
        }
      },

      closed: forget,

      events: [
        {
          id: 'notice',
          label: 'A message of the game opens above the menu',
          run() {
            aside('Some of your Creations could not be loaded.', ['OK']);
          },
        },
        {
          id: 'setup',
          label: 'The game sets its menu up anew, with no save left',
          run() {
            saves.length = 0;
            forget();
            game.update({ entries: entriesOf(), last: lastOf(), version: data.version ?? '' });
          },
        },
        {
          id: 'compatWarnings',
          label: 'Startup compatibility warnings (SkyUI + MCM Recorder)',
          run() {
            game.update({
              warnings: [
                {
                  id: 'skyui',
                  title: 'SkyUI is still enabled',
                  detail: "Full SkyUI_SE.esp and SkyUI_SE.bsa are active. Lodestar replaces SkyUI outright and ships its own stand-in SkyUI_SE.esp — disable SkyUI in your mod manager.",
                  severity: 'error',
                },
                {
                  id: 'mcmrecorder',
                  title: 'MCM Recorder is still enabled',
                  detail: 'MCMRecorder.esp is active. Lodestar replaces MCM Recorder with built-in MCM Memory — disable MCM Recorder in your mod manager.',
                  severity: 'warning',
                },
              ],
            });
          },
        },
      ],
    };
  },
};
