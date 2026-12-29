// The plugin's side of the Sleep/Wait menu (src/surfaces/sleep/Sleep.cpp), for the harness.
// The scenario's data is the state the page is shown: { sleeping, time, hours, max, waiting }. What it leaves
// out is filled in as the plugin does (hours 1, max 24, not waiting, an empty time).
// Optional:
//   "times"        the game's clock for each hour that passes after the first; without it the clock stays
//   "state.hour"   wanted from the plugin and not sent today (docs/contracts/sleep.md): the hour of the day.
//                  A scenario without it is the plugin as it is.
//   "state": null  the plugin's {}: the menu is not open, and the page draws nothing
export default {
  title: 'Sleep / Wait',
  page: 'sleep',
  kind: 'menu',
  pad: 'keys',

  start(data, game) {
    const open = data.state !== null;
    const state = { sleeping: false, time: '', hours: 1, max: 24, waiting: false, ...data.state };
    const times = data.times ?? [];
    let passed = 0;
    let timer = 0;

    // An hour passes: the game takes it off the slider, and closes the menu after the last.
    function pass() {
      state.hours -= 1;
      state.time = times[passed++] ?? state.time;
      if (state.hour !== undefined) state.hour = (state.hour + 1) % 24;
      if (state.hours <= 0) {
        state.waiting = false;
        game.close();
        return false;
      }
      game.update({ ...state });
      return true;
    }

    // The game takes an hour off each second while they pass.
    function tick() {
      if (pass()) timer = setTimeout(tick, 1000);
    }

    return {
      state: () => (open ? { ...state } : {}),

      // "ok|<hours>"
      onPage(message) {
        const hours = Number(message.match(/^ok\|(\d+)$/)?.[1]);
        if (!open || !hours || state.waiting) return;
        state.waiting = true;
        state.hours = Math.min(Math.max(hours, 1), state.max);
        game.update({ ...state });
        timer = setTimeout(tick, 1000);
      },

      // Leaving while the hours pass stops them.
      closed() {
        clearTimeout(timer);
        state.waiting = false;
        state.hours = 1;
      },

      events: [
        {
          id: 'clock',
          label: 'The clock moves on a minute',
          run() {
            state.time = state.time.replace(/(\d+):(\d\d)/, (all, h, m) => `${h}:${String((Number(m) + 1) % 60).padStart(2, '0')}`);
            if (state.hour !== undefined) state.hour = (state.hour + 1 / 60) % 24;
            game.update({ ...state });
          },
        },
        {
          id: 'hour',
          label: 'An hour passes (while they pass)',
          run() {
            if (state.waiting) pass();
          },
        },
        {
          id: 'bed',
          label: 'The game says sleeping, not waiting (SetSleeping)',
          run() {
            state.sleeping = !state.sleeping;
            game.update({ ...state });
          },
        },
        {
          id: 'limit',
          label: 'The most the slider takes is halved',
          run() {
            state.max = Math.max(1, Math.floor(state.max / 2));
            game.update({ ...state });
          },
        },
      ],
    };
  },
};
