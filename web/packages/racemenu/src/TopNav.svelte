<script>
  // Two-row horizontal top navigation bar for RaceMenu:
  //   Row 1: Group tabs (Character, Colour and paint, Added by mods, Workshop) with < > arrows
  //   Row 2: Sub-tabs of the active group, horizontally scrollable with chevrons when overflowing
  import { onMount, tick } from 'svelte';
  import Icon from '@lodestar/ui/Icon.svelte';

  let { entries = [], selected = '', onselect } = $props();

  const groups = $derived.by(() => {
    const out = [];
    for (const entry of entries) {
      let group = out.find((one) => one.name === entry.group);
      if (!group) out.push((group = { name: entry.group, entries: [] }));
      group.entries.push(entry);
    }
    return out;
  });

  const activeEntry = $derived(entries.find((one) => one.id === selected) ?? entries[0]);
  const activeGroupName = $derived(activeEntry?.group ?? groups[0]?.name ?? '');
  const activeGroup = $derived(groups.find((one) => one.name === activeGroupName) ?? groups[0] ?? null);

  // Remembers the last visited sub-tab per group so clicking a group returns right where you left off.
  let lastInGroup = {};
  $effect(() => {
    if (activeEntry?.group && activeEntry?.id) {
      lastInGroup[activeEntry.group] = activeEntry.id;
    }
  });

  export function stepGroup(by) {
    if (!groups.length) return;
    const idx = groups.findIndex((g) => g.name === activeGroupName);
    const next = groups[(idx + by + groups.length) % groups.length];
    if (next) pickGroup(next);
  }

  function pickGroup(group) {
    if (!group?.entries?.length) return;
    const remembered = lastInGroup[group.name];
    const target = group.entries.find((e) => e.id === remembered)?.id ?? group.entries[0].id;
    onselect?.(target);
  }

  let strip;
  let canScrollLeft = $state(false);
  let canScrollRight = $state(false);

  function updateScrollFlags() {
    if (!strip) {
      canScrollLeft = false;
      canScrollRight = false;
      return;
    }
    const max = strip.scrollWidth - strip.clientWidth;
    canScrollLeft = strip.scrollLeft > 1;
    canScrollRight = max > 1 && strip.scrollLeft < max - 1;
  }

  function scrollStrip(delta) {
    if (!strip) return;
    strip.scrollLeft = Math.max(0, Math.min(strip.scrollWidth - strip.clientWidth, strip.scrollLeft + delta));
    updateScrollFlags();
  }

  function onWheel(event) {
    if (!strip || strip.scrollWidth <= strip.clientWidth + 1) return;
    if (Math.abs(event.deltaY) >= Math.abs(event.deltaX) && event.deltaY !== 0) {
      event.preventDefault();
      scrollStrip(event.deltaY);
    }
  }

  $effect(() => {
    selected;
    activeGroupName;
    activeGroup?.entries?.length;
    tick().then(() => {
      const on = strip?.querySelector('[aria-selected="true"]');
      if (on && strip) {
        const margin = 32;
        const left = on.offsetLeft;
        const right = left + on.offsetWidth;
        if (left - margin < strip.scrollLeft) {
          strip.scrollLeft = Math.max(0, left - margin);
        } else if (right + margin > strip.scrollLeft + strip.clientWidth) {
          strip.scrollLeft = Math.min(strip.scrollWidth - strip.clientWidth, right + margin - strip.clientWidth);
        }
      }
      updateScrollFlags();
    });
  });

  onMount(() => {
    updateScrollFlags();
    const watch = typeof ResizeObserver === 'function' ? new ResizeObserver(updateScrollFlags) : null;
    if (strip) watch?.observe(strip);
    window.addEventListener('resize', updateScrollFlags);
    return () => {
      watch?.disconnect();
      window.removeEventListener('resize', updateScrollFlags);
    };
  });
</script>

