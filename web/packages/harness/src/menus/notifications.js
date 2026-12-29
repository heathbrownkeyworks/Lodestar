// The plugin's side of the notifications (src/surfaces/notifications/), for the harness.
// Each plain line the game would put in its corner list goes to the page on 'notify' as
// "<number>|<kind>|<text>", and the view is shown. The page's settings go on 'settings', each time the page
// mounts and each time they change. The page says 'idle' with the number of its last line once its last line
// has gone, and the view is hidden then.
// The scenario's data:
//   settings   the "notifications" section of Lodestar.json, where it differs from the defaults
//   words      the game's own words for an item added and removed, where the game is not in English:
//              { added, removed } (its settings sAddItemtoInventory and sRemoveItemfromInventory)
//   lines      the lines that come as soon as the page can draw
//   more       the lines the events bring, in turn
//   item       the line of an item added
//   changed    the settings the 'settings' event changes
import { layoutHeard } from './shared/layout.js';

// NotificationSettings.cpp: each setting's name, its default, and the range the page can draw.
const kSettings = [
  ['holdMs', 5000, 500, 60000],
  ['openMs', 620, 0, 3000],
  ['closeMs', 560, 0, 3000],
  ['rowInMs', 240, 0, 2000],
  ['rowOutMs', 200, 0, 2000],
  ['moveMs', 240, 0, 2000],
  ['maxRows', 3, 1, 3],
];

// What the page is sent (PageSettings): every setting as a whole number inside its range.
function pageSettings(settings) {
  const page = {};
  for (const [name, standard, least, most] of kSettings) {
    const value = typeof settings[name] === 'number' ? settings[name] : standard;
    page[name] = Math.min(Math.max(Math.round(value), least), most);
  }
  return page;
}

// Kinds.h KindOf: what a line is about, told by the game's word that ends it. Nothing for every other line.
function kindOf(line, words) {
  const ends = (word) => !!word && line.length > word.length && line.endsWith(word);
  return ends(words.added) ? 'added' : ends(words.removed) ? 'removed' : '';
}

export default {
  title: 'Notifications',
  page: 'notifications',
  kind: 'hud',

  start(data, game) {
    const settings = { ...data.settings };
    const words = { added: 'Added', removed: 'Removed', ...data.words };
    const more = data.more ?? [];
    let on = true; // the surface is switched on: the tap takes the game's lines
    let seq = 0; // of the last line sent
    let shown = false;
    let last = '';
    let turn = 0;

    // Page::Configure
    const configure = () => game.send('settings', pageSettings(settings));

    // A plain line has come by in the game (Tap.cpp Take, Page::Push).
    function push(text) {
      last = text;
      if (!on) {
        game.note(`the surface is off: the game draws this line itself: "${text}"`);
        return;
      }
      shown = true;
      game.show('notify', `${++seq}|${kindOf(text, words)}|${text}`);
    }

    const next = () => (more.length ? more[turn++ % more.length] : '');

    return {
      // Page.cpp OnReady: the settings, each time the page has mounted. Lines come after.
      ready() {
        configure();
        for (const line of data.lines ?? []) push(line);
      },

      // Page.cpp OnIdle: the view is hidden only when the page closed on the newest line. Nothing is sent.
      onSend(channel, text) {
        if (channel === 'layout') return layoutHeard(game, 'notifications', text);
        if (channel !== 'idle' || !/^\d/.test(text)) return;
        if (shown && parseInt(text, 10) === seq) {
          shown = false;
          game.hide();
        }
      },

      events: [
        { id: 'line', label: 'One line arrives', run: () => push(next()) },
        {
          id: 'burst',
          label: 'Ten lines arrive at once',
          run() {
            for (let i = 0; i < 10; i++) push(next());
          },
        },
        { id: 'item', label: 'An item is added', run: () => push(data.item ?? '') },
        // A mod's line, marked up for the game's movie (seen in the game, 2026-11-26).
        { id: 'learned', label: 'A spell is learned (a mod colours part of the line)', run: () => push(data.learned ?? '') },
        // The game's own check for a line already waiting is before the tap: what reaches it is drawn again.
        { id: 'again', label: 'The last line comes again', run: () => push(last) },
        {
          id: 'settings',
          label: 'The player changes the settings',
          run() {
            Object.assign(settings, data.changed);
            configure();
          },
        },
        {
          id: 'off',
          label: 'Notifications are switched off',
          run() {
            on = false;
            if (shown) {
              shown = false;
              game.hide();
            }
          },
        },
        {
          id: 'on',
          label: 'Notifications are switched on again',
          run() {
            on = true;
            configure();
          },
        },
      ],
    };
  },
};
