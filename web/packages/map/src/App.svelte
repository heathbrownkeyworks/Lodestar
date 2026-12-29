<script>
  // The map's bar: which map is up, the date, and the key hints along the bottom of the map, in place of the
  // bar of the game's own map movie. The bar takes no input: the map under it keeps the mouse and the keys,
  // so the hints only say what the game's keys do. The plugin sends the bar on 'map' as JSON whenever it has
  // changed, and an empty text when it hides the view:
  //   { date, mode: 0 the world map | 1 the local map | 2 the location search, pad: is a pad in use,
  //     search: Lodestar's location search is up in place of the movie's,
  //     find: the map has a location search to open with F (the game's own map movie has none),
  //     keys: { localMap: ['KeyL'], playerPosition: ['KeyE'], journal: ['KeyJ'] } }
  //
  // The same page draws Lodestar's location search, on a second view of it that takes the keys and the mouse
  // while the search is up (Finder.svelte). The plugin sends it the map's places on 'places' as JSON, and an
  // empty text when it takes the search down:
  //   { places: [{ index, name, type, found }], loading }
  // The page answers on 'finder': 'pick|<index>' to have the game show that place on the map, or 'close' to go
  // back to the map. The bar's view never hears 'places', and the search's never hears 'map'.
  import { onMount } from 'svelte';
  import { bridge, connectCore, keyLabel, padLabel } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Finder from './Finder.svelte';
  import LocalFrame from './LocalFrame.svelte';
  import Tooltip from './Tooltip.svelte';

  // What each of the game's three modes is called, and its painted icon.
  const modes = [
    { name: 'World map', art: 'hub-map' },
    { name: 'Local map', art: 'map-door' },
    { name: 'Find a location', art: 'search' },
  ];

  let bar = $state(null);
  let find = $state(null);
  let tip = $state(null);
  let localFrame = $state(null);

  bridge.onRaw('map', (raw) => {
    bar = raw ? JSON.parse(raw) : null;
    if (!bar) {
      tip = null;
      localFrame = null;
    }
  });

  bridge.onRaw('places', (raw) => {
    find = raw ? JSON.parse(raw) : null;
  });

  bridge.onRaw('markerTip', (raw) => {
    tip = raw ? JSON.parse(raw) : null;
  });

  bridge.onRaw('localFrame', (raw) => {
    localFrame = raw ? JSON.parse(raw) : null;
  });

  const mode = $derived(modes[bar?.mode] ?? modes[0]);

  // The hints the game's own bar shows in each mode, in its order. The keys of the location search (F to
  // open it, Space to type) and the mouse's part are fixed in the game's map; the pad's buttons are fixed too.
  // A hint with nothing to press on the device in hand, as one whose key the player has unbound, is left out
  // here, so that the bar never opens on the mark that stands between two hints.
  // While Lodestar's search is up the keys are its own, and the hints are what they do there.
  const hints = $derived.by(() => {
    if (!bar) return [];
    if (bar.mode === 2 && bar.search) {
      return [
        { keys: ['Up', 'Down'], pad: ['dpad'], label: 'Choose' },
        { keys: ['Enter'], pad: [padLabel('accept')], label: 'Show on map' },
        { keys: ['Esc'], pad: [padLabel('cancel')], label: 'Back' },
      ];
    }
    const keys = bar.keys ?? {};
    const padKeys = bar.padKeys ?? {};
    const caps = bar.pad ? 'pad' : 'keys';
    const world = bar.mode !== 1 && bar.mode !== 2;
    const search = bar.mode === 2;
    const key = (codes) => (codes?.[0] ? [keyLabel(codes[0])] : []);
    const padOf = (codes, fallback) => (codes?.length ? codes : fallback ? [fallback] : []).filter(Boolean);
    return [
      { keys: key(keys.localMap), pad: padOf(padKeys.localMap, padLabel('secondary')), label: world ? 'Local map' : 'World map' },
      { keys: key(keys.journal), pad: padOf(padKeys.journal, 'Start'), label: 'Journal' },
      !search && { keys: ['Wheel'], pad: (padKeys.zoomOut?.length && padKeys.zoomIn?.length) ? [padKeys.zoomOut[0], padKeys.zoomIn[0]] : ['LT', 'RT'], label: 'Zoom' },
      !search && { keys: key(keys.playerPosition), pad: padOf(padKeys.playerPosition, padLabel('tertiary')), label: 'Current location' },
      !search && bar.find !== false && { keys: ['F'], pad: [], label: 'Find location' },
      world && { keys: ['Click'], pad: padOf(null, padLabel('accept')), label: 'Set destination' },
      search && { keys: ['Space'], pad: [], label: 'Search' },
    ].filter((hint) => hint && hint[caps].length);
  });

  onMount(() => connectCore());
</script>

{#if bar || find}
  <Screen scrim={false}>
    {#if bar && bar.mode === 1 && localFrame}
      <LocalFrame frame={localFrame} />
    {/if}
    {#if bar && !bar.search && !find && tip}
      <Tooltip {tip} />
    {/if}
    {#if bar}
      <div class="shade"></div>
      <div class="foot">
        <!-- The game says whether a pad is in use: the page has no input of its own to tell by. -->
        <HintBar {hints} device={bar.pad ? 'pad' : 'keys'}>
          {#snippet left()}
            <div class="where">
              {#key mode.name}
                <span class="art"><Art name={mode.art} size={46} glow /></span>
              {/key}
              <div class="words">
                {#key mode.name}<div class="mode">{mode.name}</div>{/key}
                {#if bar.date}
                  {#key bar.date}<div class="date">{bar.date}</div>{/key}
                {/if}
              </div>
            </div>
          {/snippet}
        </HintBar>
      </div>
    {/if}
    {#if find}
      <Finder places={find.places ?? []} loading={!!find.loading} onpick={(place) => bridge.send('finder', `pick|${place.index}`)} onclose={() => bridge.send('finder', 'close')} />
    {/if}
  </Screen>
{/if}

<style>
  /* The foot of the map is darkened, so that the bar reads over snow and cloud as over a forest. */
  .shade {
    position: absolute;
    right: 0;
    bottom: 0;
    left: 0;
    height: calc(var(--uf) * 210);
    background: linear-gradient(0deg, rgba(var(--ls-canvas-rgb), .94), rgba(var(--ls-canvas-rgb), .78) 38%, rgba(var(--ls-canvas-rgb), 0));
    pointer-events: none;
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* Along the bottom edge, where the game's bar is: where it stands and how wide it is are the frame, in full
     units (--uf); what is in it is at the UI scale (--u). */
  .foot {
    position: absolute;
    right: calc(var(--uf) * 64);
    bottom: calc(var(--uf) * 18);
    left: calc(var(--uf) * 64);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  /* Which map this is and the date, at the left of the hints. */
  .where {
    display: flex;
    align-items: center;
    max-width: calc(var(--u) * 640);
    padding: calc(var(--u) * 8) 0;
  }

  .art {
    flex: none;
    margin-right: calc(var(--u) * 14);
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  .words {
    min-width: 0;
  }

  .mode {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-gold-lit);
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* A date of any length keeps to its line. */
  .date {
    margin-top: calc(var(--u) * 2);
    overflow: hidden;
    font-size: var(--ls-text-body);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
    animation: ls-fade var(--ls-t3) ease both;
  }
</style>
