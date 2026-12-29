// The plugin's side of the place name (src/surfaces/banners/Banners.cpp, g_placeView), for the harness.
// The name of the place the player has come to goes to the page on 'place' as "<number>|<name>", and the view
// is shown. The page says 'idle' with the number when the name has had its time, and the view is hidden then,
// unless a newer name has come meanwhile.
// The scenario's data:
//   names        the game's calls of SetLocationName, in turn. The first comes as the page can draw
//   first        false starts with no name up
//   discovered   the name of the place the 'discover' event finds
export default {
  title: 'Place name',
  page: 'place',
  kind: 'hud',

  start(data, game) {
    const names = data.names ?? [];
    let on = true; // the surface is switched on: the tap takes the movie's calls
    let seq = 0; // of the name the page has now
    let up = false;
    let turn = 0;

    // SetLocationName(name). A call with no name is not taken: the game's own movie gets it.
    function show(name) {
      if (!on) {
        game.note(`the surface is off: the game's own movie draws the name: "${name}"`);
        return;
      }
      if (!name) {
        game.note("SetLocationName with no name is left to the game's own movie: the page hears nothing");
        return;
      }
      up = true;
      game.show('place', `${++seq}|${name}`);
    }

    const next = () => (names.length ? names[turn++ % names.length] : '');

    return {
      ready() {
        if (data.first !== false) show(next());
      },

      // A late answer must not hide the view under a newer name.
      onSend(channel, argument) {
        if (channel !== 'idle' || !/^\d/.test(argument)) return;
        if (up && parseInt(argument, 10) === seq) {
          up = false;
          game.hide('place');
        }
      },

      events: [
        { id: 'enter', label: 'The player comes to the next place', run: () => show(next()) },
        {
          id: 'discover',
          label: 'A place is discovered',
          run() {
            const name = data.discovered ?? next();
            game.note(`the "Discovered" banner for "${name}" is the banners view's: here only the name comes`);
            show(name);
          },
        },
        {
          id: 'through',
          label: 'Two places, one straight after the other',
          run() {
            show(next());
            show(next());
          },
        },
        { id: 'cleared', label: 'The game sets no name', run: () => show('') },
        {
          id: 'off',
          label: 'Banners are switched off',
          run() {
            on = false;
            up = false;
            game.hide('place');
          },
        },
        { id: 'on', label: 'Banners are switched on again', run: () => (on = true) },
      ],
    };
  },
};