<nav class="topnav" aria-label="Tabs">
  <!-- Row 1: Group tabs -->
  <div class="groups-row">
    <button type="button" class="arrow" aria-label="Previous group" tabindex="-1" onclick={() => stepGroup(-1)}>
      <Icon name="left" size={16} />
    </button>
    <div class="groups">
      {#each groups as group (group.name)}
        <button
          type="button"
          class="group"
          class:on={group.name === activeGroupName}
          aria-pressed={group.name === activeGroupName}
          tabindex="-1"
          onclick={() => pickGroup(group)}
        >
          <span class="group-wash"></span>
          <span class="group-label">{group.name}</span>
          <span class="group-line"></span>
        </button>
      {/each}
    </div>
    <button type="button" class="arrow" aria-label="Next group" tabindex="-1" onclick={() => stepGroup(1)}>
      <Icon name="right" size={16} />
    </button>
  </div>

  <!-- Row 2: Active group's sub-tabs -->
  <div class="subtabs-row">
    {#if canScrollLeft}
      <button type="button" class="chevron left" aria-label="Scroll tabs left" tabindex="-1" onclick={() => scrollStrip(-220)}>
        <Icon name="left" size={14} />
      </button>
    {/if}
    <div
      class="strip"
      class:fade-left={canScrollLeft && !canScrollRight}
      class:fade-right={!canScrollLeft && canScrollRight}
      class:fade-both={canScrollLeft && canScrollRight}
      role="tablist"
      aria-label={activeGroupName}
      bind:this={strip}
      onscroll={updateScrollFlags}
      onwheel={onWheel}
    >
      {#each activeGroup?.entries ?? [] as entry (entry.id)}
        <button
          type="button"
          class="subtab"
          class:on={entry.id === selected}
          role="tab"
          aria-selected={entry.id === selected}
          data-count={entry.count}
          tabindex="-1"
          onclick={() => onselect?.(entry.id)}
        >
          <span class="label">{entry.label}</span>
          <span class="subtab-line"></span>
        </button>
      {/each}
    </div>
    {#if canScrollRight}
      <button type="button" class="chevron right" aria-label="Scroll tabs right" tabindex="-1" onclick={() => scrollStrip(220)}>
        <Icon name="right" size={14} />
      </button>
    {/if}
  </div>
</nav>

<style>
  .topnav {
    display: flex;
    flex-direction: column;
    min-width: 0;
  }

  /* ---- Row 1: Groups ---- */
  .groups-row {
    position: relative;
    display: flex;
    align-items: center;
    padding-bottom: calc(var(--u) * 2);
    background: var(--ls-rule-lead) left bottom / 100% 1px no-repeat;
  }

  .groups {
    display: flex;
    align-items: stretch;
    min-width: 0;
    margin: 0 calc(var(--u) * 6);
  }

  .group {
    position: relative;
    display: flex;
    align-items: center;
    margin: 0;
    padding: calc(var(--u) * 10) calc(var(--u) * 22) calc(var(--u) * 12);
    border: 0;
    outline: none;
    background: none;
    font: inherit;
    font-size: calc(var(--u) * 18);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-mute);
    cursor: pointer;
    transition: color var(--ls-t2) ease;
  }

  .group:hover {
    color: var(--ls-ink-2);
  }

  .group.on {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), .55);
  }

  .group-wash {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    opacity: 0;
    pointer-events: none;
    background:
      radial-gradient(ellipse 72% 95% at 50% 100%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      linear-gradient(0deg, rgba(var(--ls-ice-rgb), .12), rgba(var(--ls-ice-rgb), 0) 75%);
    transition: opacity var(--ls-t2) ease;
  }

  .group.on .group-wash {
    opacity: 1;
  }

  .group-label {
    position: relative;
  }

  .group-line {
    position: absolute;
    left: calc(var(--u) * 14);
    right: calc(var(--u) * 14);
    bottom: calc(var(--u) * -2);
    height: 2px;
    opacity: 0;
    pointer-events: none;
    background: var(--ls-gradient-flat);
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-glow-near), 0 0 calc(var(--u) * 20) var(--ls-glow-far);
    transition: opacity var(--ls-t2) ease;
  }

  .group.on .group-line {
    opacity: 1;
  }

  .arrow,
  .chevron {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: none;
    margin: 0;
    padding: 0;
    border: 0;
    outline: none;
    background: none;
    color: var(--ls-ink-2);
    cursor: pointer;
    transition: color var(--ls-t1) ease;
  }

  .arrow {
    width: calc(var(--u) * 28);
    height: calc(var(--u) * 32);
  }

  .chevron {
    width: calc(var(--u) * 24);
    height: calc(var(--u) * 28);
  }

  .arrow:hover,
  .chevron:hover {
    color: var(--ls-ice);
  }

  /* ---- Row 2: Sub-tabs ---- */
  .subtabs-row {
    display: flex;
    align-items: center;
    min-width: 0;
    height: calc(var(--u) * 36);
    margin-top: calc(var(--u) * 4);
  }

  .strip {
    position: relative;
    display: flex;
    align-items: center;
    flex: 1;
    min-width: 0;
    overflow-x: auto;
    overflow-y: hidden;
    padding: 0 calc(var(--u) * 6);
  }

  .strip::-webkit-scrollbar {
    display: none;
  }

  .strip.fade-right {
    -webkit-mask-image: linear-gradient(90deg, #000 calc(100% - var(--u) * 36), rgba(0, 0, 0, 0));
  }

  .strip.fade-left {
    -webkit-mask-image: linear-gradient(90deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 36));
  }

  .strip.fade-both {
    -webkit-mask-image: linear-gradient(90deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 36), #000 calc(100% - var(--u) * 36), rgba(0, 0, 0, 0));
  }

  .subtab {
    position: relative;
    display: flex;
    align-items: center;
    flex: none;
    height: calc(var(--u) * 34);
    margin: 0;
    padding: 0 calc(var(--u) * 14);
    border: 0;
    outline: none;
    background: none;
    font: inherit;
    font-size: var(--ls-text-small);
    font-weight: 500;
    letter-spacing: .1em;
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-mute);
    cursor: pointer;
    transition: color var(--ls-t1) ease;
  }

  .subtab:hover {
    color: var(--ls-ink-2);
  }

  .subtab.on {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 12) rgba(var(--ls-ice-rgb), .5);
  }

  .label {
    position: relative;
  }

  .subtab-line {
    position: absolute;
    left: calc(var(--u) * 12);
    right: calc(var(--u) * 12);
    bottom: calc(var(--u) * 2);
    height: 2px;
    opacity: 0;
    pointer-events: none;
    background: var(--ls-gradient-flat);
    box-shadow: 0 0 calc(var(--u) * 8) var(--ls-glow-near);
    transition: opacity var(--ls-t2) ease;
  }

  .subtab.on .subtab-line {
    opacity: 1;
  }
</style>
