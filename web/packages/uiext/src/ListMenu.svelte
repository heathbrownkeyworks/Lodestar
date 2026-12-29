<script>
  // UIExtensions' list menu: the mod's entries, one level of its tree at a time, on a plate.
  //   menu       the plugin's { entries, sort, serial } (docs/contracts/uiext.md)
  //   sent       the answer is on its way: nothing more is taken
  //   onanswer   (place): an entry with no children was chosen, by its place in entries; -1 when the player
  //              backed out of the top level
  //   hints      what the keys do here, for the bar at the foot (bind it)
  //
  // An entry with children opens them in its place, under its name; back goes up a level, and from the top
  // answers -1. Sorted by text when the mod asked for it, in the mod's order when not.
  // Typing narrows the level to the rows that hold what was typed, with the letters lit, as in every Lodestar
  // list (filter.svelte.js): Space (or /) or a click on the field starts it, and Escape clears it before it backs
  // out. The row each level was left on is remembered until the game quits (memory.js), for the same list.
  // Keys: up and down (PageUp, PageDown, Home, End) move; accept chooses or opens; right opens; left goes up a
  // level; cancel and Escape go up a level, or back out from the top. The mouse chooses the row it clicks.
  import { onMount, untrack } from 'svelte';
  import { Filter } from '@lodestar/ui';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import { childCount, keepPath, levelOf, signature, sorted, textOf } from './tree.js';

  let { menu, sent = false, onanswer, hints = $bindable([]) } = $props();

  // The rows' height, and how many show before the list scrolls.
  const ROW = 52;
  const SHOWN = 9;
  // A text longer than this does not fit its row: the chosen one is written out whole under the list.
  const LONG = 54;
  // A name in the heading's way down is cut short past this many characters.
  const CRUMB = 28;

  let path = $state([]); // the places of the entries whose children are open, the top's first
  let at = $state(0); // the chosen row, of those shown
  let list = $state();
  // The place of the chosen entry, which stays chosen while it is shown. A UILib list says which entry is active
  // (start); that one is chosen first, and the list is not remembered, for it has its own.
  let kept = untrack(() => (menu.start >= 0 ? menu.start : -1));
  let before = untrack(() => menu.entries); // the entries the path was opened in

  // The list's name in the memory: the same list opened again is found as it was left.
  const named = signature(untrack(() => menu.entries));
  const picker = untrack(() => menu.start !== undefined);

  const entries = $derived(menu.entries ?? []);
  const parent = $derived(path.at(-1) ?? -1);
  const level = $derived.by(() => {
    const places = levelOf(entries, parent);
    return menu.sort ? sorted(entries, places) : places;
  });
  const filter = new Filter({ armed: () => !sent, onchange: refilter });
  const rows = $derived(filter.text.trim() ? level.filter((place) => filter.test(textOf(entries[place]))) : level);
  const chosen = $derived(rows[at]);
  const kids = (place) => childCount(entries, place);
  // The row the menu starts on, when the mod named one.
  untrack(() => {
    if (kept >= 0) at = Math.max(0, rows.indexOf(kept));
  });

  function refilter() {
    at = Math.max(0, rows.indexOf(kept));
  }

  // More entries came while the list was up: the open level and the chosen entry stay, while they are there.
  $effect.pre(() => {
    const now = entries;
    untrack(() => {
      if (now === before) return;
      path = keepPath(path, before, now);
      before = now;
      const found = rows.indexOf(kept);
      at = found >= 0 ? found : Math.min(at, Math.max(0, rows.length - 1));
    });
  });

  $effect(() => {
    if (chosen !== undefined) kept = chosen;
  });

  function open(place) {
    path = [...path, place];
    at = 0;
    filter.clear();
  }

  // Up a level, onto the entry that was opened; from the top, the player has backed out.
  function back() {
    if (!path.length) return onanswer?.(-1);
    const was = path.at(-1);
    path = path.slice(0, -1);
    filter.clear();
    at = Math.max(0, rows.indexOf(was));
  }

  function pick(place) {
    if (sent || place === undefined) return;
    if (kids(place) > 0) open(place);
    else onanswer?.(place);
  }

  export function act(action, event) {
    if (list?.act(action, event)) return;
    if (event.repeat) return;
    if (action === 'accept') pick(chosen);
    else if (action === 'right' && chosen !== undefined && kids(chosen) > 0) open(chosen);
    else if (action === 'left' && path.length) back();
    else if (action === 'cancel' || action === 'back') back();
  }

  // PageUp, PageDown, Home and End move through the list.
  function onKey(event) {
    if (sent) return;
    const move = { PageUp: 'pageUp', PageDown: 'pageDown', Home: 'first', End: 'last' }[event.code];
    if (move && list?.act(move, event)) event.preventDefault();
  }

  // The heading: the level's parent, and the way down to it.
  // Each name on the way down is cut short, so that the way stays on one line.
  const crumb = (text) => (text.length > CRUMB ? `${text.slice(0, CRUMB - 1).trimEnd()}…` : text);
  const first = $derived(String(menu.title ?? '').trim() || 'Choose one');
  const trail = $derived([first, ...path.slice(0, -1).map((place) => crumb(textOf(entries[place])))].join('  ›  '));
  const title = $derived(path.length ? textOf(entries[parent]) || first : first);
  const kicker = $derived(path.length ? trail : `${level.length} ${level.length === 1 ? 'entry' : 'entries'}`);
  // The list is as tall as the longest level of the tree, so the plate stands still as the player goes down
  // and up it.
  const longest = $derived.by(() => {
    const sizes = new Map();
    for (const entry of entries) sizes.set(entry.parent, (sizes.get(entry.parent) ?? 0) + 1);
    return Math.max(0, ...sizes.values());
  });
  const tall = $derived(Math.min(SHOWN, Math.max(longest, rows.length ? 1 : 4)));
  // A list with a text too long for its row keeps room under it for the chosen one's whole text.
  const long = $derived(entries.some((entry) => textOf(entry).length > LONG));
  const whole = $derived(chosen !== undefined && textOf(entries[chosen]).length > LONG ? textOf(entries[chosen]) : '');

  $effect(() => {
    const opens = chosen !== undefined && kids(chosen) > 0;
    hints = filter.typing
      ? filter.hints()
      : [
          chosen !== undefined && { action: 'accept', label: opens ? 'Open' : 'Choose', onpick: () => pick(chosen) },
          filter.active && filter.clearHint(),
          { action: 'cancel', label: path.length ? 'Back' : 'Close', onpick: back },
        ].filter(Boolean);
  });

  onMount(() => {
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  });
</script>

