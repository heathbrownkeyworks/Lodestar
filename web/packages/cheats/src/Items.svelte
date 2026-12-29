<script>
  // The items of an entry, drawn as the inventory draws its own (web/packages/items): all of a plugin's, one
  // category of a plugin listed by category, or every item whose name holds a search's text ("Items named …",
  // each row with its plugin under its name). The list stands at the left in the inventory's four columns, Name,
  // Type, Weight and Value (columns.js, Heads.svelte), each row with the icon of what it is and its name in the
  // inventory's colour (kinds.js, its tint). It opens by name A to Z; a click on a heading sorts by its column, C
  // sorts by the next column and V turns it about, as the pad's left and right stick buttons do. Tabs stand over
  // the list for the categories it holds, "All" first, as the inventory's: left and right (the pad's shoulders
  // too) step through them. Typing narrows it (filter.svelte.js).
  // At the foot of the right is the game's card for the selected item, with its form ID and its plugin under it,
  // and over it, for a weapon or armor, the Currently Equipped card: what the player has on where it would go,
  // with what swapping changes of each figure. The middle of the screen is left clear for the game's 3D model of
  // the selected item: the page asks for its card, and so for its model, each time the selection moves.
  //   Accept (a click)   How many? (HowMany.svelte), then the item into the player's inventory
  //   R (the pad's Y)    Add all: every item of the tab as filtered now, so many of each. Not offered while
  //                      one runs, until the plugin says it is done.
  //   F1                 copies the item's name. An item with no name has none to copy.
  // The tab, the filter and the selected row of each tab are kept for its place until the game quits, and the
  // sort for every list of the menu (memory.js), so the list is as it was left when it is opened again.
  //   entry     the screen: { id, text, title, kicker, art, plugin, list }. id is the entry's, or 'named' for
  //             the items named so, with the search's text; list is null until the plugin has answered
  //   adding    an Add all runs
  //   onadd     (item, count): the player asked for count of the item
  //   onaddall  (formIds, count): the player asked for count of each
  //   oncopy    (item): its name to the clipboard
  //   oncard    (formId): the selection moved to this item: its card is wanted, and its model shown
  //   leave     the hint for stepping back, at the end
  //   hints     what the keys do now, for the bar at the foot (bind it)
  // The page hands on the menu actions with act(), the keys that are none with key() and the pad's controls that
  // are none with pad(); each is true when this screen took them. The plugin's answer to an add comes to
  // added(), and the game's card to carded().
  import { untrack } from 'svelte';
  import { Filter, figure, keyLabel, recall, remember } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import ItemCard from '@lodestar/ui/ItemCard.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import { flagsOf, kindOf } from '@lodestar/items/src/kinds.js';
  import { FIRST_SORT, nextSort, sortBy, sortRows, soundSort, turnSort, typeOf } from '@lodestar/items/src/columns.js';
  import Heads from '@lodestar/items/src/Heads.svelte';
  import { versusOf } from '@lodestar/items/src/versus.js';
  import HowMany from './HowMany.svelte';
  import { categories, categoryOf } from './categories.js';

  let { entry, adding = false, onadd, onaddall, oncopy, oncard, leave, hints = $bindable([]) } = $props();

  // This screen's own keys, as the mod had them: Add all, and the clipboard key. And the inventory's: the next
  // column to sort by, and the column sorted by turned about.
  const addAllKey = 'KeyR';
  const copyKey = 'F1';
  const sortKey = 'KeyC';
  const turnKey = 'KeyV';

  // How long a row stays lit after the game has answered for it.
  const LIT_MS = 1600;

  const named = untrack(() => entry.id === 'named');
  // Where this list is, for what it remembers; and where the sort of every list of the menu is.
  const place = untrack(() => `cheats/items/${named ? `named/${entry.text}` : entry.id}`);
  const sortPlace = 'cheats/items-sort';

  let ask = $state(null); // the question that stands: HowMany's ask, with sent: true once an Add all has gone
  let askHints = $state([]);
  let tab = $state(recall(`${place}/tab`) ?? 'all');
  let at = $state(0);
  let chosen = null; // the selected item's form ID, for finding it again as the list narrows or is sorted anew
  let asked = null; // the form ID whose card was last asked for
  let card = $state(null); // { of, card, equipped }: the game's answer for the selected item
  let lit = $state(null); // { formId, text, failed }: the row the game last answered for
  let litTimer;
  let list = $state();
  let sort = $state(soundSort(recall(sortPlace) ?? FIRST_SORT)); // { by, way }: the columns' sort (columns.js)
  let scrolls = $state(false); // the list scrolls: the headings leave room for its bar

  const filter = new Filter({ armed: () => !ask, onchange: refilter });

  const unnamed = (item) => !item.text?.trim();
  const nameOf = (item) => (unnamed(item) ? 'Unnamed' : item.text);
  // A form ID as the game's tools write it: 0x and eight upper-case hex digits.
  const hexOf = (formId) => `0x${(formId >>> 0).toString(16).toUpperCase().padStart(8, '0')}`;
  const formIdOf = (item) => item.formId;
  // What kind of thing an item is ({ art, word }) and the Type column's word for it, as the inventory reads a
  // row of its own: nothing in the list is held, so there is one side.
  const kindOfItem = (item) => kindOf(item, 'cheats', false);
  const typeOfItem = (item) => typeOf(item, flagsOf(item, false));

  const items = $derived(entry.list);
  // The categories the list holds, in the plugin's order: a tab for each, after All, as the inventory's.
  const present = $derived.by(() => {
    if (!items) return [];
    const held = new Set(items.map((item) => item.category));
    return categories.filter((category) => held.has(category.id));
  });
  const tabs = $derived(present.length ? [{ id: 'all', label: 'All', art: 'cat-all' }, ...present.map(({ id, label, art }) => ({ id, label, art }))] : []);
  const ofTab = $derived(items && (tab === 'all' ? items : items.filter((item) => item.category === tab)));
  const sorted = $derived(ofTab && sortRows(ofTab, sort, nameOf, typeOfItem));
  const rows = $derived(sorted && (filter.text.trim() ? sorted.filter((item) => filter.test(nameOf(item))) : sorted));
  const selected = $derived(rows?.[at]);

  // What was typed here before, as the list comes back.
  untrack(() => filter.set(recall(`${place}/filter`) ?? ''));
  $effect(() => remember(`${place}/filter`, filter.text));
  $effect(() => remember(`${place}/tab`, tab));

  // The list is in: a tab it no longer has gives way to All.
  $effect(() => {
    const shown = tabs;
    untrack(() => {
      if (items && tab !== 'all' && !shown.some((each) => each.id === tab)) tab = 'all';
    });
  });

  // The selection moved to another item: its card is asked for, which shows its model. A list narrowed to
  // nothing selects nothing, and the model shown stays.
  $effect(() => {
    const formId = selected?.formId;
    if (formId === undefined) return;
    chosen = formId;
    if (formId === asked) return;
    asked = formId;
    untrack(() => oncard?.(formId));
  });

  // The game's card: drawn only while it is the selected item's. One for an item the player has moved on from
  // is dropped.
  export function carded(answer) {
    if (answer?.of !== selected?.formId) return;
    card = { of: answer.of, card: answer.card ?? {}, equipped: answer.equipped ?? null };
  }

  // The Currently Equipped card over the selected item's, as the inventory draws it (versus.js).
  const versus = $derived(card && card.of === selected?.formId && selected ? versusOf(card, selected, 'cheats') : null);

  // The filter changed: the selected row stays selected while it still matches, and the first that does is
  // selected when it no longer does.
  function refilter() {
    if (rows) at = Math.max(0, rows.findIndex((item) => item.formId === chosen));
  }

  // The list sorted anew: the selected item stays selected, wherever it now stands.
  function resort(next) {
    sort = next;
    remember(sortPlace, next);
    if (rows) at = Math.max(0, rows.findIndex((item) => item.formId === chosen));
  }

  const sortNext = () => resort(nextSort(sort));
  const sortTurn = () => resort(turnSort(sort));

  // To another tab: the row it was left on there (List.svelte finds it), or the first.
  function toTab(id) {
    if (id === tab) return;
    tab = id;
    at = 0;
  }

  function stepTab(by) {
    if (!tabs.length) return;
    const now = tabs.findIndex((each) => each.id === tab);
    toTab(tabs[(now + by + tabs.length) % tabs.length].id);
  }

  function askOne(item) {
    if (!item || ask) return;
    filter.stop();
    ask = { item, name: nameOf(item), art: categoryOf(item.category)?.art ?? 'cat-misc' };
  }

  function askAll() {
    if (!rows?.length || ask || adding) return;
    filter.stop();
    ask = { all: rows.length, art: tabs.length && tab !== 'all' ? (categoryOf(tab)?.art ?? entry.art) : entry.art, forms: rows.map(formIdOf) };
  }

  function copy(item) {
    if (item && !unnamed(item)) oncopy?.(item);
  }

  function answered(count) {
    const asked = ask;
    if (count === null || !asked) {
      ask = null;
      return;
    }
    if (asked.all === undefined) {
      ask = null;
      onadd?.(asked.item, count);
    } else {
      // The dialog says "Adding…" until the plugin has answered.
      ask = { ...asked, sent: true, each: count };
      onaddall?.(asked.forms, count);
    }
  }

  // The Add all that was sent is done.
  $effect(() => {
    if (!adding && untrack(() => ask?.sent)) ask = null;
  });

  // The plugin's answer to an add: the row lights a moment, with what it was given or that nothing was.
  export function added(answer) {
    clearTimeout(litTimer);
    lit = { formId: answer.formId, failed: !!answer.failed, text: answer.failed ? 'Not added' : `+${figure(answer.count)}` };
    litTimer = setTimeout(() => (lit = null), LIT_MS);
  }

  export function act(action, event) {
    if (ask) return askBox.act(action, event);
    if (action === 'back' || action === 'cancel') return false;
    if (list?.act(action, event)) return true;
    if (event.repeat) return true;
    if (action === 'left' || action === 'previousTab') stepTab(-1);
    else if (action === 'right' || action === 'nextTab') stepTab(1);
    else if (action === 'accept') askOne(selected);
    else if (action === 'tertiary') askAll();
    return true;
  }

  // PageUp and PageDown move a window of rows, Home and End to the first and the last.
  export function key(event) {
    if (ask) return askBox.key(event);
    const move = { PageUp: 'pageUp', PageDown: 'pageDown', Home: 'first', End: 'last' }[event.code];
    if (move) {
      event.preventDefault();
      list?.act(move, event);
      return true;
    }
    if (event.code === copyKey) {
      // F1 is the browser's help: never the page's to lose.
      event.preventDefault();
      if (!event.repeat) copy(selected);
      return true;
    }
    if (event.repeat || event.ctrlKey || event.altKey || event.metaKey) return false;
    if (event.code === addAllKey) {
      askAll();
      return true;
    }
    const sorts = { [sortKey]: sortNext, [turnKey]: sortTurn }[event.code];
    if (sorts) {
      sorts();
      return true;
    }
    return false;
  }

  // The pad's stick buttons, which no key stands for: the left sorts by the next column, the right turns it
  // about.
  export function pad(input) {
    if (ask || filter.typing) return false;
    const does = { leftThumb: sortNext, rightThumb: sortTurn }[input.control];
    if (!does) return false;
    if (input.phase === 'press') does();
    return true;
  }

  let askBox = $state();

  $effect(() => {
    hints = ask
      ? askHints
      : filter.typing
        ? filter.hints()
        : [
            ...(selected ? [{ action: 'accept', label: 'Add…', onpick: () => askOne(selected) }] : []),
            ...(rows?.length && !adding ? [{ action: 'tertiary', keys: [keyLabel(addAllKey)], label: 'Add all…', onpick: askAll }] : []),
            ...(selected && !unnamed(selected) ? [{ keys: [copyKey], pad: [], label: 'Copy name', onpick: () => copy(selected) }] : []),
            ...(tabs.length ? [{ action: ['left', 'right'], pad: ['LB', 'RB'], label: 'Category' }] : []),
            ...(rows?.length > 1 ? [{ keys: [keyLabel(sortKey), keyLabel(turnKey)], pad: ['LS', 'RS'], label: 'Sort', onpick: sortNext }] : []),
            ...(filter.active ? [filter.clearHint()] : []),
            // While the filter is on, Escape clears it: stepping back is the cancel key's (Tab) until it is clear.
            ...(leave ? [filter.active ? { ...leave, action: 'cancel', keys: undefined } : leave] : []),
          ];
  });

  // A number in a column, or a dash where the plugin gave none.
  const cell = (value) => (typeof value === 'number' && isFinite(value) ? figure(value) : '–');
