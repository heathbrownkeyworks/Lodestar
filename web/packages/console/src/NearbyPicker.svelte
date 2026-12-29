<script>
  import { onMount } from 'svelte';
  import { listWindow, showRow } from '@lodestar/ui';
  import { artBase } from '@lodestar/ui/paths';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';

  let {
    refs = [],
    loading = false,
    selectedId = '',
    onPick,
    onRefresh,
    onClose,
  } = $props();

  const categories = ['All', 'Actor', 'Container', 'Door', 'Activator', 'Item'];
  let activeCat = $state('All');
  let query = $state('');
  let selectedIdx = $state(0);
  let listEl = $state(null);
  let inputEl = $state(null);
  let scrollWin = $state(null);

  onMount(() => {
    requestAnimationFrame(() => inputEl?.focus());
  });

  const filtered = $derived.by(() => {
    const q = query.trim().toLowerCase();
    return refs.filter((r) => {
      if (activeCat !== 'All' && r.category !== activeCat && r.category !== 'Crosshair' && r.category !== 'Player') {
        return false;
      }
      if (!q) return true;
      return (
        r.name.toLowerCase().includes(q) ||
        r.id.toLowerCase().includes(q) ||
        (r.mod ?? '').toLowerCase().includes(q) ||
        r.type.toLowerCase().includes(q)
      );
    });
  });

  $effect(() => {
    if (selectedIdx >= filtered.length) selectedIdx = Math.max(0, filtered.length - 1);
  });

  function syncScroll() {
    scrollWin = listWindow(listEl);
  }

  $effect(() => {
    const idx = selectedIdx;
    const el = listEl;
    void filtered.length;
    const raf = requestAnimationFrame(() => {
      showRow(el, idx);
      syncScroll();
    });
    return () => cancelAnimationFrame(raf);
  });

  function stepCategory(dir) {
    const idx = categories.indexOf(activeCat);
    activeCat = categories[(idx + categories.length + dir) % categories.length];
    selectedIdx = 0;
  }

  function choose(ref) {
    if (!ref) return;
    onPick?.(ref.id);
    onClose?.();
  }

  export function handleAction(action) {
    if (action === 'up') {
      if (filtered.length) selectedIdx = (selectedIdx - 1 + filtered.length) % filtered.length;
      return true;
    }
    if (action === 'down') {
      if (filtered.length) selectedIdx = (selectedIdx + 1) % filtered.length;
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
      choose(filtered[selectedIdx]);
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
      choose(filtered[selectedIdx]);
    } else if (e.code === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      onClose?.();
    }
  }
</script>

<div class="backdrop" role="presentation" onclick={() => onClose?.()}>
  <div class="modal" role="dialog" tabindex="-1" aria-label="Nearby References" onclick={(e) => e.stopPropagation()} onkeydown={onKeydown}>
    <img class="win-corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
    <img class="win-corner far" src="{artBase()}icons/corner.png" alt="" draggable="false" />
    <div class="accent-bar" aria-hidden="true"></div>
    <div class="modal-ticks-top" aria-hidden="true"></div>
    <div class="modal-ticks-bot" aria-hidden="true"></div>
    <header class="head">
      <div>
        <span class="kicker">REFERENCE PICKER</span>
        <h3>Nearby World References</h3>
      </div>
      <div class="head-actions">
        <button type="button" class="mini-btn" onclick={() => onRefresh?.()}>Rescan</button>
        <button type="button" class="close-btn" onclick={() => onClose?.()} title="Close">✕</button>
      </div>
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
      <span class="search-prompt">@</span>
      <input
        bind:this={inputEl}
        type="text"
        class="search-input"
        placeholder="Filter by name, FormID, or mod..."
        bind:value={query}
      />
    </div>

    <div class="list-wrap">
      <div class="list" bind:this={listEl} onwheel={onWheel}>
        {#if loading}
          <div class="empty">Scanning loaded cells...</div>
        {:else if !filtered.length}
          <div class="empty">No references found nearby.</div>
        {:else}
          {#each filtered as ref, i (ref.id)}
            <button
              type="button"
              class="row"
              class:selected={i === selectedIdx}
              class:current={ref.id === selectedId}
              onmouseenter={() => (selectedIdx = i)}
              onclick={() => choose(ref)}
            >
              <div class="row-main">
                <span class="tag" class:crosshair={ref.category === 'Crosshair'} class:player={ref.category === 'Player'}>
                  {ref.category}
                </span>
                <span class="name">{ref.name}</span>
                <span class="dist">{ref.distance}m</span>
              </div>
              <div class="row-meta">
                <span class="fid">{ref.id}</span>
                <span class="sep">·</span>
                <span>{ref.type}</span>
                {#if ref.mod}
                  <span class="sep">·</span>
                  <span class="mod">{ref.mod}</span>
                {/if}
              </div>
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
      <span>LB / RB: Filter</span>
      <span>A / Click: Select Ref</span>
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
    width: calc(var(--uf) * 740);
    max-width: 90vw;
    height: calc(var(--uf) * 600);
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

  .head-actions {
    display: flex;
    align-items: center;
  }

  .mini-btn {
    margin-right: calc(var(--u) * 8);
    padding: calc(var(--u) * 5) calc(var(--u) * 12);
    border: 1px solid var(--ls-term-border);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-accent);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    text-transform: uppercase;
    letter-spacing: .1em;
    cursor: pointer;
  }

  .mini-btn:hover {
    background: rgba(var(--ls-term-accent-rgb), .16);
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
    padding: calc(var(--u) * 5) calc(var(--u) * 11);
    border: 1px solid transparent;
    border-radius: var(--ls-radius);
    background: transparent;
    color: var(--ls-term-dim);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12.5);
    text-transform: uppercase;
    letter-spacing: .08em;
    cursor: pointer;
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
    font-size: calc(var(--u) * 15);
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

  .row.current::before {
    background: var(--ls-term-accent-2);
  }

  .row-main {
    display: flex;
    align-items: center;
  }

  .tag {
    margin-right: calc(var(--u) * 10);
    padding: calc(var(--u) * 2) calc(var(--u) * 7);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11);
    text-transform: uppercase;
    color: var(--ls-term-dim);
  }

  .tag.crosshair {
    border-color: var(--ls-term-accent);
    color: var(--ls-term-accent);
  }

  .tag.player {
    border-color: var(--ls-term-accent-2);
    color: var(--ls-term-accent-2);
  }

  .name {
    flex: 1;
    font-family: var(--ls-font);
    font-size: calc(var(--u) * 16);
    font-weight: 500;
    color: var(--ls-ink);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .dist {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 13);
    color: var(--ls-term-dim);
  }

  .row-meta {
    margin-top: calc(var(--u) * 3);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12.5);
    color: var(--ls-term-dim);
  }

  .fid {
    color: var(--ls-term-formid);
  }

  .sep {
    margin: 0 calc(var(--u) * 6);
    opacity: .45;
  }

  .mod {
    color: var(--ls-term-fg);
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
