<script>
  // The Dragonborn's Bestiary, in Lodestar's look. The Bestiary's own menu opens as it always does, from its key
  // or its script call; the plugin hides its movie and catches what the Bestiary's DLL hands it, reads the
  // creatures' files, and this page stands in front. docs/contracts/bestiary.md has every message;
  // docs/design/11-bestiary.md why it is done so.
  //
  // At the left, every creature unlocked, under its category's heading, in categories.json's order; at the right,
  // the chosen creature's entry (Entry.svelte). A creature can have variants (a bear, a cave bear, a snow bear):
  // Q and R, or the pad's shoulders, step through them, as in the Bestiary's own menu. Left and right jump from
  // category to category. Typing filters the creatures by their names and their variants' names.
  //
  // What it draws from (the book) comes with its show, or in an update { book } a moment after: the page usually
  // comes up before the Bestiary's DLL has handed its menu the creatures. Until then it draws nothing but its
  // frame. The page asks for a picture by its path (picture|<category>/<creature>/<variant>) and is answered with
  // an update { picture: { key, url } }, url null when the game has none. With version 1.6 a variant is unread until it has been shown: the page says
  // so once (read|<VARIANT>). Escape, Tab, the pad's B and the Bestiary's own key close it: the page sends the
  // entry to open on next time, in the Bestiary's own form (close|CATEGORY,CREATURE NAME,CREATURE ID,variant),
  // and the plugin closes the menu through the Bestiary's movie, so its blur and its sound go as they would.
  import { onMount } from 'svelte';
  import { connectMenu, keyLabel, padLabel, Filter } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Title from '@lodestar/ui/Title.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import Entry from './Entry.svelte';
  import Thumb from './Thumb.svelte';
  import { named } from './lore.js';

  // The Bestiary's own keys for the variants. The pad's are the shoulders.
  const variantKeys = ['KeyQ', 'KeyR'];

  let up = $state(false);
  let keys = $state({});
  let book = $state(null); // the plugin's state: { marks, hotkey, categories, creatures, last }
  let at = $state(0); // the chosen row of the list
  let variantOf = $state({}); // the variant shown for each creature: { '<category>/<creature>': index }
  let pictures = $state({}); // what the plugin answered for each picture: { key: url, or null for none }
  let asked = new Set(); // the pictures asked for, answered or not
  let list = $state();
  let entry = $state();
  let menu;

  const keyOf = (creature) => `${creature.category}/${creature.id}`;
  const nameOf = (creature) => named(creature.name || creature.variants[0]?.name || creature.id);

  // The creatures under their categories' headings, in categories.json's order, a category's creatures by name.
  // A heading is { head, id, label, count, unread }.
  const filter = new Filter({ armed: () => up && !!book, onchange: refilter });
  const grouped = $derived.by(() => {
    if (!book) return [];
    const rows = [];
    for (const category of book.categories) {
      const members = book.creatures
        .filter((c) => c.category === category.id && (!filter.text.trim() || filter.test(`${nameOf(c)} ${c.variants.map((v) => named(v.name)).join(' ')}`)))
        .sort((a, b) => nameOf(a).localeCompare(nameOf(b)));
      if (!members.length) continue;
      const unread = members.filter((c) => c.variants.some((v) => v.unread)).length;
      rows.push({ head: true, id: category.id, label: named(category.name), count: members.length, unread }, ...members);
    }
    return rows;
  });
  const isHead = (row) => !!row?.head;
  const idOf = (row) => (row.head ? `head|${row.id}` : keyOf(row));
  const creatureCount = $derived(book?.creatures.length ?? 0);
  const shownCount = $derived(grouped.filter((row) => !row.head).length);
  const unreadCount = $derived(book ? book.creatures.reduce((n, c) => n + c.variants.filter((v) => v.unread).length, 0) : 0);

  const chosen = $derived(isHead(grouped[at]) ? null : grouped[at]);
  const variantAt = $derived(chosen ? Math.min(variantOf[keyOf(chosen)] ?? 0, chosen.variants.length - 1) : 0);
  const variant = $derived(chosen?.variants[variantAt] ?? null);
  const categoryName = $derived(chosen ? named(book.categories.find((c) => c.id === chosen.category)?.name ?? chosen.category) : '');

  const clamp = (n, count) => Math.max(0, Math.min(count - 1, n));

  // The row nearest `to` that is a creature, looking `by` first: -1 when there is none.
  function creatureRow(to, by = 1) {
    if (!grouped.length) return -1;
    to = clamp(to, grouped.length);
    for (let i = to; i >= 0 && i < grouped.length; i += by) if (!isHead(grouped[i])) return i;
    for (let i = to; i >= 0 && i < grouped.length; i -= by) if (!isHead(grouped[i])) return i;
    return -1;
  }

  // A variant shown for the first time is read: the Bestiary keeps that only from version 1.6.
  $effect(() => {
    if (!up || !variant?.unread) return;
    variant.unread = false;
    if (book.marks) menu.send(`read|${variant.id}`);
  });

  export function ask(key) {
    if (!key || asked.has(key)) return;
    asked.add(key);
    menu.send(`picture|${key}`);
  }

  function onShow(state, bound) {
    keys = bound;
    up = true;
    closing = 0;
    // Escape and the pad's B are the page's: they close the menu through the Bestiary, with the last entry.
    menu.holdEscape(true);
    // The page usually comes up before the DLL has handed its menu the creatures: it draws nothing until the book
    // comes in an update.
    if (state?.categories) open(state);
    else book = null;
  }

  // The entry the page was closed on, until the game quits. Version 1.5 of the Bestiary keeps no entry when Lodestar
  // closes it (its DLL keeps one only when its own key handler closes the menu), so this one is opened on first.
  let kept = null;

  function open(state) {
    book = state;
    // The entry the page was last closed on; else the one the Bestiary kept; else the first creature.
    const known = kept && book.creatures.some((c) => c.category === kept.category && c.id === kept.creature) ? kept : null;
    const last = known ?? book.last;
    const found = last ? grouped.findIndex((row) => !row.head && row.category === last.category && row.id === last.creature) : -1;
    if (found >= 0) {
      variantOf[keyOf(grouped[found])] = last.variant;
      at = found;
    } else {
      at = Math.max(0, creatureRow(0));
    }
  }

  function onUpdate(message) {
    if (message.book?.categories && !book) open(message.book);
    if (message.picture) pictures[message.picture.key] = message.picture.url ?? null;
  }

  function select(to, by = 1) {
    to = creatureRow(to, by);
    if (to >= 0) at = to;
  }

  // The list was narrowed or widened: the creature chosen stays chosen while it is shown; else the first that is.
  let pointed = null;
  function refilter() {
    const found = grouped.findIndex((row) => !row.head && keyOf(row) === pointed);
    at = Math.max(0, creatureRow(found >= 0 ? found : 0));
  }
  $effect(() => {
    if (chosen) pointed = keyOf(chosen);
  });

  // The next or the previous category's first creature.
  function toCategory(by) {
    if (!grouped.length) return;
    const heads = grouped.map((row, i) => (row.head ? i : -1)).filter((i) => i >= 0);
    const mine = heads.filter((i) => i < at).at(-1) ?? 0;
    const to = by > 0 ? heads.find((i) => i > at) : heads.filter((i) => i < mine).at(-1) ?? mine;
    if (to !== undefined) select(to + 1);
  }

  function toVariant(by) {
    if (!chosen || chosen.variants.length < 2) return;
    const count = chosen.variants.length;
    variantOf[keyOf(chosen)] = (variantAt + by + count) % count;
  }

  // Once for each show: closing takes the Bestiary's blur off, so a second close before the menu has gone would take
  // off a blur that is not there. A close that has not taken the menu away a second later may be tried again.
  let closing = 0; // when the page last closed it, or 0
  function close() {
    if (!up || (closing && Date.now() - closing < 1000)) return;
    closing = Date.now();
    if (chosen) kept = { category: chosen.category, creature: chosen.id, variant: variantAt };
    const entryText = chosen ? `${chosen.category.toUpperCase()},${(chosen.name || chosen.id).toUpperCase()},${chosen.id.toUpperCase()},${variantAt}` : '';
    menu.send(`close|${entryText}`);
  }

  function onAction(action, event) {
    if (!up) return;
    if (action === 'cancel' || action === 'back') {
      // Also while the book has yet to come: the player is not kept waiting on the DLL.
      if (!event.repeat) close();
    } else if (!book) {
      return;
    } else if (action === 'up' || action === 'down') {
      const by = action === 'up' ? -1 : 1;
      select(at + by, by);
    } else if (action === 'left' || action === 'right') {
      if (!event.repeat) toCategory(action === 'left' ? -1 : 1);
    } else if (action === 'previousTab' || action === 'nextTab') {
      toVariant(action === 'previousTab' ? -1 : 1);
    } else if (action === 'pageUp' || action === 'pageDown') {
      entry?.scroll(action === 'pageUp' ? -1 : 1);
    }
  }

  // The Bestiary's own keys: its key closes it, Q and R step through the variants, and PageUp and PageDown
  // scroll the entry's text, as in its own menu.
  function onKey(event) {
    if (!up || !book || filter.typing) return;
    if (book.hotkey && event.code === book.hotkey) {
      event.preventDefault();
      if (!event.repeat) close();
    } else if (variantKeys.includes(event.code)) {
      event.preventDefault();
      toVariant(event.code === variantKeys[0] ? -1 : 1);
    } else if (event.code === 'PageUp' || event.code === 'PageDown') {
      event.preventDefault();
      entry?.scroll(event.code === 'PageUp' ? -1 : 1);
    }
  }

  const hints = $derived.by(() => {
    if (filter.typing) return filter.hints();
    const many = (chosen?.variants.length ?? 0) > 1;
    return [
      many && { keys: variantKeys.map(keyLabel), pad: ['LB', 'RB'], label: 'Variant', onpick: () => toVariant(1) },
      chosen && { keys: ['PgUp', 'PgDn'], pad: ['LT', 'RT'], label: 'Read', onpick: () => entry?.scroll(1) },
      shownCount > 0 && { action: ['left', 'right'], label: 'Category', onpick: () => toCategory(1) },
      filter.active && filter.clearHint(),
      { action: 'cancel', label: 'Close', keys: book?.hotkey ? [keyLabel(book.hotkey), ...(keys.cancel ?? []).map(keyLabel)] : undefined, onpick: close },
    ].filter(Boolean);
  });

  onMount(() => {
    menu = connectMenu({ onShow, onAction, onUpdate });
    window.addEventListener('keydown', onKey);
  });
