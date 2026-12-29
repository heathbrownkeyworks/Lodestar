<script>
  // Three-column Load screen for the Main Menu:
  //   Left:   Characters sidebar (All Characters at top, then each character sorted newest-played first)
  //   Middle: Filtered save list for the chosen character
  //   Right:  Preview card for the selected save
  // Keeps the Main Menu entries column visible and clickable beside it.
  import { onMount, tick } from 'svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import SaveCard, { levelOf as level } from '@lodestar/ui/SaveCard.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import { nameOf } from '@lodestar/ui/Saves.svelte';

  let {
    characterList = null,
    selectedChar = 'all',
    charCursor = $bindable(0),
    focusPane = 'saves',
    rows = null,
    selected = $bindable(0),
    read = { processed: 0, total: 0 },
    filter = null,
    visible = null,
    onSelectCharacter,
    onpick,
  } = $props();

  let list = $state();
  let charScrollEl;
  let charView = $state(null);

  const kept = $derived(visible ?? rows?.map((r, at) => at) ?? []);
  const items = $derived(kept.map((at) => rows[at]));
  const row = $derived(kept.includes(selected) ? rows?.[selected] : undefined);

  const charItems = $derived(characterList?.items ?? []);
  const totalSavesAll = $derived(characterList?.total ?? rows?.length ?? 0);
  const activeEntry = $derived(selectedChar === 'all' ? null : charItems.find((c) => c.id === selectedChar) ?? null);
  const middleTitle = $derived(selectedChar === 'all' ? 'All Saves' : activeEntry?.text ? `${activeEntry.text}'s Saves` : 'Saves');
  const middleCount = $derived(rows ? (read.total > rows.length ? read.total : rows.length) : activeEntry?.count ?? 0);

  export function act(action, event) {
    return list?.act(action, event);
  }

  const artOf = (r) => (r.corrupt || r.obsolete ? 'save-broken' : 'save');
  const numberOf = (r) => (typeof r.fileNum === 'number' ? String(Math.round(r.fileNum)) : typeof r.fileNum === 'string' ? r.fileNum.trim() : '');

  function readCharScroll() {
    if (!charScrollEl || charScrollEl.scrollHeight <= charScrollEl.clientHeight + 1) {
      charView = null;
      return;
    }
    charView = {
      top: charScrollEl.scrollTop / charScrollEl.scrollHeight,
      size: charScrollEl.clientHeight / charScrollEl.scrollHeight,
    };
  }

  $effect(() => {
    charCursor;
    focusPane;
    charItems.length;
    tick().then(() => {
      const target = charScrollEl?.querySelector(`[data-char-index="${charCursor}"]`);
      if (target && charScrollEl) {
        const top = target.offsetTop;
        const bottom = top + target.offsetHeight;
        if (top < charScrollEl.scrollTop) charScrollEl.scrollTop = Math.max(0, top - 8);
        else if (bottom > charScrollEl.scrollTop + charScrollEl.clientHeight) {
          charScrollEl.scrollTop = bottom - charScrollEl.clientHeight + 8;
        }
      }
      readCharScroll();
    });
  });

  onMount(() => {
    readCharScroll();
    const watch = typeof ResizeObserver === 'function' ? new ResizeObserver(readCharScroll) : null;
    if (charScrollEl) watch?.observe(charScrollEl);
    return () => watch?.disconnect();
  });

  function pickChar(idOrAll, index) {
    charCursor = index;
    onSelectCharacter?.(idOrAll);
  }
</script>

