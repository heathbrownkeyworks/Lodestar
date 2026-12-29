<script>
  import { onMount } from 'svelte';
  import { listWindow, showRow } from '@lodestar/ui';
  import { artBase } from '@lodestar/ui/paths';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';

  let {
    quick = [],
    history = [],
    hasRef = false,
    initialTab = 'All',
    onRun,
    onFill,
    onClose,
  } = $props();

  const categories = ['All', 'Player', 'Target', 'World', 'Debug', 'History'];
  let activeCat = $state('All');
  let query = $state('');
  let selectedIdx = $state(0);
  let listEl = $state(null);
  let scrollWin = $state(null);
  let inputEl = $state(null);

  $effect(() => {
    activeCat = categories.includes(initialTab) ? initialTab : 'All';
    query = '';
    selectedIdx = 0;
  });

  const items = $derived.by(() => {
    const q = query.trim().toLowerCase();
    if (activeCat === 'History') {
      const rev = [...history].reverse();
      return rev
        .filter((cmd) => !q || cmd.toLowerCase().includes(q))
        .map((cmd, idx) => ({
          id: `hist-${idx}`,
          category: 'History',
          label: cmd,
          command: cmd,
          desc: 'Saved command from history',
          needsRef: false,
          fillOnly: false,
        }));
    }
    return quick.filter((item) => {
      if (activeCat !== 'All' && item.category !== activeCat) return false;
      if (!q) return true;
      return (
        item.label.toLowerCase().includes(q) ||
        item.command.toLowerCase().includes(q) ||
        item.desc.toLowerCase().includes(q)
      );
    });
  });

  $effect(() => {
    if (selectedIdx >= items.length) selectedIdx = Math.max(0, items.length - 1);
  });

  function syncScroll() {
    scrollWin = listWindow(listEl);
  }

  $effect(() => {
    const idx = selectedIdx;
    const el = listEl;
    void items.length;
    const raf = requestAnimationFrame(() => {
      showRow(el, idx);
      syncScroll();
    });
    return () => cancelAnimationFrame(raf);
  });

  function activate(item) {
    if (!item) return;
    if (item.needsRef && !hasRef) return;
    if (item.fillOnly) onFill?.(item.command);
    else onRun?.(item.command);
    onClose?.();
  }

  function stepCategory(dir) {
    const idx = categories.indexOf(activeCat);
    activeCat = categories[(idx + categories.length + dir) % categories.length];
    selectedIdx = 0;
  }

  export function handleAction(action) {
    if (action === 'up') {
      if (items.length) selectedIdx = (selectedIdx - 1 + items.length) % items.length;
      return true;
    }
    if (action === 'down') {
      if (items.length) selectedIdx = (selectedIdx + 1) % items.length;
      return true;
    }
    if (action === 'previousTab' || action === 'left') {
      stepCategory(-1);
      return true;
    }
    if (action === 'nextTab' || action === 'right') {
      stepCategory(1);
      return true;
    }
    if (action === 'accept') {
      activate(items[selectedIdx]);
      return true;
    }
    if (action === 'back' || action === 'cancel') {
      onClose?.();
      return true;
    }
    return false;
  }

  function onWheel(e) {
    if (!listEl) return;
    listEl.scrollTop += Math.sign(e.deltaY) * 64;
    syncScroll();
  }

  function onSeek(top) {
    if (!listEl) return;
    listEl.scrollTop = top * listEl.scrollHeight;
    syncScroll();
  }

  onMount(() => {
    requestAnimationFrame(() => inputEl?.focus());
  });

  function onKeydown(e) {
    if (e.code === 'ArrowUp') {
      e.preventDefault();
      e.stopPropagation();
      handleAction('up');
    } else if (e.code === 'ArrowDown') {
      e.preventDefault();
      e.stopPropagation();
      handleAction('down');
    } else if (e.code === 'Enter' || e.code === 'NumpadEnter') {
      e.preventDefault();
      e.stopPropagation();
      activate(items[selectedIdx]);
    } else if (e.code === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      onClose?.();
    }
  }
</script>

