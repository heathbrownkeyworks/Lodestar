<script module>
  // The game's own row for every character's saves: no id, or every bit of one set ('$ShowAllSave').
  export const everyone = (r) => r.all || r.id === undefined || r.id === 4294967295;

  // A row's name as the list draws it. A save made where the game has no name for the place has none: it is
  // said, so the row is not blank.
  export const nameOf = (r, characters) => (r.isNew ? 'New save' : characters && everyone(r) ? 'All saves' : r.text?.trim() ? r.text : 'Unnamed');

  // The rows a list's filter (filter.svelte.js) leaves, as their places among all of them: those whose name
  // or character's name holds what was typed. The new save and every character's saves always stay.
  export function keptBy(filter, rows, characters) {
    if (!rows) return [];
    const kept = rows.map((r, at) => at);
    if (!filter?.text.trim()) return kept;
    return kept.filter((at) => {
      const r = rows[at];
      return r.isNew || (characters && everyone(r)) || filter.test(`${nameOf(r, characters)} ${characters ? '' : (r.name ?? '')}`);
    });
  }
</script>

<script>
  // The saved games in a plate, for the menus that list them (the Journal, the main menu): the saves, or the
  // characters there are saves of, and beside them the chosen save's picture and what the game knows of it.
  //   art, title   the plate's heading
  //   rows         the game's rows (the menu's contract says what a row holds); null while the game has yet
  //                to answer
  //   selected     the chosen row's index (bind it)
  //   characters   the rows are characters
  //   read         { processed, total }: the saves the game has read so far, and those there are
  //   onpick       (row, index): the mouse clicked a row
  //   filter       the list's Filter, when it has one: its field stands over the rows, and the letters typed
  //                are lit in the names
  //   visible      the places of the rows the filter leaves (keptBy), when it has one. selected stays a place
  //                among all the rows.
  //   place        where the list is, for it to be found as it was left (List.svelte)
  // The keys and the pad are the menu's: saves.act(action, event) hands one to the list (List.svelte).
  import Panel from './Panel.svelte';
  import List from './List.svelte';
  import Row from './Row.svelte';
  import SaveCard, { levelOf as level } from './SaveCard.svelte';
  import Art from './Art.svelte';
  import Tag from './Tag.svelte';
  import Empty from './Empty.svelte';
  import Spinner from './Spinner.svelte';
  import FilterField from './Filter.svelte';

  let { art = 'load', title = '', rows = null, selected = $bindable(0), characters = false, read = { processed: 0, total: 0 }, onpick, filter = null, visible = null, place = '' } = $props();

  let list = $state();
  const kept = $derived(visible ?? rows?.map((r, at) => at) ?? []);
  const items = $derived(kept.map((at) => rows[at]));
  const row = $derived(kept.includes(selected) ? rows?.[selected] : undefined);

  export function act(action, event) {
    return list?.act(action, event);
  }

  // A row of the saves, or of the characters: its painted icon.
  const artOf = (r) => (characters ? (everyone(r) ? 'load' : 'character') : r.isNew ? 'new' : r.corrupt || r.obsolete ? 'save-broken' : 'save');

  // What the game numbers a save by ("fileNum"), as its plate shows it: the number of a save of the player's,
  // or a word for one of the game's ("AUTO", and what it puts for a quicksave). Nothing when the row has none.
  const numberOf = (r) => (typeof r.fileNum === 'number' ? String(Math.round(r.fileNum)) : typeof r.fileNum === 'string' ? r.fileNum.trim() : '');
</script>

