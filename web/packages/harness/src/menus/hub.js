// The plugin's side of the Tab menu (src/surfaces/hub/Hub.cpp), for the harness.
// The scenario's data is what the plugin reads and keeps:
//   player      { level, xp, levelThreshold }: the level, and the experience toward the next one. Without the
//               last two the game has no skill data and the page gets the level alone; without player, nothing.
//   date        the game's date and time, as the calendar writes it
//   history     the session's notifications, oldest first: [ { text, when } ]
//   arriving    the notifications the 'notification' event brings, one each time
//   cheats      Enable Cheats (core.cheats); on unless the scenario says false
//   character   the Character Sheet as the plugin reads it (docs/contracts/hub.md, update { character })
//   followers   the followers' sheets as the plugin reads them (update { followers }); none when left out
export default {
  title: 'Tab menu',
  page: 'hub',
  kind: 'menu',
  pad: 'keys',

  start(data, game) {
    const history = data.history ?? [];
    const arriving = data.arriving ?? [];
    let arrived = 0;

    // What the game's own menu opens for each entry (HighlightMenu, then OpenHighlightedMenu).
    const entries = { skills: 'the Skills menu', magic: 'the Magic menu', items: 'the Inventory', map: 'the Map' };

    // History keeps the newest 200 lines, and no line without text.
    const most = 200;
    function addLine(text, when) {
      if (!text) return;
      if (history.length >= most) history.shift();
      history.push({ text, when });
    }

    return {
      // The level, how far the next one is, whether one waits to be taken, and the date.
      state() {
        const state = {};
        const player = data.player;
        if (!player) return state;
        state.cheats = data.cheats !== false;
        state.level = player.level;
        if (player.xp !== undefined && player.levelThreshold !== undefined) {
          const needed = player.levelThreshold;
          state.progress = needed > 0 ? Math.min(Math.max(player.xp / needed, 0), 1) : 0;
          state.levelUp = needed > 0 && player.xp >= needed;
        }
        if (data.date !== undefined) state.date = data.date;
        return state;
      },

      // "history", "character", "followers", "racemenu", "cheats|mod", "cheats|item", "open|<id>"
      onPage(message) {
        if (message === 'history') {
          game.update({ history: [...history].reverse() });
        } else if (message === 'character') {
          if (data.character) game.update({ character: data.character });
        } else if (message === 'followers') {
          game.update({ followers: data.followers ?? [] });
        } else if (message === 'racemenu') {
          // The plugin closes the Tab menu and runs showracemenu once it is closed.
          game.note('the game closes the Tab menu and opens RaceMenu (showracemenu)');
          game.close();
        } else if (message === 'cheats|mod' || message === 'cheats|item') {
          // Ignored when cheats are off, as the plugin does. Otherwise it closes the Tab menu and, once it is
          // closed, opens the Cheat Menu.
          if (data.cheats === false) return;
          game.note(`the game closes the Tab menu and opens the Cheat Menu on ${message === 'cheats|mod' ? 'Mod Search' : 'Item Search'}`);
          game.close();
        } else if (message.startsWith('open|')) {
          const opens = entries[message.slice(5)];
          if (!opens) return;
          // The page steps aside for the menu, and leaving that menu closes the Tab menu too.
          game.note(`the game opens ${opens}`);
          game.close();
        }
      },

      events: [
        {
          id: 'notification',
          label: 'A notification comes (the page hears when it next asks for the history)',
          run() {
            const line = arriving.length ? arriving[arrived++ % arriving.length] : { text: 'Quicksaving...', when: '' };
            addLine(line.text, line.when);
          },
        },
        {
          id: 'levelReady',
          label: 'Experience comes in: a level waits to be taken (the page hears when it next comes up)',
          run() {
            if (data.player?.levelThreshold !== undefined) data.player.xp = data.player.levelThreshold;
          },
        },
      ],
    };
  },
};
