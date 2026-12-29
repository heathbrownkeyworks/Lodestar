<script>
  // A list of the Cheat Menu's entries: Mod Search's, or the plugins a search found, with "Items named …" after
  // them. Each row is a plugin's file name, or "<file> · <category>" for one category of a plugin listed by
  // category, with its painted icon and the count of the items it holds. Typing narrows it (filter.svelte.js);
  // what was typed and the selected row are kept for its place until the game quits (memory.js).
  //   entries   the entries as the plugin sends them, or null until it has answered
  //   named     { text, count }: the row of the items named so, after the entries; null for none
  //   art, kicker, title    the panel's heading
  //   place     where this list is, for what it remembers: 'cheats/mods'
  //   none      { title, note }: what it says when there are no entries
  //   onpick    (row): a row was opened, by the keys, the pad or the mouse. row is { id, plugin, name, art,
  //             count }, with named: true for the row of the items named so
  //   extra     the page's own hints, after Open
  //   leave     the hint for stepping back, or closing, at the end
  //   hints     what the keys do now, for the bar at the foot (bind it)
  // The page hands on the menu actions with act(), and the keys that are none with key().
  import { onMount, untrack } from 'svelte';
  import { Filter, figure, recall, remember } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import { categoryOf } from './categories.js';

  let { entries = null, named = null, art = '', kicker = '', title = '', place = '', none = {}, onpick, extra = [], leave, hints = $bindable([]) } = $props();

  const filter = new Filter({ onchange: refilter });

  let list = $state();
  let at = $state(0);
  let chosen = null; // the selected row's id, for finding it again as the list changes

  // What a row shows of an entry.
  function rowOf(entry) {
    const category = entry.category ? categoryOf(entry.category) : null;
    return {
      id: entry.id,
      plugin: entry.plugin,
      name: category ? `${entry.plugin} · ${category.label}` : entry.plugin,
      art: category?.art ?? 'mods',
      light: !!entry.light,
      count: entry.count,
    };
  }

  const all = $derived(
    entries && [
      ...entries.map(rowOf),
      ...(named ? [{ id: 'named', name: `Items named “${named.text}”`, art: 'search', count: named.count, named: true }] : []),
    ],
  );
  const rows = $derived(all && (filter.text.trim() ? all.filter((row) => filter.test(row.name)) : all));

  // What was typed here before, as the list comes back.
  untrack(() => filter.set(recall(`${place}/filter`) ?? ''));
  $effect(() => remember(`${place}/filter`, filter.text));

  // Coming back over the items' screen, whose filter goes after this one has come: the filters' registry
  // (filter.svelte.js) says whether Escape is held as that one goes, and reads this one's text as it was
  // before it was given back, so Escape would end the menu with the filter still on. Once both are done, this
  // one says again that it is on.
  onMount(() =>
    queueMicrotask(() => {
      if (filter.active && !filter.typing) {
        filter.start();
        filter.stop();
      }
    }),
  );

  // The filter changed: the selected row stays selected while it still matches, and the first that does is
  // selected when it no longer does.
  function refilter() {
    if (rows) at = Math.max(0, rows.findIndex((row) => row.id === chosen));
  }

  // The plugin sent the list again (in another order): the same row stays selected, wherever it now stands.
  $effect(() => {
    const now = rows;
    untrack(() => {
      if (!now || chosen === null) return;
      const found = now.findIndex((row) => row.id === chosen);
      if (found >= 0) at = found;
    });
  });

  export function act(action, event) {
    if (action === 'accept') {
      if (!event.repeat && rows?.[at]) onpick?.(rows[at]);
      return true;
    }
    return !!list?.act(action, event);
  }

  // PageUp and PageDown move a window of rows, Home and End to the first and the last.
  export function key(event) {
    const action = { PageUp: 'pageUp', PageDown: 'pageDown', Home: 'first', End: 'last' }[event.code];
    if (!action || !list) return false;
    event.preventDefault();
    list.act(action, event);
    return true;
  }

  $effect(() => {
    hints = filter.typing
      ? filter.hints()
      : [
          ...(rows?.length ? [{ action: 'accept', label: 'Open', onpick: () => rows[at] && onpick?.(rows[at]) }] : []),
          ...extra,
          ...(filter.active ? [filter.clearHint()] : []),
          // While the filter is on, Escape clears it: stepping back is the cancel key's (Tab) until it is clear.
          ...(leave ? [filter.active ? { ...leave, action: 'cancel', keys: undefined } : leave] : []),
        ];
  });
</script>

<Panel {art} {kicker} {title} flush>
  {#snippet aside()}
    {#if rows}<span class="total">{figure(rows.length)}</span>{/if}
  {/snippet}
  {#if rows}
    <FilterField {filter} count={rows.length} total={all.length} />
    <div class="rows">
      <List bind:this={list} items={rows} bind:selected={at} key={(row) => row.id} {place} label={title} onselect={(row) => (chosen = row.id)} onpick={(row) => onpick?.(row)}>
        {#snippet row(item, here)}
          <Row art={item.art} label={item.name} find={filter.text} note={item.light ? 'Light' : ''} selected={here.selected}>
            {#snippet trail()}
              <span class="count">{figure(item.count)}</span>
            {/snippet}
          </Row>
        {/snippet}
        {#snippet empty()}
          {#if filter.text.trim() && all.length}
            <Empty icon="search" title="Nothing here is called that." note="Esc clears the filter." />
          {:else}
            <Empty art="empty-items" title={none.title} note={none.note} />
          {/if}
        {/snippet}
      </List>
    </div>
  {:else}
    <div class="middle"><Spinner label="Reading the game's items..." /></div>
  {/if}
</Panel>

<style>
  /* Fills the sheet the page gives it. Every length is in the page's --u: what is in a frame, at the UI scale. */
  .total {
    font-family: var(--ls-font-display);
    font-size: var(--ls-text-heading);
    color: var(--ls-mute);
  }

  .rows {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
  }

  .middle {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
    min-height: 0;
  }

  /* How many items a row holds, in a column of its own at the right: the numbers line up down the list. */
  .count {
    flex: none;
    min-width: calc(var(--u) * 84);
    padding-left: calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    text-align: right;
    font-variant-numeric: tabular-nums;
    color: var(--ls-mute);
  }

  :global(.row.selected) .count {
    color: var(--ls-ink);
  }
</style>
