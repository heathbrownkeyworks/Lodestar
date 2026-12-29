<script>
  // A long list to choose one from: a head part, a paint's texture. Typing narrows it (filter.svelte.js), and,
  // for a list whose items come from mods, so does choosing one mod: the Mod button beside the filter opens the
  // mods that add to the list, each with how many it adds. A compact scrubber slider lets the player sweep
  // through the filtered list rapidly, while clicking a row chooses individually.
  //   items     [{ value, name, sub, group }]: group is the mod (plugin) an item comes from
  //   chosen    the value chosen now
  //   mod       bind it: the mod the list is narrowed to; '' or undefined for every mod (no default of its own: a
  //             page binds it to an entry that may not be there yet)
  //   query     bind it: persisted text filter for items (no default of its own for the same reason)
  //   modQuery  bind it: persisted text filter for mods (no default of its own for the same reason)
  //   loading   the list is still coming from the game
  //   armed     the keys are this picker's
  //   label     what the list is
  //   onpick    (value, final): chosen (final is false while scrubbing the slider)
  //   oncommit  (): a scrub drag ended
  import { onDestroy, untrack } from 'svelte';
  import { Filter } from '@lodestar/ui';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';

  let { items = [], chosen, mod = $bindable(), query = $bindable(), modQuery = $bindable(), loading = false, armed = () => true, label = '', onpick, oncommit } = $props();

  let at = $state(0);
  let list = $state();
  let choosing = $state(false); // the list of mods is open
  let modAt = $state(0);
  let modList = $state();

  const partFilter = new Filter({
    armed: () => armed() && !choosing,
    remember: true,
    text: untrack(() => query ?? ''),
    onchange: () => {
      query = partFilter.text;
      at = Math.max(0, rows.findIndex((row) => row.value === chosen));
    },
  });

  const modFilter = new Filter({
    armed: () => armed() && choosing,
    remember: true,
    text: untrack(() => modQuery ?? ''),
    onchange: () => {
      modQuery = modFilter.text;
      modAt = Math.max(0, filteredMods.findIndex((one) => one.value === (mod ?? '')));
    },
  });

  // The mods the items come from, by name, each with how many items it adds. First, every mod.
  const mods = $derived.by(() => {
    const counts = new Map();
    for (const item of items) if (item.group) counts.set(item.group, (counts.get(item.group) ?? 0) + 1);
    const named = [...counts].map(([group, count]) => ({ value: group, name: group, count })).sort((a, b) => a.name.toLowerCase().localeCompare(b.name.toLowerCase()));
    return named.length > 1 ? [{ value: '', name: 'Every mod', count: items.length }, ...named] : [];
  });

  const filteredMods = $derived(modFilter.text.trim() ? mods.filter((one) => modFilter.test(one.name)) : mods);

  // Drop a persisted mod selection if that plugin is no longer present in the loaded list.
  $effect(() => {
    if (mod && items.length && !items.some((item) => item.group === mod)) mod = '';
  });

  const ofMod = $derived(mod ? items.filter((row) => row.group === mod) : items);
  const rows = $derived(partFilter.text.trim() ? ofMod.filter((row) => partFilter.test(`${row.name} ${row.sub ?? ''}`)) : ofMod);

  const chosenIndex = $derived(rows.findIndex((row) => row.value === chosen));
  const sliderIndex = $derived(chosenIndex >= 0 ? chosenIndex : Math.min(Math.max(0, at), Math.max(0, rows.length - 1)));

  // The list opens on what is chosen.
  let placed = false;
  $effect(() => {
    if (placed || !items.length) return;
    placed = true;
    at = Math.max(0, rows.findIndex((row) => row.value === chosen));
  });

  // Scrubber drag tracking (mirrors ControlRow / ColorPicker).
  let scrubbing = false;
  let scrubDrop = null;
  function clearScrub() {
    if (scrubDrop) window.removeEventListener('mouseup', scrubDrop);
    scrubDrop = null;
    scrubbing = false;
  }
  onDestroy(clearScrub);

  function startScrub(event) {
    if (event.button !== 0) return;
    clearScrub();
    scrubbing = true;
    scrubDrop = () => {
      clearScrub();
      oncommit?.();
    };
    window.addEventListener('mouseup', scrubDrop);
  }

  function onScrub(nextIndex) {
    if (!rows.length) return;
    const clamped = Math.min(rows.length - 1, Math.max(0, Math.round(nextIndex)));
    at = clamped;
    onpick?.(rows[clamped].value, !scrubbing);
  }

  function stepPick(delta) {
    if (!rows.length) return;
    const base = chosenIndex >= 0 ? chosenIndex : at;
    const next = Math.min(rows.length - 1, Math.max(0, base + delta));
    at = next;
    if (rows[next]) onpick?.(rows[next].value, true);
  }

  function openMods() {
    if (!mods.length) return;
    partFilter.stop();
    choosing = true;
    modAt = Math.max(0, filteredMods.findIndex((one) => one.value === (mod ?? '')));
  }

  function closeMods() {
    modFilter.stop();
    choosing = false;
  }

  function takeMod(value) {
    mod = value;
    closeMods();
    at = Math.max(0, rows.findIndex((row) => row.value === chosen));
  }

  export function act(action, event) {
    if (choosing) {
      if (action === 'back' || action === 'secondary') closeMods();
      else if (action === 'accept') {
        if (filteredMods[modAt]) takeMod(filteredMods[modAt].value);
      } else if (action === 'up' || action === 'down' || action === 'pageUp' || action === 'pageDown') modList?.act(action, event);
      return true;
    }
    if (action === 'secondary' && !event?.repeat) {
      openMods();
      return mods.length > 0;
    }
    if (action === 'left' && rows.length > 1) {
      stepPick(-1);
      return true;
    }
    if (action === 'right' && rows.length > 1) {
      stepPick(1);
      return true;
    }
    if (action === 'accept') {
      if (rows[at]) onpick?.(rows[at].value, true);
      return true;
    }
    if (action === 'up' || action === 'down' || action === 'pageUp' || action === 'pageDown') return list?.act(action, event) ?? false;
    return false;
  }

  // For the hints: whether the list has items of more than one mod, and whether the mods are open.
  export const hasMods = () => mods.length > 0;
  export const choosingMod = () => choosing;
