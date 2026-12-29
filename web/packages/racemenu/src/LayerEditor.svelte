<script>
  // One paint layer: its texture from the area's catalog, its colour and how strong it is, and for an overlay
  // its glow. Three parts, side by side as small tabs; the shoulders move between them while the keys are here.
  //   layer      the layer as the page holds it
  //   catalog    the area's textures, or null while they come
  //   armed      the keys are the editor's
  //   query      bind it: persisted texture filter for this area
  //   ontexture  (index, final)   -1 for none
  //   oncolor    (argb, final)
  //   onglow     (rgb, strength, final)
  //   oncommit   (what): a drag on 'texture', 'color' or 'glow' ended
  import { onDestroy } from 'svelte';
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import Picker from './Picker.svelte';
  import ColorPicker from './ColorPicker.svelte';
  import { parse, argb } from './color.js';

  let { layer, catalog = null, query = $bindable(), armed = () => true, ontexture, oncolor, onglow, oncommit } = $props();

  const glows = $derived(layer.area !== 'warpaint');
  const parts = $derived([
    { id: 'texture', label: 'Texture' },
    { id: 'color', label: 'Color' },
    ...(glows ? [{ id: 'glow', label: 'Glow' }] : []),
  ]);
  let part = $state('texture');

  // A texture the catalog does not hold (most of a race's own war-paint masks) stands first, as the one chosen.
  const kept = $derived(layer.texture < 0 && layer.textureName ? { value: -2, name: layer.textureName, sub: "The game's own: not in this catalog" } : null);
  const items = $derived(
    catalog
      ? [...(kept ? [kept] : []), { value: -1, name: 'None', sub: 'No texture: the layer is off' }, ...catalog.map((one, index) => ({ value: index, name: one.name || one.texture, sub: one.texture }))]
      : [],
  );

  let picker = $state();
  let color = $state();
  let glowColor = $state();
  let strengthGroove = $state();
  let onStrength = $state(false); // the keys are on the glow's strength, under its colour

  const glowArgb = $derived(`#FF${(layer.glow ?? '#000000').replace('#', '').slice(-6)}`);

  // The strength's groove held by the mouse sends as it goes; its release ends the gesture.
  let held = false;
  let holdDrop = null;
  function clearHold() {
    if (holdDrop) window.removeEventListener('mouseup', holdDrop);
    holdDrop = null;
    held = false;
  }
  onDestroy(clearHold);

  function hold(event) {
    if (event.button !== 0) return;
    clearHold();
    held = true;
    holdDrop = () => {
      clearHold();
      oncommit?.('glow');
    };
    window.addEventListener('mouseup', holdDrop);
  }

  function turn(by) {
    const at = parts.findIndex((one) => one.id === part);
    part = parts[(at + by + parts.length) % parts.length].id;
    onStrength = false;
  }

  export function act(action, event) {
    if (action === 'previousTab' || action === 'nextTab') {
      turn(action === 'previousTab' ? -1 : 1);
      return true;
    }
    if (part === 'texture') return picker?.act(action, event) ?? false;
    if (part === 'color') return color?.act(action) ?? false;
    // The glow: its colour's three grooves, then its strength.
    if (onStrength) {
      if (action === 'up') onStrength = false;
      else if (action === 'left' || action === 'right') strengthGroove?.nudge(action === 'left' ? -1 : 1);
      else return false;
      return true;
    }
    if (action === 'down' && glowColor && glowColor.atEnd?.()) {
      onStrength = true;
      return true;
    }
    return glowColor?.act(action) ?? false;
  }

  // The parts' names for the hints.
  export const partName = () => parts.find((one) => one.id === part)?.label ?? '';
</script>

<div class="editor">
  {#if parts.length > 1}
    <div class="parts"><TabBar tabs={parts} bind:selected={part} size="small" onselect={(id) => ((part = id), (onStrength = false))} keys={[]} pad={['LB', 'RB']} /></div>
  {/if}

  <div class="body">
    {#if part === 'texture'}
      {#key layer.area}
        <Picker bind:this={picker} {items} bind:query chosen={kept ? -2 : layer.texture} loading={!catalog} armed={() => armed() && part === 'texture'} label="Textures" onpick={(index, final = true) => index !== -2 && ontexture?.(index, final)} oncommit={() => oncommit?.('texture')} />
      {/key}
    {:else if part === 'color'}
      <ColorPicker bind:this={color} color={layer.color} alpha alphaLabel="Strength" onchange={(next, final) => oncolor?.(next, final)} oncommit={() => oncommit?.('color')} />
    {:else}
      <ColorPicker bind:this={glowColor} color={glowArgb} alpha={false} onchange={(next, final) => onglow?.(`#${next.slice(3)}`, layer.glowStrength ?? 0, final)} oncommit={() => oncommit?.('glow')} />
      <!-- svelte-ignore a11y_no_static_element_interactions -->
      <div class="strength" class:selected={onStrength} onmouseenter={() => (onStrength = true)} onmousedowncapture={hold}>
        <span class="name">Glow strength</span>
        <span class="figure">{(layer.glowStrength ?? 0).toFixed(1)}</span>
        <div class="groove">
          <Slider bind:this={strengthGroove} value={layer.glowStrength ?? 0} min={0} max={25} step={0.5} selected={onStrength} label="Glow strength" onchange={(value) => onglow?.(layer.glow ?? '#000000', value, !held)} />
        </div>
      </div>
    {/if}
  </div>
</div>

<style>
  .editor {
    display: flex;
    flex-direction: column;
    gap: var(--ls-s4);
    height: 100%;
    min-height: 0;
  }

  .body {
    flex: 1;
    min-height: 0;
    display: flex;
    flex-direction: column;
    gap: var(--ls-s3);
  }

  .strength {
    display: grid;
    grid-template-columns: 1fr auto;
    align-items: center;
    padding: calc(var(--u) * 6) calc(var(--u) * 12);
    border-radius: var(--ls-radius);
    transition: background-color var(--ls-t1) ease;
  }

  .strength.selected {
    background: var(--ls-wash-soft);
  }

  .name {
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .figure {
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
    font-variant-numeric: tabular-nums;
  }

  .groove {
    grid-column: 1 / 3;
    margin: 0 calc(var(--u) * -12);
  }

  .strength .groove :global(.slider) {
    width: 100%;
  }
</style>
