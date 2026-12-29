<script module>
  // The place last chosen here, by its marker's number and its name: the search opens on it again, until the
  // game quits (the page lives as long as the game does).
  let kept = null;
</script>

<script>
  // The location search: a field that narrows the map's places as the player types, lighting the letters it
  // found, over the list of them with their painted markers. Picking one has the game show it on the map, as
  // its own search does; the plugin then takes the search down. The page has the keys and the mouse while it
  // is up:
  //   typing          narrows the list at once; the best match is chosen. Backspace takes the last letter off
  //   Up, Down        choose (the pad's d-pad and stick are these keys)
  //   Page Up, Down   a window of rows at a time
  //   Enter           show the chosen place on the map (the pad's A)
  //   Escape          clears the field, or with nothing in it goes back to the map (the pad's B)
  //   Tab             goes back to the map
  //   the mouse       a row under it is chosen, a click shows it on the map, a click beside the plate goes back
  //   places    [{ index, name, type, found }] in the game's order: index is the marker's number in the map's
  //             movie, type its marker type, found false for a place seen but not yet discovered
  //   loading   the game is still placing the map's markers: more places may come
  //   onpick(place), onclose()
  //
  // No native text field: the page draws what was typed from the keys it is sent, as the lists' filter does
  // (filter.svelte.js in @lodestar/ui), so nothing hangs on Ultralight giving a field the keys
  // (docs/ultralight-risks.md). A key's letter is its event's key when that is one character, and otherwise
  // read from its code (KeyA is a).
  import { onDestroy, onMount, tick, untrack } from 'svelte';
  import { bridge, figure } from '@lodestar/ui';
  import { placeArt } from '@lodestar/ui/places';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import { kindOf, marks, search } from './find.js';

  let { places = [], loading = false, onpick, onclose } = $props();

  let query = $state('');
  let at = $state(0);
  let done = $state(false); // a place was picked, or the player went back: nothing more is heard
  let wait;
  let list;

  const longest = 32; // letters in the field: as many as it shows, and more than a place's name needs

  const found = $derived(search(places, query));
  const chosen = $derived(found[at]);

  // The row of a place in what is found now, or -1.
  const rowOf = (place) => (place ? found.findIndex((one) => one.index === place.index && one.name === place.name) : -1);

  // More places came (the game was still placing markers): the chosen one stays chosen.
  let last = null;
  $effect(() => {
    places;
    untrack(() => {
      const row = rowOf(last);
      if (row >= 0) at = row;
      else if (at >= found.length) at = Math.max(0, found.length - 1);
    });
  });
  $effect(() => {
    last = chosen ?? last;
  });

  // The letter a key types, or ''.
  function letterOf(event) {
    if (event.ctrlKey || event.altKey || event.metaKey) return '';
    if ([...event.key].length === 1) return event.key;
    const code = /^(?:Key([A-Z])|Digit(\d)|Numpad(\d))$/.exec(event.code);
    if (code) return (code[1] ?? code[2] ?? code[3]).toLowerCase();
    return event.code === 'Space' ? ' ' : '';
  }

  function type(text) {
    query = [...query, ...text].slice(0, longest).join('');
    at = 0; // the best match
  }

  function rub() {
    query = [...query].slice(0, -1).join('');
    at = 0;
  }

  function clear() {
    const was = chosen;
    query = '';
    tick().then(() => (at = Math.max(0, rowOf(was))));
  }

  // The game leaves its search for what was asked, and the plugin then takes this one down. Should it not
  // have, two seconds on, the player can go on here.
  function asked() {
    done = true;
    clearTimeout(wait);
    wait = setTimeout(() => (done = false), 2000);
  }

  function pick(place) {
    if (done || !place) return;
    kept = { index: place.index, name: place.name };
    asked();
    onpick?.(place);
  }

  function leave() {
    if (done) return;
    if (chosen) kept = { index: chosen.index, name: chosen.name };
    asked();
    onclose?.();
  }

  const moves = { ArrowUp: 'up', ArrowDown: 'down', PageUp: 'pageUp', PageDown: 'pageDown' };

  function onKey(event) {
    if (done) return;
    const move = moves[event.code];
    const letter = letterOf(event);
    if (letter) {
      event.preventDefault();
      if (letter !== ' ' || query) type(letter);
    } else if (event.code === 'Backspace') {
      event.preventDefault();
      rub();
    } else if (move) {
      event.preventDefault();
      list?.act(move, event);
    } else if (event.code === 'Enter' || event.code === 'NumpadEnter') {
      event.preventDefault();
      if (!event.repeat) pick(chosen);
    } else if (event.code === 'Escape') {
      event.preventDefault();
      if (event.repeat) return;
      if (query) clear();
      else leave();
    } else if (event.code === 'Tab') {
      event.preventDefault();
      if (!event.repeat) leave();
    }
  }

  // A click beside the plate goes back to the map.
  function onBackdrop(event) {
    if (event.target === event.currentTarget) leave();
  }

  onMount(() => {
    // Escape and the pad's B come to the page while the search is up: the first clears the field.
    bridge.send('__escapecapture', '1');
    const row = rowOf(kept);
    at = row >= 0 ? row : Math.max(0, found.findIndex((one) => one.name === kept?.name));
    window.addEventListener('keydown', onKey);
  });

  onDestroy(() => {
    window.removeEventListener('keydown', onKey);
    clearTimeout(wait);
    bridge.send('__escapecapture', '0');
  });
