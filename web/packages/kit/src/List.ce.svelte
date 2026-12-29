<svelte:options
  customElement={{
    tag: 'ls-list',
    shadow: 'none',
    props: {
      items: { type: 'Array' },
      selected: { type: 'Number', reflect: true },
      rowHeight: { type: 'Number', attribute: 'row-height' },
      label: { type: 'String' },
      filterable: { type: 'Boolean' },
    },
    extend: early,
  }}
/>

<script module>
  import { resetFilters } from '@lodestar/ui';

  // On a kit page Space presses the control that has focus (a button, a toggle), so a list's filter starts on
  // '/', as on Lodestar's own lists when the player has bound Space to one of the menu's actions
  // (filter.svelte.js). Set once, before any list has a filter.
  resetFilters({ press: ['Space'] });
</script>

<script>
  // Lodestar's List as <ls-list>, each item drawn by Row: items are Row's fields ({ label, sub, value, icon,
  // badges... }), an array as the property or JSON in the attribute. Only the rows in its window are drawn, so a
  // thousand cost what twenty do. The list has no height of its own: the page gives it one, or puts it in a column
  // that it fills (a panel's body).
  //
  // selected is the chosen row's index in items; it reflects to the attribute, so a list taken off the page and put
  // back keeps it. Events: 'select' { index, item } whenever it changes, by the
  // keys, the mouse, the filter or the page; 'pick' { index, item } when a row is clicked, or Enter is pressed
  // while the list has focus. Up and Down move the chosen row while it has focus, and stay out of the page.
  //
  // filterable: '/' then letters narrow the rows to those whose label holds every word typed, while the list
  // has focus, and the field above the rows shows them. Enter ends the typing. Escape is the page's: it calls
  // clearFilter(). act(action) moves the chosen row for a page's own keys ('up', 'down', 'pageUp', 'pageDown',
  // 'first', 'last').
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import { untrack } from 'svelte';
  import { Filter } from '@lodestar/ui';
  import { early } from './early.js';

  // No defaults here, so the inner List's own apply, but for selected: the chosen row is bound both ways, and
  // Svelte refuses to bind a value that is not there to a prop with a default. 0 is List's own.
  let { items, selected = $bindable(0), rowHeight, label, filterable } = $props();
  const host = $host();
  let inner;
  let focused = $state(false);

  const filter = new Filter({ armed: () => filterable && focused, onchange: refilter });
  const all = $derived(items ?? []);
  // The index in items of each row shown, in order.
  const order = $derived.by(() => {
    const every = all.map((_, at) => at);
    return filterable && filter.text.trim() ? every.filter((at) => filter.test(all[at]?.label ?? '')) : every;
  });
  const shown = $derived(order.map((at) => all[at]));
  // The chosen row among those shown, or -1 when the filter hides it.
  const at = $derived(order.indexOf(selected));

  // The chosen row stays chosen while the filter leaves it, and the first row left is chosen when not.
  function refilter() {
    if (order.length && !order.includes(selected)) selected = order[0];
  }

  // A list that stops being filterable shows every row again.
  $effect(() => {
    if (!filterable) untrack(() => filter.clear());
  });

  export function act(action, event) {
    return inner?.act(action, event) ?? false;
  }

  // True when there was a filter to clear.
  export function clearFilter() {
    return filter.clear();
  }

  // The chosen row as last told, so 'select' is raised only when it changes.
  let lit = selected;
  $effect(() => {
    if (selected === lit) return;
    lit = selected;
    host.dispatchEvent(new CustomEvent('select', { detail: { index: selected, item: all[selected] }, bubbles: true }));
  });

  function picked(index) {
    host.dispatchEvent(new CustomEvent('pick', { detail: { index, item: all[index] }, bubbles: true }));
  }

  // The rows' window takes focus (the inner List leaves it out of the tab order, for Lodestar's own pages, whose
  // keys come from the menu shell). The filter is armed while the list has focus; a click on its field gives the
  // list focus first, so the field's own click starts the typing.
  $effect(() => {
    const frame = host.querySelector('[role=listbox]');
    frame?.setAttribute('tabindex', '0');
    const down = (event) => {
      if (!event.target.closest?.('[role=listbox]')) return;
      if (event.key === 'ArrowUp' || event.key === 'ArrowDown') {
        event.preventDefault();
        event.stopPropagation();
        inner?.act(event.key === 'ArrowUp' ? 'up' : 'down', event);
      } else if (event.key === 'Enter' && at >= 0) {
        event.preventDefault();
        event.stopPropagation();
        if (!event.repeat) picked(selected);
      }
    };
    const focusin = () => (focused = true);
    const focusout = (event) => (focused = host.contains(event.relatedTarget));
    const press = (event) => {
      if (!event.target.closest?.('[role=search]')) return;
      event.preventDefault();
      frame?.focus();
    };
    host.addEventListener('keydown', down);
    host.addEventListener('focusin', focusin);
    host.addEventListener('focusout', focusout);
    host.addEventListener('mousedown', press);
    return () => {
      host.removeEventListener('keydown', down);
      host.removeEventListener('focusin', focusin);
      host.removeEventListener('focusout', focusout);
      host.removeEventListener('mousedown', press);
    };
  });
</script>

{#if filterable}<FilterField {filter} count={shown.length} total={all.length} />{/if}
<List
  bind:this={inner}
  items={shown}
  bind:selected={() => at, (to) => (selected = order[to])}
  {rowHeight}
  {label}
  onpick={(_, at) => picked(order[at])}
>
  {#snippet row(item, here)}
    <Row {...item} selected={here.selected} find={filterable ? filter.text : item.find} />
  {/snippet}
</List>