</script>

<div class="picker">
  <div class="tools">
    <div class="find">
      {#if choosing}
        <FilterField filter={modFilter} count={filteredMods.length} total={mods.length} label="Filter mods" inset={38} />
      {:else}
        <FilterField filter={partFilter} count={rows.length} total={ofMod.length} label="Filter {label.toLowerCase()}" inset={38} />
      {/if}
    </div>
    {#if mods.length}
      <button class="mod" class:on={!!mod} class:open={choosing} title="Show the parts of one mod" tabindex="-1" onclick={() => (choosing ? closeMods() : openMods())}>
        <Icon name="filter" size={16} />
        <span class="word">{mod || 'Mod'}</span>
      </button>
    {/if}
  </div>
  {#if !choosing && rows.length > 1}
    <div class="scrub">
      <div class="scrub-head">
        <span class="scrub-name">{rows[chosenIndex]?.name ?? 'Not in filter'}</span>
        <span class="scrub-count">{chosenIndex >= 0 ? `${chosenIndex + 1} of ${rows.length}` : `— of ${rows.length}`}</span>
        <div class="scrub-steps">
          <button class="step" type="button" title="Previous" aria-label="Previous" tabindex="-1" disabled={sliderIndex <= 0} onclick={() => stepPick(-1)}>
            <Icon name="left" size={14} />
          </button>
          <button class="step" type="button" title="Next" aria-label="Next" tabindex="-1" disabled={sliderIndex >= rows.length - 1} onclick={() => stepPick(1)}>
            <Icon name="right" size={14} />
          </button>
        </div>
      </div>
      <!-- svelte-ignore a11y_no_static_element_interactions -->
      <div class="scrub-groove" onmousedowncapture={startScrub}>
        <Slider value={sliderIndex} min={0} max={rows.length - 1} step={1} ticks={Math.min(12, rows.length - 1)} {label} onchange={onScrub} />
      </div>
    </div>
  {/if}
  <div class="rows">
    {#if loading && !items.length}
      <div class="wait"><Spinner label="Asking the game" size={60} /></div>
    {:else if choosing}
      <div class="mods">
        <div class="head">Show the parts of</div>
        <List bind:this={modList} items={filteredMods} bind:selected={modAt} rowHeight={56} label="Mods" key={(one) => one.value} onpick={(one) => takeMod(one.value)}>
          {#snippet row(one, { selected })}
            <Row label={one.name} find={modFilter.text} {selected} value={`${one.count}`} mark={one.value === (mod ?? '') ? 'check' : ''} tone={one.value === (mod ?? '') ? 'ice' : ''} />
          {/snippet}
          {#snippet empty()}
            <Empty title="No mod matches" note="No mod name holds what was typed." />
          {/snippet}
        </List>
      </div>
    {:else}
      <List bind:this={list} items={rows} bind:selected={at} rowHeight={60} {label} key={(row) => row.value} onpick={(row) => onpick?.(row.value, true)}>
        {#snippet row(item, { selected })}
          <Row label={item.name} sub={item.sub ?? ''} find={partFilter.text} {selected} mark={item.value === chosen ? 'check' : ''} tone={item.value === chosen ? 'ice' : ''} />
        {/snippet}
        {#snippet empty()}
          <Empty title="Nothing matches" note={mod ? `No part of ${mod} holds what was typed.` : 'No name holds what was typed.'} />
        {/snippet}
      </List>
    {/if}
  </div>
</div>

<style>
  .picker {
    display: flex;
    flex-direction: column;
    gap: var(--ls-s3);
    height: 100%;
    min-height: 0;
  }

  .tools {
    display: flex;
    align-items: center;
    gap: var(--ls-s2);
  }

  .find {
    flex: 1;
    min-width: 0;
  }

  /* Quick scrubber bar above the list so textures and parts can be swept rapidly or clicked individually. */
  .scrub {
    display: flex;
    flex-direction: column;
    gap: calc(var(--u) * 2);
    padding: calc(var(--u) * 8) calc(var(--u) * 12) calc(var(--u) * 4);
    background: rgba(var(--ls-shadow-rgb), .32);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
  }

  .scrub-head {
    display: flex;
    align-items: center;
    gap: var(--ls-s2);
    min-width: 0;
  }

  .scrub-name {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .scrub-count {
    flex: none;
    font-size: var(--ls-text-caption);
    font-variant-numeric: tabular-nums;
    color: var(--ls-mute);
  }

  .scrub-steps {
    display: flex;
    flex: none;
    gap: calc(var(--u) * 4);
  }

  .step {
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 24);
    height: calc(var(--u) * 24);
    margin: 0;
    padding: 0;
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    background: rgba(var(--ls-shadow-rgb), .35);
    color: var(--ls-mute);
    cursor: pointer;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease;
  }

  .step:hover:not(:disabled) {
    color: var(--ls-ice);
    border-color: rgba(var(--ls-ice-rgb), .5);
  }

  .step:disabled {
    opacity: .35;
    cursor: default;
  }

  .scrub-groove {
    margin: 0 calc(var(--u) * -12);
  }

  .scrub-groove :global(.slider) {
    width: 100%;
  }

  /* The mod the list is narrowed to, or "Mod": a small plate beside the filter, lit when a mod is chosen. */
  .mod {
    flex: 0 1 auto;
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 6);
    max-width: 45%;
    height: calc(var(--u) * 34);
    margin: 0;
    padding: 0 calc(var(--u) * 12);
    font: inherit;
    color: var(--ls-mute);
    background: rgba(var(--ls-shadow-rgb), .35);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    outline: none;
    cursor: pointer;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease, background-color var(--ls-t1) ease;
  }

  .mod:hover,
  .mod.open {
    color: var(--ls-ink);
    border-color: var(--ls-metal);
  }

  .mod.on {
    color: var(--ls-ink);
    border-color: rgba(var(--ls-ice-rgb), .6);
    background: rgba(var(--ls-ice-rgb), .12);
  }

  .word {
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    letter-spacing: var(--ls-track);
    font-size: var(--ls-text-small);
  }

  .rows {
    position: relative;
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
  }

  .mods {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
    animation: ls-fade var(--ls-t2) ease both;
  }

  .head {
    padding: 0 calc(var(--u) * 12) var(--ls-s2);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-faint);
  }

  .wait {
    display: flex;
    align-items: center;
    justify-content: center;
    height: 100%;
  }
</style>
