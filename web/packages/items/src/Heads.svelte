<script>
  // The headings over an item list's columns: Name, Type, Weight, Value. A click sorts by a column, and a
  // second turns it about (columns.js). The column sorted by is lit, with an arrow: up for A to Z or least
  // first, down for Z to A or most first. Weight and Value are written short (Wt, Val) where the whole word
  // does not fit beside the arrow, which is measured as the page draws, at its scale and in its font.
  //   sort      { by, way }
  //   onsort    (column id): a heading was clicked
  //   scrolls   the list under it scrolls: the headings leave room for its bar at the right
  import { onMount } from 'svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import { onUnit } from '@lodestar/ui/unit';
  import { COLUMNS } from './columns.js';

  let { sort, onsort, scrolls = false } = $props();

  let short = $state({}); // by column: the whole word does not fit
  const words = {};
  const probes = {};

  // The room a heading's word has is its own box's width: it fills what the arrow leaves of the cell.
  function fit() {
    const next = {};
    for (const column of COLUMNS) {
      if (column.short === column.word || !words[column.id] || !probes[column.id]) continue;
      next[column.id] = probes[column.id].offsetWidth > words[column.id].clientWidth + 0.5;
    }
    short = next;
  }

  onMount(() => {
    fit();
    document.fonts?.ready?.then(fit);
    return onUnit(fit);
  });

  const ariaSort = (column) => (sort.by === column.id ? (sort.way === 'up' ? 'ascending' : 'descending') : 'none');
</script>

<div class="heads" class:scrolls role="row">
  {#each COLUMNS as column}
    <div class="head {column.id}" class:on={sort.by === column.id} role="columnheader" aria-sort={ariaSort(column)}>
      <button aria-label={column.word} onclick={() => onsort(column.id)}>
        <span class="word" bind:this={words[column.id]}>{short[column.id] ? column.short : column.word}</span>
        <span class="arrow"><Icon name={sort.by === column.id && sort.way === 'down' ? 'down' : 'up'} size={14} /></span>
        <span class="probe" bind:this={probes[column.id]} aria-hidden="true">{column.word}</span>
      </button>
    </div>
  {/each}
</div>

<style>
  /* Each heading stands over its column: the widths are the rows' (--col-type, --col-number, set by the
     page), and the right edge is the rows', less the list's bar when it has one. */
  .heads {
    position: relative;
    display: flex;
    flex: none;
    align-items: stretch;
    height: calc(var(--u) * 34);
    margin-top: calc(var(--u) * 4);
    padding-right: var(--ls-s4);
    border-bottom: 1px solid rgba(var(--ls-gold-rgb), .28);
  }

  .heads.scrolls {
    padding-right: calc(var(--ls-s4) + var(--u) * 14);
  }

  .head {
    display: flex;
    flex: none;
    min-width: 0;
  }

  .head.name {
    flex: 1;
    padding-left: calc(var(--u) * 96);
  }

  .head.type {
    width: var(--col-type);
    margin-left: var(--ls-s4);
  }

  .head.weight,
  .head.value {
    width: var(--col-number);
  }

  button {
    position: relative;
    display: flex;
    align-items: center;
    width: 100%;
    min-width: 0;
    margin: 0;
    padding: 0;
    border: 0;
    color: var(--ls-mute);
    background: none;
    font: inherit;
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: .12em;
    text-transform: uppercase;
    white-space: nowrap;
    cursor: pointer;
    transition: color var(--ls-t2) ease;
  }

  .type button {
    padding-left: calc(var(--u) * 12);
  }

  /* A word that is never written short keeps to its own width, and its arrow follows it. */
  .word {
    flex: 0 1 auto;
    min-width: 0;
    overflow: hidden;
    text-align: left;
  }

  /* The numbers stand at the right of their columns, and so do their headings. The word fills what the arrow
     leaves, which is the room it is measured against. */
  .weight .word,
  .value .word {
    flex: 1 1 auto;
    text-align: right;
  }

  /* The arrow keeps its room in every heading, lit or not, so a heading's word never moves. */
  .arrow {
    display: flex;
    flex: none;
    margin-left: calc(var(--u) * 4);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  /* The whole word, unseen, to measure. */
  .probe {
    position: absolute;
    top: 0;
    left: 0;
    visibility: hidden;
    pointer-events: none;
  }

  button:hover {
    color: var(--ls-ink-2);
  }

  .on button {
    color: var(--ls-gold-ink);
  }

  .on .arrow {
    opacity: 1;
    color: var(--ls-ice);
  }
</style>
