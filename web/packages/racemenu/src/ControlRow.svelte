<script>
  // One control of the film's, drawn by its kind (docs/contracts/racemenu.md, "Controls"): its name, what it
  // is now, and its groove. The list draws the light on the chosen row; the row draws the rest.
  //   control    the model's control
  //   value      its value now; color, a tint's own colour
  //   partName   a part control's chosen part, when the list of parts is in
  //   changed    it differs from when the menu opened: a bead of ice at its left, and a way back
  //   tab        the name of the tab it belongs to, shown under All and in search
  //   find       what the filter has typed
  //   selected   the keys or the pad are on it
  //   onvalue    (value, final): the groove or the sex choice moved it
  //   oncommit   a drag along the groove ended
  //   onpick    the part list or the colour should open
  //   onrestore  put it back
  //   subset     a part control narrowed to one mod's parts: their values, in order. The groove then steps through
  //              those alone, and the row names the mod (mod).
  import Marked from '@lodestar/ui/Marked.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import { shownValue } from './state.svelte.js';
  import { parse, css } from './color.js';

  let { control, value, color = '', partName, changed = false, tab = '', find = '', selected = false, subset = null, mod = '', onvalue, oncommit, onpick, onrestore } = $props();

  // Narrowed to one mod's parts: the groove runs over their places in the subset, the nearest to the value now.
  const narrowed = $derived(subset && subset.length > 0);
  const subsetAt = $derived.by(() => {
    if (!narrowed) return 0;
    let best = 0;
    for (let i = 0; i < subset.length; i++) if (Math.abs(subset[i] - value) < Math.abs(subset[best] - value)) best = i;
    return best;
  });

  const shown = $derived(shownValue(control, value, partName));
  const swatch = $derived(color ? css(parse(color)) : '');
  const ticks = $derived(control.kind === 'steps' || control.kind === 'part' || control.kind === 'tint' ? Math.min(12, Math.round(control.max - control.min)) : 0);
  // The middle of a range that runs both ways is marked: a morph at 0 is the face as the race has it.
  const centred = $derived(control.kind === 'slider' && control.min < 0 && control.max > 0);
  const zeroAt = $derived(centred ? ((0 - control.min) / (control.max - control.min)) * 100 : 0);

  // A drag sends as it goes, and its end is the gesture's end. Heard before the groove's own press (capture),
  // so the press that starts a drag is part of it.
  let dragging = false;
  function grab(event) {
    if (event.button !== 0) return;
    dragging = true;
    const drop = () => {
      window.removeEventListener('mouseup', drop);
      dragging = false;
      oncommit?.();
    };
    window.addEventListener('mouseup', drop);
  }
</script>