<div class="backdrop" role="presentation" onclick={() => onClose?.()}>
  <div class="modal" role="dialog" tabindex="-1" aria-label="Quick Commands" onclick={(e) => e.stopPropagation()} onkeydown={onKeydown}>
    <img class="win-corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
    <img class="win-corner far" src="{artBase()}icons/corner.png" alt="" draggable="false" />
    <div class="accent-bar" aria-hidden="true"></div>
    <div class="modal-ticks-top" aria-hidden="true"></div>
    <div class="modal-ticks-bot" aria-hidden="true"></div>
    <header class="head">
      <div class="title-group">
        <span class="kicker">COMMAND PALETTE</span>
        <h3>Quick Commands &amp; History</h3>
      </div>
      <button type="button" class="close-btn" onclick={() => onClose?.()} title="Close">✕</button>
    </header>

    <div class="cats" role="tablist">
      {#each categories as cat}
        <button
          type="button"
          class="cat"
          class:active={activeCat === cat}
          role="tab"
          aria-selected={activeCat === cat}
          onclick={() => { activeCat = cat; selectedIdx = 0; }}
        >
          {cat}
        </button>
      {/each}
    </div>

    <div class="search-row">
      <span class="search-prompt">?</span>
      <input
        bind:this={inputEl}
        type="text"
        class="search-input"
        placeholder="Filter commands or history..."
        bind:value={query}
      />
      {#if query}
        <button type="button" class="clear-q" onclick={() => { query = ''; selectedIdx = 0; }}>Clear</button>
      {/if}
    </div>

    <div class="list-wrap">
      <div class="list" bind:this={listEl} onwheel={onWheel}>
        {#if !items.length}
          <div class="empty">No matching commands.</div>
        {:else}
          {#each items as item, i (item.id)}
            {@const disabled = item.needsRef && !hasRef}
            <button
              type="button"
              class="row"
              class:selected={i === selectedIdx}
              class:disabled
              onmouseenter={() => (selectedIdx = i)}
              onclick={() => activate(item)}
            >
              <div class="row-top">
                <span class="row-label">{item.label}</span>
                <span class="row-badges">
                  {#if item.needsRef}
                    <span class="badge" class:warn={!hasRef}>{hasRef ? 'TARGET' : 'NEEDS REF'}</span>
                  {/if}
                  {#if item.fillOnly}
                    <span class="badge edit">EDIT</span>
                  {/if}
                  <span class="row-cmd">{item.command}</span>
                </span>
              </div>
              <div class="row-desc">{item.desc}</div>
            </button>
          {/each}
        {/if}
      </div>
      {#if scrollWin}
        <Scrollbar top={scrollWin.top} size={scrollWin.size} onseek={onSeek} />
      {/if}
    </div>

    <footer class="foot">
      <span>D-Pad / Arrows: Move</span>
      <span>LB / RB: Category</span>
      <span>A / Click: Execute</span>
      <span>B / Esc: Close</span>
    </footer>
  </div>
</div>

<style>
  .backdrop {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    z-index: 40;
    display: flex;
    align-items: center;
    justify-content: center;
    background: var(--ls-scrim);
  }

  .modal {
    position: relative;
    width: calc(var(--uf) * 780);
    max-width: 90vw;
    height: calc(var(--uf) * 620);
    max-height: 82vh;
    display: flex;
    flex-direction: column;
    background: var(--ls-term-plate);
    border: 0;
    border-radius: var(--ls-radius);
    box-shadow: var(--ls-elevation-high);
    overflow: visible;
    animation: ls-pop var(--ls-t2) var(--ls-ease-out) both;
  }

  .win-corner {
    position: absolute;
    top: calc(var(--uf) * -7);
    left: calc(var(--uf) * -7);
    width: calc(var(--uf) * 48);
    height: calc(var(--uf) * 48);
    pointer-events: none;
    z-index: 4;
  }

  .win-corner.far {
    top: auto;
    left: auto;
    right: calc(var(--uf) * -7);
    bottom: calc(var(--uf) * -7);
    transform: rotate(180deg);
  }

  :global(html[data-theme="regal"]) .win-corner,
  :global(html[data-theme="obsidian"]) .win-corner,
  :global(html[data-theme="frost"]) .win-corner,
  :global(html[data-theme="ostim"]) .win-corner {
    display: none;
  }

  .accent-bar {
    position: absolute;
    top: 0;
    left: 0;
    right: 0;
    z-index: 3;
    height: 1px;
    background: linear-gradient(90deg, rgba(255, 255, 255, .56), rgba(169, 212, 245, .28) 55%, rgba(255, 255, 255, .08));
    pointer-events: none;
  }

  .modal-ticks-top,
  .modal-ticks-bot {
    display: none;
    position: absolute;
    left: calc(var(--uf) * 5);
    right: calc(var(--uf) * 5);
    height: calc(var(--uf) * 16);
    pointer-events: none;
    z-index: 3;
  }

  :global(html[data-theme="regal"]) .accent-bar {
    height: calc(var(--u) * 6 + 1px);
    background:
      linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0), rgba(var(--ls-ink-rgb), .22) 20%, rgba(var(--ls-ink-rgb), .95) 50%, rgba(var(--ls-ink-rgb), .22) 80%, rgba(var(--ls-ink-rgb), 0)) left top / 100% 1px no-repeat,
      linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0) 34%, rgba(var(--ls-ink-rgb), .3) 34%, rgba(var(--ls-ink-rgb), .42) 50%, rgba(var(--ls-ink-rgb), .3) 66%, rgba(var(--ls-ink-rgb), 0) 66%) left bottom / 100% 1px no-repeat;
  }

  :global(html[data-theme="obsidian"]) .accent-bar {
    display: none;
  }

  :global(html[data-theme="obsidian"]) .modal-ticks-top {
    display: block;
    top: calc(var(--uf) * 5);
    background:
      linear-gradient(#fff, #fff) left top / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) left top / 1px 100% no-repeat,
      linear-gradient(#fff, #fff) right top / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) right top / 1px 100% no-repeat;
  }

  :global(html[data-theme="obsidian"]) .modal-ticks-bot {
    display: block;
    bottom: calc(var(--uf) * 5);
    background:
      linear-gradient(#fff, #fff) left bottom / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) left bottom / 1px 100% no-repeat,
      linear-gradient(#fff, #fff) right bottom / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) right bottom / 1px 100% no-repeat;
  }

  :global(html[data-theme="frost"]) .accent-bar {
    height: 1px;
    background: var(--lsfr-edge-top);
  }

  :global(html[data-theme="frost"]) .modal::before {
    content: '';
    position: absolute;
    top: 0;
    left: 0;
    bottom: 0;
    width: 1px;
    background: var(--lsfr-edge-side);
    pointer-events: none;
    z-index: 3;
  }

  :global(html[data-theme="ostim"]) .accent-bar {
    height: calc(var(--uf) * 26);
    background: var(--lsos-clasp-top);
  }

  :global(html[data-theme="ostim"]) .modal-ticks-bot {
    display: block;
    left: 0;
    right: 0;
    bottom: 0;
    height: calc(var(--uf) * 26);
    background: var(--lsos-clasp-bot);
  }

  .head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: calc(var(--u) * 16) calc(var(--u) * 20) calc(var(--u) * 11);
    background: var(--ls-term-bg-head);
    border-bottom: 1px solid var(--ls-term-border-soft);
  }

  .kicker {
    display: block;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    letter-spacing: .22em;
    color: var(--ls-term-accent);
  }

  .head h3 {
    margin: calc(var(--u) * 2) 0 0;
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 22);
    font-weight: var(--ls-heading-weight);
    letter-spacing: .08em;
    color: var(--ls-ink);
  }

  .close-btn {
    border: 1px solid var(--ls-term-border-soft);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-dim);
    width: calc(var(--u) * 32);
    height: calc(var(--u) * 32);
    font-size: calc(var(--u) * 16);
    cursor: pointer;
    border-radius: var(--ls-radius);
  }

  .close-btn:hover {
    color: var(--ls-ink);
    border-color: var(--ls-term-accent);
  }

  .cats {
    display: flex;
    flex-wrap: wrap;
    padding: calc(var(--u) * 8) calc(var(--u) * 14);
    background: var(--ls-term-bg-deep);
    border-bottom: 1px solid var(--ls-term-border-soft);
  }

  .cat {
    margin-right: calc(var(--u) * 6);
    padding: calc(var(--u) * 5) calc(var(--u) * 12);
    border: 1px solid transparent;
    border-radius: var(--ls-radius);
    background: transparent;
    color: var(--ls-term-dim);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 13);
    letter-spacing: .08em;
    text-transform: uppercase;
    cursor: pointer;
  }

  .cat:hover {
    color: var(--ls-term-fg);
  }

  .cat.active {
    color: var(--ls-term-btn-ink);
    background: var(--ls-term-accent);
    font-weight: 600;
  }

  .search-row {
    display: flex;
    align-items: center;
    padding: calc(var(--u) * 8) calc(var(--u) * 16);
    background: var(--ls-term-bg-raised);
    border-bottom: 1px solid var(--ls-term-border-soft);
  }

  .search-prompt {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 16);
    font-weight: 600;
    color: var(--ls-term-accent);
    margin-right: calc(var(--u) * 10);
  }

  .search-input {
    flex: 1;
    border: 0;
    outline: none;
    background: transparent;
    color: var(--ls-term-fg);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 15);
  }

  .clear-q {
    border: 1px solid var(--ls-term-border-soft);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-dim);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    padding: calc(var(--u) * 3) calc(var(--u) * 8);
    cursor: pointer;
  }

  .list-wrap {
    flex: 1;
    min-height: 0;
    display: flex;
    padding: calc(var(--u) * 6) calc(var(--u) * 6) calc(var(--u) * 6) calc(var(--u) * 12);
  }

  .list {
    flex: 1;
    min-height: 0;
    overflow: hidden;
  }

  .empty {
    padding: calc(var(--u) * 28);
    text-align: center;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 15);
    color: var(--ls-term-dim);
  }

  .row {
    position: relative;
    display: block;
    width: 100%;
    text-align: left;
    padding: calc(var(--u) * 9) calc(var(--u) * 12) calc(var(--u) * 9) calc(var(--u) * 13);
    margin-bottom: calc(var(--u) * 4);
    border: 1px solid transparent;
    border-radius: var(--ls-radius);
    background: rgba(255, 255, 255, .02);
    overflow: hidden;
    cursor: pointer;
  }

  .row::before {
    content: '';
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: 2px;
    background: transparent;
    pointer-events: none;
  }

  .row.selected {
    background: var(--ls-wash);
    border-color: var(--ls-term-border-soft);
  }

  .row.selected::before {
    background: var(--ls-term-accent);
  }

  .row.disabled {
    opacity: .45;
    cursor: not-allowed;
  }

  .row-top {
    display: flex;
    align-items: center;
    justify-content: space-between;
  }

  .row-label {
    font-family: var(--ls-font);
    font-size: calc(var(--u) * 16);
    font-weight: 500;
    color: var(--ls-ink);
  }

  .row-badges {
    display: flex;
    align-items: center;
  }

  .badge {
    margin-right: calc(var(--u) * 6);
    padding: calc(var(--u) * 1) calc(var(--u) * 6);
    border: 1px solid rgba(var(--ls-term-accent-rgb), .45);
    border-radius: var(--ls-radius);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11);
    color: var(--ls-term-accent);
  }

  .badge.warn {
    border-color: var(--ls-term-warn);
    color: var(--ls-term-warn);
  }

  .badge.edit {
    border-color: var(--ls-term-accent-2);
    color: var(--ls-term-accent-2);
  }

  .row-cmd {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 13);
    color: var(--ls-term-prompt);
  }

  .row-desc {
    margin-top: calc(var(--u) * 3);
    font-family: var(--ls-font);
    font-size: calc(var(--u) * 13);
    color: var(--ls-term-dim);
  }

  .foot {
    display: flex;
    justify-content: space-between;
    padding: calc(var(--u) * 8) calc(var(--u) * 16);
    background: var(--ls-term-bg-deep);
    border-top: 1px solid var(--ls-term-border-soft);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    color: var(--ls-term-dim);
  }
</style>