</script>

<!-- The world is darkened only under the list, the cards and the bar at the foot: the middle is left bright for
     the model. -->
<div class="shade"></div>

<div class="items">
  <div class="list">
    <Panel art={entry.art} kicker={entry.kicker} title={entry.title} flush>
      {#snippet aside()}
        <!-- An Add all stepped out of still runs: R does nothing until it is done, and this says why. -->
        {#if adding}<span class="adding" role="status">Adding…</span>{/if}
        {#if rows}<span class="total">{figure(rows.length)}</span>{/if}
      {/snippet}
      {#if rows}
        {#if tabs.length}
          <div class="tabs">
            <TabBar {tabs} selected={tab} onselect={toTab} size="small" stacked tight align="start" keys={[]} pad={[]} />
          </div>
        {/if}
        <FilterField {filter} count={rows.length} total={ofTab.length} />
        <div class="rows">
          <Heads {sort} {scrolls} onsort={(id) => resort(sortBy(sort, id))} />
          <List bind:this={list} bind:scrolls items={rows} bind:selected={at} key={formIdOf} place={`${place}/${tab}`} label={entry.title} onpick={askOne}>
            {#snippet row(item, here)}
              <Row
                art={kindOfItem(item).art}
                label={nameOf(item)}
                find={filter.text}
                sub={named ? item.plugin : ''}
                note={unnamed(item) ? hexOf(item.formId) : ''}
                tone={item.tint ?? ''}
                read={!!item.read}
                selected={here.selected}
              >
                {#snippet trail()}
                  {#if lit?.formId === item.formId}<span class="lit" class:failed={lit.failed}>{lit.text}</span>{/if}
                  <span class="cell type">{typeOfItem(item)}</span>
                  <span class="cell number weight">{cell(item.weight)}</span>
                  <span class="cell number value">{cell(item.value)}</span>
                {/snippet}
              </Row>
            {/snippet}
            {#snippet empty()}
              {#if filter.text.trim() && ofTab.length}
                <Empty icon="search" title="Nothing here is called that." note="Esc clears the filter." />
              {:else}
                <Empty art="empty-items" title="Nothing here." />
              {/if}
            {/snippet}
          </List>
        </div>
      {:else}
        <div class="middle"><Spinner label="Asking the game..." /></div>
      {/if}
    </Panel>
  </div>

  {#if selected}
    <div class="cards">
      {#if versus}
        {#key selected.formId}
          <div class="card versus">
            <ItemCard card={versus.card} row={versus.row} kind={versus.kind} gains={versus.gains} brief />
          </div>
        {/key}
      {/if}
      <div class="card">
        {#key selected.formId}
          <ItemCard card={card?.of === selected.formId ? card.card : null} row={selected} kind={kindOfItem(selected)} />
          <div class="record">
            <Panel tone="deep">
              <div class="datum">
                <span class="term">Form ID</span>
                <span class="told hex">{hexOf(selected.formId)}</span>
              </div>
              <div class="datum">
                <span class="term">Plugin</span>
                <span class="told" title={named ? selected.plugin : entry.plugin}>{named ? selected.plugin : entry.plugin}</span>
              </div>
            </Panel>
          </div>
        {/key}
      </div>
    </div>
  {/if}
</div>

<HowMany bind:this={askBox} bind:hints={askHints} {ask} adding={adding && !!ask?.sent} onanswer={answered} />

<style>
  /* The screen as the inventory's: the list at the left, the cards at the foot of the right, and the middle the
     game's, where its 3D model of the selected item shows. Where they stand and how large they are is the frame's,
     in full units (--uf); what is in them is in --u, at the UI scale. */
  .shade {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      linear-gradient(0deg, rgba(var(--ls-canvas-rgb), .9), rgba(var(--ls-canvas-rgb), 0) calc(var(--uf) * 230)),
      linear-gradient(90deg, rgba(var(--ls-canvas-rgb), .66), rgba(var(--ls-canvas-rgb), 0) 52%),
      linear-gradient(270deg, rgba(var(--ls-canvas-rgb), .5), rgba(var(--ls-canvas-rgb), 0) 36%);
    pointer-events: none;
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* Where the inventory's stand: its bar at the foot and the space over it take 103 units. */
  .items {
    position: absolute;
    top: calc(var(--uf) * 56);
    right: calc(var(--uf) * 64);
    bottom: calc(var(--uf) * 103);
    left: calc(var(--uf) * 64);
    display: flex;
    align-items: flex-end;
    justify-content: space-between;
  }

  .list {
    display: flex;
    align-self: stretch;
    flex: none;
    width: calc(var(--uf) * 800);
    min-height: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .list > :global(.panel) {
    flex: 1;
    min-width: 0;
  }

  .total {
    font-family: var(--ls-font-display);
    font-size: var(--ls-text-heading);
    color: var(--ls-mute);
  }

  /* While an Add all runs: a quiet word before the count, which breathes. */
  .adding {
    margin-right: var(--ls-s4);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
    animation: ls-breathe 1.6s ease-in-out infinite;
  }

  /* The categories stand from the left, the first icon over the rows' icons, as the inventory's. */
  .tabs {
    flex: none;
    padding: calc(var(--u) * 6) var(--ls-s4) 0 calc(var(--u) * 29);
  }

  /* The columns' widths, which the headings (Heads.svelte) and the rows share, as the inventory's. Name has what
     is left. */
  .rows {
    --col-type: calc(var(--uf) * 138);
    --col-number: calc(var(--uf) * 80);
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
  }

  .cell {
    flex: none;
    box-sizing: border-box;
    overflow: hidden;
    text-overflow: ellipsis;
    font-size: var(--ls-text-small);
    white-space: nowrap;
    color: var(--ls-ink-2);
  }

  .cell.type {
    width: var(--col-type);
    padding-left: calc(var(--u) * 12);
    color: var(--ls-mute);
  }

  /* A number stands at the right of its column, under its heading's word: the heading's arrow is past it. */
  .cell.number {
    width: var(--col-number);
    padding-right: calc(var(--u) * 18);
    text-align: right;
    font-variant-numeric: tabular-nums;
  }

  :global(.row.selected) .cell {
    color: var(--ls-ink);
  }

  .middle {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
    min-height: 0;
  }

  /* The game's answer, a moment, before the columns. */
  .lit {
    flex: none;
    margin-left: calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    font-weight: 600;
    color: var(--ls-gain);
    text-shadow: 0 0 calc(var(--u) * 12) rgba(var(--ls-ice-rgb), .4);
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  .lit.failed {
    color: var(--ls-loss);
  }

  /* The selected item's card at the foot of the right, and over it, when there is one, the Currently Equipped
     card: the two stand as one column, the item's card where it always is. */
  .cards {
    display: flex;
    flex-direction: column;
    justify-content: flex-end;
    flex: none;
    width: calc(var(--uf) * 520);
    max-height: 100%;
    min-height: 0;
  }

  .card {
    flex: none;
    min-height: 0;
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* Over the item's card, a little apart, and arriving from above it. */
  .versus {
    flex: 0 1 auto;
    display: flex;
    margin-bottom: calc(var(--uf) * 18);
    animation: versus-in var(--ls-t3) var(--ls-ease-out) both;
  }

  @keyframes versus-in {
    from {
      opacity: 0;
      transform: translateY(calc(var(--uf) * 10));
    }
  }

  /* Where the item comes from: a plate of its own under the card. */
  .record {
    margin-top: var(--ls-s4);
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .datum {
    display: flex;
    align-items: baseline;
    min-width: 0;
  }

  .datum + .datum {
    margin-top: var(--ls-s2);
  }

  .term {
    flex: none;
    width: calc(var(--u) * 92);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  /* One line: a long file name ends in an ellipsis, and the tooltip has all of it. */
  .told {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    font-size: var(--ls-text-body);
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
  }

  .hex {
    font-variant-numeric: tabular-nums;
    letter-spacing: .06em;
  }
</style>
