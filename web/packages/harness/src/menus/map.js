// The plugin's side of the map's bar (src/surfaces/map/Map.cpp), for the harness.
// The map stays the game's own. As it opens the plugin makes the bar of its movie unseen and shows the page
// over it, with what that bar would show, on 'map' as JSON. It sends again whenever the movie is told
// something that changes the bar (the date, the local map, the location search, a pad taken up), takes the
// page down while the movie hides its bar (the Journal over the map), and hides the view as the map closes.
// The bar's view sends nothing.
//
// The location search. When the movie goes into its location search (setState 2), the plugin makes the
// movie's own search unseen, sends the map's places on 'places' to a second view of the page, which takes the
// keys and the mouse, and sends the bar again with search true. The page answers on 'finder': 'pick|<index>'
// has the movie's search pick that marker, as a click on its row would (the game then shows it on the map and
// goes back to the world map), and 'close' has the movie go back to the world map, as its World Map button
// does. Either way the game leaves the search, and as it does the plugin takes Lodestar's down, gives the keys
// back and puts the movie's own search back as it was. Here one page stands for both views.
// The scenario's data:
//   open     false starts with the map closed
//   movie    what the plugin reads from the map's movie: { date, state, platform }. state: 0 the world map,
//            1 the local map, 2 the location search. platform: 0 keyboard and mouse, anything else a pad
//   keys     the keyboard keys the player has bound: { localMap: ['KeyL'], playerPosition: ['KeyE'],
//            journal: ['KeyJ'] }
//   dates    what the 'date' event has the game set as the date, in turn
//   markers  the movie's markers in its order, each { label, type, undiscovered } (the marker's index is its
//            place here). Its search lists those of type 1 to 59 (MapMenu.CreateMarkers)
//   placing  the movie is still making its markers: only the first half are made until the 'placed' event
//   finder   false: the movie has no location search as Lodestar knows it, which then stays the movie's own
//   gameMovie true: the game's own map movie (no SkyUI, nor a reskin of it), which has no location search at all
export default {
  title: 'Map overlay',
  page: 'map',
  kind: 'hud',
  pad: 'keys', // the location search's view, while it has the keys
  backdrop: 'worldmap',

  start(data, game) {
    // The map's movie, as far as the plugin reads it. barShown is its bar's _visible, which the movie itself
    // turns off while the Journal is over the map.
    const movie = { date: '', state: 0, platform: 0, barShown: true, ...data.movie };
    const keys = data.keys ?? {};
    const dates = data.dates ?? [];
    let on = true; // the surface is switched on
    let open = false; // the game's map is open
    let taken = false; // the open map's bar is unseen and the page stands in for it
    let sent = ''; // what the page shows now. Empty while it is down
    let turn = 0;
    const markers = data.markers ?? [];
    let placing = !!data.placing;
    let finding = false; // Lodestar's search is up in place of the movie's
    let given = false; // the movie's own search is up, and stays so until the movie leaves it
    let listed = []; // what the search was sent

    // The movie's markers its search lists, as the plugin sends them (Places.h): types 1 to 59 with a name,
    // the name without the spaces round it, by name whatever the case, the marker's index between two of one
    // name.
    function places() {
      const made = placing ? markers.slice(0, Math.ceil(markers.length / 2)) : markers;
      return made
        .map((marker, index) => ({ index, name: (marker.label ?? '').trim(), type: marker.type, found: !marker.undiscovered }))
        .filter((place) => place.type > 0 && place.type < 60 && place.name !== '')
        .sort((a, b) => {
          const x = a.name.toLowerCase();
          const y = b.name.toLowerCase();
          return x < y ? -1 : x > y ? 1 : a.index - b.index;
        });
    }

    function sendPlaces() {
      listed = places();
      game.send('places', JSON.stringify({ places: listed, loading: placing }));
    }

    // OpenSearch(): the movie has gone into its search. Lodestar's stands in for it if the movie's is one it
    // knows.
    function openSearch() {
      if (data.finder === false) {
        given = true;
        game.note("the movie's location search is not one Lodestar knows: it stays the movie's own");
        return;
      }
      game.note("the movie's location search is made unseen (_root.locationFinderFader._visible false)");
      finding = true;
      sendPlaces();
      game.takeKeys();
      if (placing) game.note('the movie is still making markers: the plugin looks again every quarter second');
    }

    // EndSearch(): Lodestar's search goes and the movie's own is put back as it was.
    function endSearch() {
      if (!finding) return;
      finding = false;
      listed = [];
      game.giveKeys();
      game.send('places', '');
      game.note(
        movie.state === 2
          ? "the movie's own location search is back in view"
          : "the movie's location search is put back as it was, hidden (locationFinder.hide(true), _visible true)",
      );
    }

    // Follow(): Lodestar's search is up while the movie is in its search, unless the movie's own was given
    // back this time.
    function follow() {
      if (movie.state !== 2) {
        given = false;
        endSearch();
      } else if (!finding && !given) {
        openSearch();
      }
    }

    // GiveBack(): the open map is the game's own again, bar and all.
    function giveBack() {
      endSearch();
      if (taken) {
        taken = false;
        if (open) game.note("the game's own bar is back in view, and its buttons in the mouse's reach");
      }
      sent = '';
      game.hide('map');
    }

    // Tell(): shows the page what the game's bar would show now, or takes the page down while the movie has
    // its bar hidden. Nothing is sent that the page has already.
    function tell() {
      if (!taken || !open) return;
      follow();
      if (!movie.barShown) {
        if (sent) {
          sent = '';
          game.hide('map');
        }
        return;
      }
      const message = JSON.stringify({
        date: movie.date,
        mode: Math.trunc(movie.state),
        pad: movie.platform !== 0,
        search: finding,
        find: true,
        keys: { localMap: keys.localMap ?? [], playerPosition: keys.playerPosition ?? [], journal: keys.journal ?? [] },
      });
      if (message === sent) return;
      game.show('map', message);
      sent = message;
      if (Math.trunc(movie.state) === 1 && data.localFrame) {
        game.send('localFrame', JSON.stringify(data.localFrame));
      } else {
        game.send('localFrame', '');
      }
      if (data.tooltip && !finding) {
        game.send('markerTip', JSON.stringify(data.tooltip));
      } else {
        game.send('markerTip', '');
      }
    }

    // The game tells the map's movie something (SetDateString, ShowJournal, SetPlatform, setState): the
    // movie's own function runs, and the page hears of it after.
    function told(change) {
      if (!open) return;
      Object.assign(movie, change);
      tell();
    }

    function opens() {
      if (open) return;
      open = true;
      movie.barShown = true;
      if (!on || taken) return;
      // Take()
      taken = true;
      game.note("the bar of the game's map is made unseen (its _alpha 0), and its buttons put out of the mouse's reach");
      tell();
    }

    function closes() {
      if (!open) return;
      open = false;
      giveBack();
    }

    // What the page says on 'finder'.
    function onFinder(text) {
      if (!finding) {
        game.note(`not heard: Lodestar's search is not up (${text})`);
        return;
      }
      if (text === 'close') {
        game.note("the movie's World Map button: the game goes back to the world map (ToggleMapCallback)");
        told({ state: 0 });
        return;
      }
      const index = Number(/^pick\|(\d+)$/.exec(text)?.[1] ?? NaN);
      const place = listed.find((one) => one.index === index);
      if (!place) {
        game.note(`not heard: no place ${text.slice(5)} was sent`);
        return;
      }
      game.note(`the movie's search picks "${place.name}" as a click on its row would: it is marked, and SKSE shows it on the map (skse.ShowOnMap(${index}))`);
      game.note(`the game goes back to the world map, centred on ${place.name}`);
      told({ state: 0 });
    }

    return {
      ready() {
        if (data.open !== false) opens();
      },

      onSend(channel, text) {
        if (channel === 'finder') onFinder(text);
      },

      // UI mode ended in the host and not by Lodestar (Escape while the page does not hold it, a load
      // screen): the movie's own search is shown again, still open.
      keysLost() {
        game.note('the search lost the keys: the movie has its own search back');
        given = true;
        endSearch();
        tell();
      },

      events: [
        { id: 'open', label: 'The map opens', run: opens },
        { id: 'close', label: 'The map closes', run: closes },
        { id: 'local', label: 'The local map', run: () => told({ state: 1 }) },
        { id: 'world', label: 'The world map', run: () => told({ state: 0 }) },
        {
          id: 'hoverTip',
          label: 'Hover a map marker',
          run() {
            game.send(
              'markerTip',
              JSON.stringify({
                title: 'Bleak Falls Barrow',
                type: 7,
                unfound: false,
                x: 0.48,
                y: 0.52,
                lines: [{ item: '', value: 'Cleared' }, { item: 'Quest', value: 'Retrieve the Dragonstone' }],
              }),
            );
          },
        },
        {
          id: 'hoverRightTip',
          label: 'Hover a marker near the right edge',
          run() {
            game.send(
              'markerTip',
              JSON.stringify({
                title: 'Windhelm',
                type: 38,
                unfound: true,
                x: 0.88,
                y: 0.35,
                lines: [],
              }),
            );
          },
        },
        { id: 'clearTip', label: 'Move cursor off marker', run: () => game.send('markerTip', '') },
        {
          id: 'showLocalFrame',
          label: 'Show local map frame',
          run() {
            told({ state: 1 });
            game.send(
              'localFrame',
              JSON.stringify({
                title: 'Bleak Falls Temple',
                cleared: 'Cleared',
                left: 0.19,
                top: 0.16,
                width: 0.62,
                height: 0.62,
              }),
            );
          },
        },
        { id: 'search', label: 'The player presses F: the location search', run: () => told({ state: 2 }) },
        {
          id: 'placed',
          label: 'The movie has made every marker',
          run() {
            if (!placing) return;
            placing = false;
            if (finding) sendPlaces();
          },
        },
        { id: 'journal', label: 'The Journal opens over the map', run: () => told({ barShown: false }) },
        { id: 'journalCloses', label: 'The Journal closes, back to the map', run: () => told({ barShown: true }) },
        { id: 'pad', label: 'The player takes up a pad', run: () => told({ platform: 1 }) },
        { id: 'keyboard', label: 'The player goes back to keyboard and mouse', run: () => told({ platform: 0 }) },
        { id: 'date', label: 'The game sets the date again', run: () => told({ date: dates.length ? dates[turn++ % dates.length] : movie.date }) },
        {
          id: 'off',
          label: 'The map overlay is switched off',
          run() {
            on = false;
            giveBack();
          },
        },
        // A map that is open already stays the game's own: the bar is taken as the map next opens.
        { id: 'on', label: 'The map overlay is switched on again', run: () => (on = true) },
      ],
    };
  },
};