<Dialog art="sort" {kicker} {title} width={720}>
  <div class="pick">
    <FilterField {filter} count={rows.length} total={level.length} inset={38} />
    <div class="rows" style:height="calc(var(--u) * {tall * ROW})">
      <List
        bind:this={list}
        items={rows}
        bind:selected={at}
        rowHeight={ROW}
        key={(place) => place}
        same={(place) => `${textOf(entries[place])}|${entries[place]?.id}`}
        place={picker ? '' : `uiext/${named}/${path.join('.')}`}
        label={title}
        onpick={(place) => pick(place)}
      >
        {#snippet row(place, here)}
          {@const count = kids(place)}
          <Row
            label={textOf(entries[place])}
            find={filter.text}
            selected={here.selected}
            mark={picker && place === menu.start ? 'check' : ''}
            note={picker && place === menu.default ? 'default' : ''}
            value={count ? String(count) : ''}
          >
            {#snippet trail()}{#if count}<span class="more" class:lit={here.selected}><Icon name="right" size={16} /></span>{/if}{/snippet}
          </Row>
        {/snippet}
        {#snippet empty()}
          {#if filter.text.trim()}
            <Empty icon="search" title="Nothing here is called that." note="Esc clears the filter." />
          {:else}
            <Empty icon="info" title="Nothing to choose." note="The mod sent no entries." />
          {/if}
        {/snippet}
      </List>
    </div>
    {#if long}<div class="whole">{whole}</div>{/if}
  </div>
</Dialog>

<style>
  /* The list runs a little past the plate's padding, as the MCM's list dialog does. */
  .pick {
    display: flex;
    flex-direction: column;
    margin: 0 calc(var(--u) * -12);
    text-align: left;
  }

  .rows {
    display: flex;
    min-height: 0;
  }

  /* A row with children: how many, and a mark that it opens. */
  .more {
    display: flex;
    order: 2;
    margin-left: calc(var(--u) * 8);
    color: var(--ls-mute);
  }

  .more.lit {
    color: var(--ls-ice);
  }

  /* The chosen row's whole text, when it is too long for its row. Its room is kept, three lines of it, so the
     plate does not change its height as the choice moves. */
  .whole {
    height: calc(var(--u) * 69);
    margin-top: var(--ls-s3);
    padding: 0 calc(var(--u) * 38);
    font-size: var(--ls-text-small);
    line-height: 1.35;
    color: var(--ls-mute);
    overflow-wrap: break-word;
    display: -webkit-box;
    overflow: hidden;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 3;
  }
</style>