</script>

<!-- svelte-ignore a11y_no_static_element_interactions, a11y_click_events_have_key_events -->
<div class="finder" onmousedown={onBackdrop}>
  <div class="column">
    <Panel art="hub-map" kicker="World map" title="Find a location" tone="deep" flush>
      {#snippet aside()}
        <div class="count">
          {#if query}{figure(found.length)} of {figure(places.length)}{:else}{figure(places.length)} {places.length === 1 ? 'place' : 'places'}{/if}
        </div>
      {/snippet}
      <div class="search" class:typed={query} role="searchbox" aria-label="Find a location">
        <span class="glass"><Icon name="search" size={22} /></span>
        <span class="entry">
          {#if query}<span class="query">{query}</span>{/if}<span class="caret"></span>{#if !query}<span class="hint">Type a place's name</span>{/if}
        </span>
        {#if query}<span class="clear">Esc clears</span>{/if}
      </div>
      <div class="rows">
        <List bind:this={list} items={found} bind:selected={at} rowHeight={62} key={(place) => `${place.index}|${place.name}`} onpick={pick} label="Places">
          {#snippet row(place, { selected })}
            <div class="place" class:selected class:unfound={!place.found}>
              <span class="art"><Art name={place.art || placeArt(place.type, place.name)} size={40} glow lit={selected} /></span>
              <span class="text">
                <span class="name">
                  {#each marks(place.name, query) as piece}{#if piece.hit}<mark>{piece.text}</mark>{:else}{piece.text}{/if}{/each}
                </span>
                <span class="kind">{kindOf(place.type)}{#if !place.found}<span class="dot"></span>Not yet discovered{/if}</span>
              </span>
            </div>
          {/snippet}
          {#snippet empty()}
            {#if loading}
              <Spinner label="Placing the map's markers" />
            {:else if places.length}
              <Empty icon="search" title="No place by that name" note={`Nothing on the map is called “${query.trim()}”.`} />
            {:else}
              <Empty icon="search" title="No places yet" note="Places you have found or seen are marked on the map." />
            {/if}
          {/snippet}
        </List>
      </div>
      {#if loading && found.length}
        <div class="loading"><span class="pulse"></span>More places are being marked</div>
      {/if}
    </Panel>
  </div>
</div>

<style>
  /* The whole screen is the search's while it is up: a click beside the plate goes back to the map. The map
     is left in view, darkened a little at the left, behind the plate. */
  .finder {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background: linear-gradient(90deg, rgba(var(--ls-canvas-rgb), .62), rgba(var(--ls-canvas-rgb), .2) 42%, rgba(var(--ls-canvas-rgb), 0) 60%);
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* At the left, from the top down to the bar at the foot of the map. Where it stands and how far down it reaches
     are in full units (--uf), as the map's bar is, and so is its width; what is in it is at the UI scale (--u), so
     more places show. */
  .column {
    position: absolute;
    top: calc(var(--uf) * 72);
    bottom: calc(var(--uf) * 150);
    left: calc(var(--uf) * 72);
    display: flex;
    width: calc(var(--uf) * 640);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .column > :global(.panel) {
    flex: 1;
    min-width: 0;
  }

  .count {
    padding-bottom: calc(var(--u) * 6);
    font-size: var(--ls-text-small);
    white-space: nowrap;
    color: var(--ls-mute);
  }

  /* The field: a glass, the words, and a line under them that is lit while there are words. */
  .search {
    position: relative;
    display: flex;
    align-items: center;
    flex: none;
    margin: var(--ls-s2) var(--ls-s5) var(--ls-s3);
    padding: 0 calc(var(--u) * 4);
    background:
      linear-gradient(90deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .55) 18%, rgba(var(--ls-gold-rgb), .55) 82%, rgba(var(--ls-gold-rgb), 0)) left bottom / 100% 1px no-repeat,
      linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .04));
  }

  .search::after {
    content: '';
    position: absolute;
    right: 0;
    bottom: 0;
    left: 0;
    height: 1px;
    background: linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0), rgba(var(--ls-ice-rgb), .95) 20%, rgba(var(--ls-ice-rgb), .95) 80%, rgba(var(--ls-ice-rgb), 0));
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-ice-rgb), .6);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .search.typed::after {
    opacity: 1;
  }

  .glass {
    display: flex;
    flex: none;
    margin-right: var(--ls-s3);
    color: var(--ls-gold-lit);
  }

  /* What was typed, with the caret after it. */
  .entry {
    display: flex;
    align-items: center;
    flex: 1;
    min-width: 0;
    height: calc(var(--u) * 54);
    overflow: hidden;
    font-size: var(--ls-text-subhead);
    white-space: pre;
    color: var(--ls-ink);
  }

  .query {
    flex: 0 1 auto;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .hint {
    margin-left: calc(var(--u) * 6);
    color: var(--ls-faint);
  }

  .caret {
    flex: none;
    width: calc(var(--u) * 2);
    height: 1.15em;
    margin-left: calc(var(--u) * 2);
    background: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-gold-rgb), .7);
    animation: caret 1.1s steps(1, end) infinite;
  }

  @keyframes caret {
    50% {
      opacity: 0;
    }
  }

  .clear {
    flex: none;
    margin-left: var(--ls-s3);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-faint);
  }

  .rows {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
    padding-bottom: var(--ls-s3);
  }

  /* A place: its marker as the map draws it, its name with the letters the search found lit, and what kind of
     place it is under it. The chosen one steps a little to the right. */
  .place {
    display: flex;
    align-items: center;
    width: 100%;
    min-width: 0;
    height: 100%;
    box-sizing: border-box;
    padding: 0 var(--ls-s4) 0 var(--ls-s5);
    white-space: nowrap;
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .07) 12%, rgba(255, 255, 255, .07) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .art {
    flex: none;
    margin-right: calc(var(--u) * 14);
  }

  .text {
    display: flex;
    flex-direction: column;
    justify-content: center;
    min-width: 0;
    transition: transform var(--ls-t2) var(--ls-ease-out);
  }

  .selected .text {
    transform: translateX(calc(var(--u) * 5));
  }

  .name {
    overflow: hidden;
    text-overflow: ellipsis;
    font-size: var(--ls-text-body);
    line-height: 1.25;
    color: var(--ls-ink-2);
    transition: color var(--ls-t2) ease;
  }

  .selected .name {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), .5);
  }

  /* The letters the search found: gold, with a gold line under them. */
  mark {
    color: var(--ls-gold-lit);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), .85), rgba(var(--ls-gold-rgb), .85)) left bottom / 100% 1px no-repeat;
    text-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-gold-rgb), .55);
  }

  .kind {
    display: flex;
    align-items: center;
    overflow: hidden;
    font-size: calc(var(--u) * 14.5);
    line-height: 1.3;
    letter-spacing: .04em;
    color: var(--ls-faint);
  }

  .selected .kind {
    color: var(--ls-mute);
  }

  .dot {
    flex: none;
    width: calc(var(--u) * 4);
    height: calc(var(--u) * 4);
    margin: 0 calc(var(--u) * 8);
    border-radius: 50%;
    background: currentColor;
    opacity: .7;
  }

  /* A place seen but not yet discovered is faint, as its marker is on the map. */
  .unfound .art {
    opacity: .55;
  }

  .unfound .name {
    color: var(--ls-mute);
  }

  .loading {
    display: flex;
    align-items: center;
    flex: none;
    padding: var(--ls-s2) var(--ls-s5) var(--ls-s4);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .pulse {
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    margin-right: var(--ls-s3);
    border-radius: 50%;
    background: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-gold-rgb), .8);
    animation: ls-breathe 1.4s ease-in-out infinite;
  }
</style>