<div class="control" class:selected class:changed class:part={control.kind === 'part'}>
  <span class="bead" title={changed ? 'Changed' : ''}></span>
  <div class="line">
    <span class="label"><Marked text={control.label || 'Unnamed'} {find} /></span>
    {#if narrowed && mod}<span class="tab mod">{mod}</span>{:else if tab}<span class="tab">{tab}</span>{/if}
    {#if changed}
      <button class="back" title="As it was" tabindex="-1" onclick={(event) => { event.stopPropagation(); onrestore?.(); }}><Icon name="left" size={16} /></button>
    {/if}
    <span class="value" class:name={control.kind === 'part'}>{shown}</span>
    {#if control.kind === 'tint'}
      <button class="swatch" tabindex="-1" title="Color" onclick={(event) => { event.stopPropagation(); onpick?.(); }}>
        <span class="chip" style:background={swatch}></span>
      </button>
    {:else if control.kind === 'part'}
      <button class="list" tabindex="-1" title="Choose from the list" onclick={(event) => { event.stopPropagation(); onpick?.(); }}><Icon name="sort" size={18} /></button>
    {/if}
  </div>

  {#if control.kind === 'sex'}
    <div class="sexes" role="radiogroup" aria-label={control.label}>
      {#each ['Male', 'Female'] as word, at}
        <button class="sex" class:on={(value >= 0.5 ? 1 : 0) === at} role="radio" aria-checked={(value >= 0.5 ? 1 : 0) === at} tabindex="-1" onclick={() => onvalue?.(at, true)}>{word}</button>
      {/each}
    </div>
  {:else}
    <!-- svelte-ignore a11y_no_static_element_interactions -->
    <div class="groove" onmousedowncapture={grab}>
      {#if centred}<span class="zero" style:left="{zeroAt}%"></span>{/if}
      <!-- One groove whose range follows the mod filter. The keys and the pad step the value in the page (App). -->
      <Slider
        value={narrowed ? subsetAt : value}
        min={narrowed ? 0 : control.min}
        max={narrowed ? subset.length - 1 : control.max}
        step={narrowed ? 1 : control.step || 0.01}
        ticks={narrowed ? Math.min(12, subset.length - 1) : ticks}
        {selected}
        label={control.label}
        onchange={(next) => onvalue?.(narrowed ? subset[next] : next, !dragging)}
      />
    </div>
  {/if}
</div>

<style>
  .control {
    position: relative;
    width: 100%;
    display: flex;
    flex-direction: column;
    justify-content: center;
    height: 100%;
    padding: 0 calc(var(--u) * 22) 0 calc(var(--u) * 34);
    box-sizing: border-box;
  }

  /* What changed has a bead of ice at its left edge. */
  .bead {
    position: absolute;
    top: 50%;
    left: calc(var(--u) * 13);
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin-top: calc(var(--u) * -14);
    transform: rotate(45deg) scale(0);
    background: var(--ls-ice);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-ice-rgb), .9);
    transition: transform var(--ls-t2) var(--ls-ease-spring);
  }

  .changed .bead {
    transform: rotate(45deg) scale(1);
  }

  .line {
    display: flex;
    align-items: center;
    gap: var(--ls-s2);
    min-width: 0;
    height: calc(var(--u) * 32);
  }

  .label {
    flex: 0 1 auto;
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
    transition: color var(--ls-t1) ease;
  }

  .selected .label {
    color: var(--ls-ink);
  }

  .tab {
    flex: 0 0 auto;
    max-width: calc(var(--u) * 150);
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    padding: 0 calc(var(--u) * 7);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    line-height: calc(var(--u) * 20);
    color: var(--ls-faint);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
  }

  .tab.mod {
    max-width: calc(var(--u) * 210);
    color: var(--ls-ice);
    border-color: rgba(var(--ls-ice-rgb), .4);
    text-transform: none;
    letter-spacing: var(--ls-track);
  }

  .value {
    flex: 0 0 auto;
    margin-left: auto;
    font-size: var(--ls-text-small);
    font-variant-numeric: tabular-nums;
    color: var(--ls-mute);
  }

  .value.name {
    flex: 0 1 auto;
    max-width: 55%;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .selected .value,
  .changed .value {
    color: var(--ls-ice);
  }

  .back,
  .list,
  .swatch {
    flex: 0 0 auto;
    display: flex;
    align-items: center;
    justify-content: center;
    margin: 0;
    padding: 0;
    border: 0;
    background: none;
    color: var(--ls-mute);
    cursor: pointer;
  }

  .back {
    width: calc(var(--u) * 26);
    height: calc(var(--u) * 26);
    border-radius: 50%;
    opacity: 0;
    transition: opacity var(--ls-t1) ease, color var(--ls-t1) ease;
  }

  .control:hover .back,
  .selected .back {
    opacity: 1;
  }

  .back:hover,
  .list:hover {
    color: var(--ls-ice);
  }

  .list {
    width: calc(var(--u) * 28);
    height: calc(var(--u) * 28);
  }

  /* A tint's own colour, set in a ring of metal, on a checker so its strength reads. */
  .swatch {
    width: calc(var(--u) * 30);
    height: calc(var(--u) * 30);
    border-radius: 50%;
    border: 1px solid var(--ls-metal);
    background:
      conic-gradient(#3a3d42 25%, #22252a 0 50%, #3a3d42 0 75%, #22252a 0) 0 0 / calc(var(--u) * 10) calc(var(--u) * 10);
    box-shadow: 0 0 0 calc(var(--u) * 2) rgba(var(--ls-shadow-rgb), .6);
    overflow: hidden;
    transition: box-shadow var(--ls-t1) ease;
  }

  .swatch:hover,
  .selected .swatch {
    box-shadow: 0 0 0 calc(var(--u) * 2) rgba(var(--ls-shadow-rgb), .6), 0 0 calc(var(--u) * 12) rgba(var(--ls-ice-rgb), .55);
  }

  .chip {
    width: 100%;
    height: 100%;
  }

  .groove {
    position: relative;
    margin: calc(var(--u) * 2) calc(var(--u) * -12) 0;
  }

  .control .groove :global(.slider) {
    width: 100%;
  }

  /* Where a two-way range is the race's own face. */
  .zero {
    position: absolute;
    top: calc(var(--u) * 6);
    bottom: calc(var(--u) * 6);
    width: 1px;
    margin-left: calc(var(--u) * 12 - .5px);
    background: rgba(255, 255, 255, .3);
    pointer-events: none;
  }

  .sexes {
    display: flex;
    gap: var(--ls-s2);
    margin-top: calc(var(--u) * 4);
  }

  .sex {
    flex: 1;
    height: calc(var(--u) * 32);
    margin: 0;
    padding: 0;
    font: inherit;
    font-size: var(--ls-text-small);
    letter-spacing: var(--ls-track);
    color: var(--ls-mute);
    background: rgba(var(--ls-shadow-rgb), .35);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
    cursor: pointer;
    transition: color var(--ls-t1) ease, border-color var(--ls-t1) ease, background-color var(--ls-t1) ease;
  }

  .sex:hover {
    color: var(--ls-ink);
  }

  .sex.on {
    color: var(--ls-ink);
    border-color: rgba(var(--ls-ice-rgb), .7);
    background: rgba(var(--ls-ice-rgb), .14);
  }
</style>