</script>

<div class="bestiary" class:up>
  <Screen ambient>
    <div class="menu">
      <div class="top">
        <Title name="Bestiary" art="werewolf" />
        {#if book && creatureCount}
          <div class="tally">
            <span class="figure">{creatureCount}</span><span class="word">{creatureCount === 1 ? 'creature' : 'creatures'} recorded</span>
            {#if unreadCount}<Tag label="{unreadCount} new" art="new" tone="warm" />{/if}
          </div>
        {/if}
      </div>

      <div class="sheet">
        {#if book && creatureCount}
          <div class="index">
            <Panel kicker="{book.categories.filter((c) => book.creatures.some((x) => x.category === c.id)).length} categories" title="Creatures" art="werewolf" flush>
              <FilterField {filter} count={shownCount} total={creatureCount} label="Find a creature" />
              <List
                items={grouped}
                bind:selected={at}
                bind:this={list}
                key={idOf}
                same={idOf}
                skip={isHead}
                rowHeight={62}
                label="Creatures"
                onselect={(row, to) => select(to)}
                onpick={(row, to) => select(to)}
              >
                {#snippet row(item, here)}
                  {#if item.head}
                    <div class="group">
                      <span class="label">{item.label}</span>
                      <span class="count">{item.count}</span>
                      {#if item.unread}<span class="fresh" title="{item.unread} with new entries"></span>{/if}
                      <span class="line"></span>
                    </div>
                  {:else}
                    <Row
                      label={nameOf(item)}
                      find={filter.text}
                      badges={item.variants.some((v) => v.unread) ? ['new'] : []}
                      note={item.variants.length > 1 ? `${item.variants.length} kinds` : ''}
                      selected={here.selected}
                    >
                      {#snippet lead()}<Thumb key={item.variants[0]?.picture} url={pictures[item.variants[0]?.picture]} {ask} lit={here.selected} />{/snippet}
                    </Row>
                  {/if}
                {/snippet}
                {#snippet empty()}
                  <Empty icon="search" title="No creature is called that." note="Esc clears the filter." />
                {/snippet}
              </List>
            </Panel>
          </div>

          <div class="page">
            {#if chosen && variant}
              <Entry
                bind:this={entry}
                creature={chosen}
                {variant}
                {variantAt}
                category={categoryName}
                picture={pictures[variant.picture]}
                {ask}
                onvariant={(i) => (variantOf[keyOf(chosen)] = i)}
              />
            {/if}
          </div>
        {:else if book}
          <div class="none">
            <Panel>
              <Empty art="werewolf" title="No creature recorded yet." note="Slay a creature, summon it, read of it or take its shape, and its entry is written here." />
            </Panel>
          </div>
        {/if}
      </div>

      <div class="foot"><HintBar bound={keys} {hints} /></div>
    </div>
  </Screen>
</div>

<style>
  .bestiary {
    display: none;
  }

  .bestiary.up {
    display: block;
  }

  /* As the Journal's frame: the name at the top, the plates, and the hints at the foot. */
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--uf) * 40) calc(var(--uf) * 96) calc(var(--uf) * 18);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  .top {
    display: flex;
    align-items: flex-end;
    justify-content: space-between;
    flex: none;
    min-height: calc(var(--uf) * 92);
  }

  /* How many are recorded, at the right of the name: a large quiet figure and its words. */
  .tally {
    display: flex;
    align-items: baseline;
    gap: var(--ls-s3);
    padding-bottom: calc(var(--u) * 12);
    color: var(--ls-mute);
  }

  .tally .figure {
    font-size: var(--ls-text-heading);
    font-weight: 300;
    font-variant-numeric: tabular-nums;
    color: var(--ls-ink);
  }

  .tally .word {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
  }

  .tally :global(.tag) {
    align-self: center;
    margin-left: var(--ls-s3);
  }

  .sheet {
    position: relative;
    display: flex;
    flex: 1;
    min-height: 0;
    margin: calc(var(--uf) * 30) 0 calc(var(--uf) * 22);
  }

  .index {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 560);
  }

  .page,
  .none {
    display: flex;
    flex: 1;
    min-width: 0;
  }

  .page {
    margin-left: calc(var(--uf) * 28);
  }

  .sheet :global(.panel) {
    flex: 1;
  }

  .none :global(.body) {
    align-items: center;
    justify-content: center;
  }

  /* A category's heading in the list, as the Journal's groups: small capitals, a count, a line to the edge. */
  .group {
    display: flex;
    align-items: flex-end;
    width: 100%;
    height: 100%;
    box-sizing: border-box;
    padding: 0 var(--ls-s5) calc(var(--u) * 8) calc(var(--u) * 20);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    white-space: nowrap;
  }

  .group .label {
    overflow: hidden;
    text-overflow: ellipsis;
    color: var(--ls-ink-2);
  }

  .group .count {
    margin-left: var(--ls-s2);
    color: var(--ls-ice);
  }

  /* Something in the category is new: a small warm light after its count. */
  .group .fresh {
    flex: none;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin: 0 0 calc(var(--u) * 4) var(--ls-s2);
    border-radius: 50%;
    background: var(--ls-warm);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-warm-rgb), .8);
  }

  .group .line {
    flex: 1;
    min-width: calc(var(--u) * 12);
    height: 1px;
    margin: 0 0 calc(var(--u) * 6) var(--ls-s3);
    background: linear-gradient(90deg, rgba(255, 255, 255, .16), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0));
  }

  .foot {
    position: relative;
    z-index: 60;
    flex: none;
  }
</style>
