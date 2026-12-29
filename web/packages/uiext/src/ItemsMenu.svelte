<script>
  // Streamlined Fishing's quick list: the things the mod sent (fishing rods), sorted by name, the one worn marked.
  //   menu       the plugin's { items, serial } (docs/contracts/uiext.md, kind "items")
  //   sent       the answer is on its way: nothing more is taken
  //   say        (text, final): one message for the plugin
  //   hints      what the keys do here, for the bar at the foot (bind it)
  //
  // Typing narrows the list as in every Lodestar list (filter.svelte.js): Space or a click on the field starts it,
  // and Escape clears it before it backs out. Accept chooses; cancel and Escape back out. The movie sorted by
  // text (plain code points) and cut a name at 35 characters; the page sorts the same and writes the name out,
  // ending in an ellipsis only where it does not fit.
  import { onMount } from 'svelte';
  import { Filter } from '@lodestar/ui';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';

  let { menu, sent = false, say, hints = $bindable([]) } = $props();

  const ROW = 52;
  const SHOWN = 8;
  const states = ['', 'Worn', 'Left hand', 'Right hand', 'Both hands'];

  let at = $state(0);
  let list = $state();
  let kept = -1;

  const items = $derived(menu.items ?? []);
  // The places of the items, in the order of their text.
  const order = $derived(
    items
      .map((_, place) => place)
      .sort((a, b) => {
        const ka = items[a].text;
        const kb = items[b].text;
        return ka < kb ? -1 : ka > kb ? 1 : a - b;
      })
  );
  const filter = new Filter({ armed: () => !sent, onchange: () => (at = Math.max(0, rows.indexOf(kept))) });
  const rows = $derived(filter.text.trim() ? order.filter((place) => filter.test(items[place].text)) : order);
  const chosen = $derived(rows[at]);

  $effect(() => {
    if (chosen !== undefined) kept = chosen;
  });

  function pick(place) {
    if (!sent && place !== undefined) say?.(String(place), true);
  }

  function back() {
    if (!sent) say?.('-1', true);
  }

  export function act(action, event) {
    if (list?.act(action, event)) return;
    if (event.repeat) return;
    if (action === 'accept') pick(chosen);
    else if (action === 'cancel' || action === 'back') back();
  }

  function onKey(event) {
    if (sent) return;
    const move = { PageUp: 'pageUp', PageDown: 'pageDown', Home: 'first', End: 'last' }[event.code];
    if (move && list?.act(move, event)) event.preventDefault();
  }

  const tall = $derived(Math.min(SHOWN, Math.max(rows.length, 3)));

  $effect(() => {
    hints = filter.typing
      ? filter.hints()
      : [chosen !== undefined && { action: 'accept', label: 'Choose', onpick: () => pick(chosen) }, filter.active && filter.clearHint(), { action: 'cancel', label: 'Close', onpick: back }].filter(Boolean);
  });

  onMount(() => {
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  });
</script>

<Dialog art="cat-weapons" kicker="{items.length} {items.length === 1 ? 'item' : 'items'}" title="Choose an item" width={720}>
  <div class="pick">
    <FilterField {filter} count={rows.length} total={order.length} inset={38} />
    <div class="rows" style:height="calc(var(--u) * {tall * ROW})">
      <List
        bind:this={list}
        items={rows}
        bind:selected={at}
        rowHeight={ROW}
        key={(place) => place}
        same={(place) => `${items[place]?.text}|${items[place]?.equip}`}
        label="Items"
        onpick={(place) => pick(place)}
      >
        {#snippet row(place, here)}
          <Row label={items[place].text || ' '} find={filter.text} selected={here.selected} equipped={items[place].equip > 0} value={states[items[place].equip] ?? ''} />
        {/snippet}
        {#snippet empty()}
          {#if filter.text.trim()}
            <Empty icon="search" title="Nothing here is called that." note="Esc clears the filter." />
          {:else}
            <Empty icon="info" title="Nothing to choose." note="The mod sent no items." />
          {/if}
        {/snippet}
      </List>
    </div>
  </div>
</Dialog>

<style>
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
</style>