<Panel {art} {title} flush>
  {#snippet aside()}
    {#if rows && read.processed < read.total}
      <span class="reading"><Spinner size={30} /><span>Reading {read.processed} of {read.total}</span></span>
    {/if}
  {/snippet}
  <div class="saves">
    {#if !rows}
      <div class="none"><Spinner label="Reading the saved games..." /></div>
    {:else if !rows.length}
      <div class="none"><Empty art="empty-saves" title="No saved games." /></div>
    {:else}
      <div class="rows">
        {#if filter}<FilterField {filter} count={items.length} total={rows.length} />{/if}
        <List
          items={items}
          bind:selected={() => Math.max(0, kept.indexOf(selected)), (to) => (selected = kept[to] ?? selected)}
          bind:this={list}
          label={characters ? 'Characters' : 'Saved games'}
          same={(r) => `${r.isNew ? 'new' : ''}|${r.text}`}
          {place}
          onpick={(r, to) => onpick?.(r, kept[to])}
        >
          {#snippet row(r, here)}
            <Row
              mark={r.isNew ? 'plus' : ''}
              label={nameOf(r, characters)}
              find={filter?.text ?? ''}
              tone={r.isNew ? 'warm' : r.corrupt || r.obsolete ? 'loss' : ''}
              selected={here.selected}
            >
              <!-- The icon, then the save's number on a plate of the theme's metal in front of its name, as the
                   game's own list has it. The new save's plate is empty space, so its name lines up with the rest. -->
              {#snippet lead()}
                <span class="lead">
                  <Art name={artOf(r)} size={44} glow lit={here.selected} />
                  {#if !characters}
                    {@const number = numberOf(r)}
                    <span class="plate" class:blank={!number} class:word={number && typeof r.fileNum !== 'number'} class:lit={here.selected}>
                      <span class="face">{number}</span>
                    </span>
                  {/if}
                </span>
              {/snippet}
              {#snippet trail()}
                {#if r.corrupt}
                  <Tag label="Corrupt" tone="loss" />
                {:else if r.obsolete}
                  <Tag label="Obsolete" tone="loss" />
                {/if}
                {#if !characters && !r.isNew}
                  <span class="whose" class:lit={here.selected}>{r.name ?? r.file?.name ?? ''}</span>
                  {#if level(r) > 0}<span class="level" class:lit={here.selected}>Level {level(r)}</span>{/if}
                {/if}
              {/snippet}
            </Row>
          {/snippet}
          {#snippet empty()}
            <Empty icon="search" title="No save is called that." note="Esc clears the filter." />
          {/snippet}
        </List>
      </div>

      <!-- The chosen save: its picture, and what the game knows of it. -->
      {#if row && !characters}
        <div class="card"><SaveCard {row} art={artOf(row)} /></div>
      {/if}
    {/if}
  </div>
</Panel>

<style>
  /* The game is still reading the saves: how far it is, at the right of the heading. */
  .reading {
    display: flex;
    align-items: center;
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .reading :global(.waiting) {
    margin-right: var(--ls-s2);
  }

  /* The saves at the left, the chosen one's card at the right. */
  .saves {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .rows {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
  }

  /* Who a save is of stands at the right of its row and gives way to the save's name: each ends in an
     ellipsis when there is no room for both. Row.svelte lets its right end push the name out. */
  .saves .rows :global(.text) {
    flex: 1 1 auto;
  }

  .saves .rows :global(.end) {
    flex: none;
    min-width: 0;
    max-width: 44%;
  }

  /* The row's icon, and the save's number after it. */
  .lead {
    display: flex;
    align-items: center;
  }

  /* The number: struck on a dark face in a rim of the theme's metal, as a seal is (mcm's Seal.svelte), but a
     plate, so that a number of four or five figures fits. Every plate is at least as wide as the game's words
     (AUTO, QUICK), so the names after them line up down the list. */
  .plate {
    display: flex;
    flex: none;
    min-width: calc(var(--u) * 80);
    height: calc(var(--u) * 34);
    box-sizing: border-box;
    margin-left: calc(var(--u) * 12);
    padding: 1.5px;
    border-radius: calc(var(--u) * 7);
    background: linear-gradient(160deg, var(--ls-metal-0), var(--ls-metal) 45%, var(--ls-metal-soft));
    opacity: .8;
    transition:
      opacity var(--ls-t2) ease,
      box-shadow var(--ls-t2) ease;
  }

  .face {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
    padding: 0 calc(var(--u) * 9);
    border-radius: calc(var(--u) * 6);
    background: radial-gradient(ellipse at 50% 30%, #1c2229, #0a0c0f 80%);
    font-size: var(--ls-text-body);
    font-weight: 600;
    font-variant-numeric: tabular-nums;
    line-height: 1;
    letter-spacing: .03em;
    color: var(--ls-ink);
    transition: color var(--ls-t2) ease;
  }

  /* A save of the game's: its word in small capitals, quieter than a number. */
  .plate.word .face {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .plate.blank {
    visibility: hidden;
  }

  .plate.lit {
    opacity: 1;
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-ice-rgb), .35);
  }

  .plate.lit .face {
    color: var(--ls-ice);
    text-shadow: 0 0 calc(var(--u) * 12) rgba(var(--ls-ice-rgb), .6);
  }

  .whose,
  .level {
    margin-left: calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
    transition: color var(--ls-t2) ease;
  }

  .whose {
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  /* The levels stand in a column of their own, so they line up down the list. */
  .level {
    flex: none;
    min-width: calc(var(--u) * 82);
    text-align: right;
    color: var(--ls-mute);
  }

  .whose.lit,
  .level.lit {
    color: var(--ls-ink);
  }

  /* Nothing to list, or not yet: said in the middle of the plate. */
  .none {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
  }

  /* A line down its left side, which fades as it falls. */
  .card {
    flex: none;
    padding: var(--ls-s5);
    background: linear-gradient(180deg, rgba(255, 255, 255, .2), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0)) left top / 1px 100% no-repeat;
  }
</style>
