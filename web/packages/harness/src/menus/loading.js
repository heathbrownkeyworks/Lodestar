// The plugin's side of the loading screen's overlay (phase 2: src/surfaces/loading), for the harness. When the
// game's loading menu opens, the plugin reads the player once (the main thread is busy for the rest of the
// load), sends it on 'loading' as JSON and shows the view; when the menu closes it sends an empty text and
// hides it (docs/contracts/loading.md). The page sends nothing.
// The scenario's data:
//   shown    what the plugin sends as the screen opens, as the contract has it
//   others   other loads for the events below, by the event's id, where the scenario wants its own

// What a save loading from the Journal sends, unless the scenario has its own.
const usual = {
  save: { kind: 'save', name: 'Ragna', race: 'Nord', raceId: 'NordRace', level: 27, location: 'Breezehome', played: '061.12.07' },
};

export default {
  title: 'Loading screen',
  page: 'loading',
  kind: 'hud',
  backdrop: 'loading',

  start(data, game) {
    const others = { ...usual, ...data.others };
    const open = (shown) => game.show('loading', JSON.stringify(shown));

    return {
      ready() {
        if (data.shown) open(data.shown);
      },

      events: [
        { id: 'close', label: 'The loading screen closes', run: () => game.hide('loading') },
        { id: 'again', label: 'A loading screen opens (this scenario)', run: () => data.shown && open(data.shown) },
        { id: 'save', label: 'A save loads (header only)', run: () => open(others.save) },
      ],
    };
  },
};