<Panel art="load" title="Load" flush>
  <div class="load-body">
    <!-- Left column: Characters sidebar -->
    <div class="chars" class:focused={focusPane === 'characters'}>
      <div class="chars-head">Characters</div>
      <div class="chars-wrap">
        <div class="chars-scroll" role="listbox" aria-label="Characters" bind:this={charScrollEl} onscroll={readCharScroll}>
          <button
            type="button"
            class="char-row all-row"
            class:selected={selectedChar === 'all'}
            class:cursor={focusPane === 'characters' && charCursor === 0}
            role="option"
            aria-selected={selectedChar === 'all'}
            data-char-index="0"
            tabindex="-1"
            onclick={() => pickChar('all', 0)}
          >
            <span class="char-wash"></span>
            <span class="char-pip"></span>
            <span class="char-name">All Characters</span>
            <span class="char-count">{totalSavesAll}</span>
          </button>

          {#if charItems.length}
            <div class="char-rule"></div>
          {/if}

          {#each charItems as ch, i (ch.id)}
            <button
              type="button"
              class="char-row"
              class:selected={selectedChar === ch.id}
              class:cursor={focusPane === 'characters' && charCursor === i + 1}
              role="option"
              aria-selected={selectedChar === ch.id}
              data-char-index={i + 1}
              tabindex="-1"
              onclick={() => pickChar(ch.id, i + 1)}
            >
              <span class="char-wash"></span>
              <span class="char-pip"></span>
              <span class="char-name">{ch.text?.trim() ? ch.text : 'Unnamed'}</span>
              {#if ch.count !== undefined}<span class="char-count">{ch.count}</span>{/if}
            </button>
          {/each}
        </div>
        {#if charView}
          <div class="chars-bar">
            <Scrollbar top={charView.top} size={charView.size} onseek={(part) => (charScrollEl && (charScrollEl.scrollTop = part * charScrollEl.scrollHeight), readCharScroll())} />
          </div>
        {/if}
      </div>
    </div>

    <!-- Middle column: Active character's save list -->
    <div class="saves-col">
      <div class="saves-head">
        <span class="saves-title">{middleTitle}</span>
        {#if rows && read.processed < read.total}
          <span class="saves-reading"><Spinner size={24} /><span>Reading {read.processed} of {read.total}</span></span>
        {:else}
          <span class="saves-tally">{middleCount === 1 ? '1 save' : `${middleCount} saves`}</span>
        {/if}
      </div>

      {#if filter && rows && rows.length}
        <div class="saves-filter">
          <FilterField {filter} count={items.length} total={rows.length} label="Filter" />
        </div>
      {/if}

      <div class="saves-list">
        {#if !rows}
          <div class="none"><Spinner label="Reading the saved games..." /></div>
        {:else if !rows.length}
          <div class="none"><Empty art="empty-saves" title="No saved games." /></div>
        {:else}
          <List
            {items}
            bind:selected={() => Math.max(0, kept.indexOf(selected)), (to) => (selected = kept[to] ?? selected)}
            bind:this={list}
            label="Saved games"
            same={(r) => `${r.isNew ? 'new' : ''}|${r.text}`}
            place={`mainmenu/load/${selectedChar}`}
            quiet={focusPane === 'characters'}
            onpick={(r, to) => onpick?.(r, kept[to])}
          >
            {#snippet row(r, here)}
              <Row
                label={nameOf(r, false)}
                find={filter?.text ?? ''}
                tone={r.corrupt || r.obsolete ? 'loss' : ''}
                selected={here.selected}
              >
                {#snippet lead()}
                  {@const number = numberOf(r)}
                  <span class="lead">
                    <Art name={artOf(r)} size={42} glow lit={here.selected} />
                    <span class="plate" class:blank={!number} class:word={number && typeof r.fileNum !== 'number'} class:lit={here.selected}>
                      <span class="face">{number}</span>
                    </span>
                  </span>
                {/snippet}
                {#snippet trail()}
                  {#if r.corrupt}
                    <Tag label="Corrupt" tone="loss" />
                  {:else if r.obsolete}
                    <Tag label="Obsolete" tone="loss" />
                  {/if}
                  {#if selectedChar === 'all'}
                    <span class="whose" class:lit={here.selected}>{r.name ?? r.file?.name ?? ''}</span>
                  {/if}
                  {#if level(r) > 0}
                    <span class="level" class:lit={here.selected}>Level {level(r)}</span>
                  {/if}
                {/snippet}
              </Row>
            {/snippet}
            {#snippet empty()}
              <Empty icon="search" title="No save is called that." note="Esc clears the filter." />
            {/snippet}
          </List>
        {/if}
      </div>
    </div>

    <!-- Right column: Selected save preview card -->
    <div class="card-col">
      {#if row}
        <SaveCard {row} art={artOf(row)} width={368} />
      {/if}
    </div>
  </div>
</Panel>

<style>
  .load-body {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
  }

  /* ---- Left column: Characters ---- */
  .chars {
    display: flex;
    flex-direction: column;
    flex: none;
    width: calc(var(--uf) * 244);
    min-height: 0;
    padding: var(--ls-s4) 0;
    background: linear-gradient(180deg, rgba(255, 255, 255, .18), rgba(255, 255, 255, .05) 75%, rgba(255, 255, 255, 0)) right top / 1px 100% no-repeat;
  }

  .chars-head {
    flex: none;
    margin: 0 calc(var(--u) * 16) calc(var(--u) * 10);
    padding-bottom: calc(var(--u) * 8);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
    background: var(--ls-rule-lead) left bottom / 100% 1px no-repeat;
  }

  .chars.focused .chars-head {
    color: var(--ls-ice);
  }

  .chars-wrap {
    position: relative;
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .chars-scroll {
    flex: 1;
    min-height: 0;
    overflow-y: auto;
    overflow-x: hidden;
    padding-right: calc(var(--u) * 6);
  }

  .chars-scroll::-webkit-scrollbar {
    display: none;
  }

  .chars-bar {
    position: absolute;
    top: 0;
    right: calc(var(--u) * 2);
    bottom: 0;
  }

  .char-rule {
    height: 1px;
    margin: calc(var(--u) * 6) calc(var(--u) * 16);
    background: var(--ls-rule-soft);
  }

  .char-row {
    position: relative;
    display: flex;
    align-items: center;
    width: 100%;
    height: calc(var(--u) * 44);
    margin: 0;
    padding: 0 calc(var(--u) * 16) 0 calc(var(--u) * 24);
    box-sizing: border-box;
    border: 1px solid transparent;
    background: none;
    font: inherit;
    font-size: var(--ls-text-small);
    text-align: left;
    color: var(--ls-mute);
    cursor: pointer;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease;
  }

  .char-row:hover {
    color: var(--ls-ink);
  }

  .char-wash {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    opacity: 0;
    background:
      linear-gradient(180deg, rgb(var(--ls-ice-rgb)), rgba(var(--ls-ice-rgb), .5)) left center / calc(var(--u) * 3) 68% no-repeat,
      var(--ls-wash);
    pointer-events: none;
    transition: opacity var(--ls-t2) ease;
  }

  .char-pip {
    position: absolute;
    top: 50%;
    left: calc(var(--u) * 9);
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin-top: calc(var(--u) * -3.5);
    transform: rotate(45deg) scale(0);
    background: var(--ls-ice);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-ice-rgb), .9);
    pointer-events: none;
    transition: transform var(--ls-t2) var(--ls-ease-spring);
  }

  .char-row.selected {
    color: var(--ls-ink);
  }

  .char-row.selected .char-wash {
    opacity: 1;
  }

  .char-row.selected .char-pip {
    transform: rotate(45deg) scale(1);
  }

  .char-row.cursor {
    color: var(--ls-ink);
    border-color: rgba(var(--ls-ice-rgb), .48);
    background: rgba(var(--ls-ice-rgb), .08);
  }

  .char-name {
    position: relative;
    flex: 1;
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .char-count {
    position: relative;
    flex: none;
    margin-left: calc(var(--u) * 10);
    font-size: var(--ls-text-caption);
    font-variant-numeric: tabular-nums;
    color: var(--ls-faint);
  }

  .char-row.selected .char-count {
    color: var(--ls-ink-2);
  }

  /* ---- Middle column: Saves list ---- */
  .saves-col {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
    min-height: 0;
  }

  .saves-head {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    flex: none;
    padding: var(--ls-s4) var(--ls-s4) calc(var(--u) * 6);
  }

  .saves-title {
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    font-size: var(--ls-text-subhead);
    font-weight: var(--ls-heading-weight);
    color: var(--ls-ink);
  }

  .saves-tally {
    flex: none;
    margin-left: var(--ls-s3);
    font-size: var(--ls-text-small);
    font-variant-numeric: tabular-nums;
    color: var(--ls-mute);
  }

  .saves-reading {
    display: flex;
    align-items: center;
    flex: none;
    margin-left: var(--ls-s3);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .saves-reading :global(.waiting) {
    margin-right: var(--ls-s2);
  }

  .saves-filter {
    flex: none;
  }

  .saves-list {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-width: 0;
    min-height: 0;
  }

  .saves-list :global(.text) {
    flex: 1 1 auto;
  }

  .saves-list :global(.end) {
    flex: none;
    min-width: 0;
    max-width: 44%;
  }

  .lead {
    display: flex;
    align-items: center;
  }

  .plate {
    display: flex;
    flex: none;
    min-width: calc(var(--u) * 74);
    height: calc(var(--u) * 32);
    box-sizing: border-box;
    margin-left: calc(var(--u) * 10);
    padding: 1.5px;
    border-radius: calc(var(--u) * 7);
    background: linear-gradient(160deg, var(--ls-metal-0), var(--ls-metal) 45%, var(--ls-metal-soft));
    opacity: .8;
    transition: opacity var(--ls-t2) ease, box-shadow var(--ls-t2) ease;
  }

  .face {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
    padding: 0 calc(var(--u) * 8);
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
    margin-left: calc(var(--u) * 10);
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
    transition: color var(--ls-t2) ease;
  }

  .whose {
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .level {
    flex: none;
    min-width: calc(var(--u) * 76);
    text-align: right;
    color: var(--ls-mute);
  }

  .whose.lit,
  .level.lit {
    color: var(--ls-ink);
  }

  .none {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
  }

  /* ---- Right column: Save preview card ---- */
  .card-col {
    flex: none;
    width: calc(var(--uf) * 408);
    box-sizing: border-box;
    padding: var(--ls-s4);
    background: linear-gradient(180deg, rgba(255, 255, 255, .2), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0)) left top / 1px 100% no-repeat;
  }
</style>
