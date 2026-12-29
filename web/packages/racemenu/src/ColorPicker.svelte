<script>
  // A colour of the player's own: a field of saturation and brightness under a band of hues for the mouse,
  // and the same four as grooves for the keys and the pad. The film keeps colours as '#AARRGGBB'.
  //   color      the colour now
  //   alpha      show how strong it is (a tint's or a layer's alpha); without it the alpha is kept as it is
  //   alphaLabel what the strength is called
  //   onchange   (argb, final)
  //   oncommit   a drag ended
  import { onDestroy, untrack } from 'svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import { parse, parseHexInput, argb, css, rgbHex, toHsv, fromHsv, hueCss } from './color.js';
  import { copyColorHex, requestColorPaste } from './clipboard.svelte.js';

  let { color = '#FF808080', alpha = true, alphaLabel = 'Strength', onchange, oncommit } = $props();

  // Kept as hue, saturation and brightness while the picker is open, so a grey keeps the hue it was given.
  let hsv = $state(toHsv(parse(untrack(() => color))));
  let last = untrack(() => color);
  $effect(() => {
    if (color !== last) {
      last = color;
      const next = toHsv(parse(color));
      // A grey or black from outside keeps the hue the player was on.
      hsv = { ...next, h: next.s === 0 || next.v === 0 ? hsv.h : next.h };
    }
  });

  const rgba = $derived(fromHsv(hsv));
  const rows = $derived([
    { id: 'h', label: 'Hue', value: Math.round(hsv.h * 360), max: 360 },
    { id: 's', label: 'Saturation', value: Math.round(hsv.s * 100), max: 100 },
    { id: 'v', label: 'Brightness', value: Math.round(hsv.v * 100), max: 100 },
    ...(alpha ? [{ id: 'a', label: alphaLabel, value: Math.round(hsv.a * 100), max: 100 }] : []),
  ]);

  let at = $state(0);
  let grooves = [];

  function put(next, final) {
    hsv = next;
    last = argb(fromHsv(next));
    onchange?.(last, final);
  }

  function setRow(id, value, final) {
    const scale = id === 'h' ? 360 : 100;
    put({ ...hsv, [id]: Math.min(1, Math.max(0, value / scale)) }, final);
  }

  // The keys and the pad: true when the picker took the action.
  export function act(action) {
    if (action === 'up') at = (at + rows.length - 1) % rows.length;
    else if (action === 'down') at = (at + 1) % rows.length;
    else if (action === 'left' || action === 'right') grooves[at]?.nudge(action === 'left' ? -1 : 1);
    else return false;
    return true;
  }

  // The keys are on the last groove: a page with more under the picker moves on to it.
  export const atEnd = () => at === rows.length - 1;

  // The field and the band follow the mouse while it is held.
  let dragMove = null;
  let dragDrop = null;
  let holdDrop = null;
  function clearListeners() {
    if (dragMove) window.removeEventListener('mousemove', dragMove);
    if (dragDrop) window.removeEventListener('mouseup', dragDrop);
    if (holdDrop) window.removeEventListener('mouseup', holdDrop);
    dragMove = null;
    dragDrop = null;
    holdDrop = null;
    held = false;
  }
  onDestroy(clearListeners);

  function drag(event, read) {
    if (event.button !== 0) return;
    event.preventDefault();
    event.stopPropagation();
    const box = event.currentTarget.getBoundingClientRect();
    if (box.width <= 0 || box.height <= 0) return;
    clearListeners();
    const follow = (move, final = false) => put(read((move.clientX - box.left) / box.width, (move.clientY - box.top) / box.height), final);
    follow(event);
    dragMove = (next) => follow(next);
    dragDrop = (end) => {
      clearListeners();
      follow(end, true);
      oncommit?.();
    };
    window.addEventListener('mousemove', dragMove);
    window.addEventListener('mouseup', dragDrop);
  }

  // A groove held by the mouse sends as it goes; its release ends the gesture. The keys' steps are each one.
  let held = false;
  function hold(event) {
    if (event.button !== 0) return;
    if (holdDrop) window.removeEventListener('mouseup', holdDrop);
    held = true;
    holdDrop = () => {
      if (holdDrop) window.removeEventListener('mouseup', holdDrop);
      holdDrop = null;
      held = false;
      oncommit?.();
    };
    window.addEventListener('mouseup', holdDrop);
  }

  const clamp = (n) => Math.min(1, Math.max(0, n));
  const field = (x, y) => ({ ...hsv, s: clamp(x), v: clamp(1 - y) });
  const band = (x) => ({ ...hsv, h: clamp(x) * 0.9999 });

  const displayHex = $derived(alpha ? argb(rgba) : rgbHex(rgba));
  let hexDraft = $state('');
  let hexFocused = $state(false);
  let hexInvalid = $state(false);
  let copied = $state(false);
  let copiedTimer = 0;

  $effect(() => {
    const shown = displayHex;
    if (!hexFocused) {
      hexDraft = shown;
      hexInvalid = false;
    }
  });

  function applyHex(raw, fromPaste = false) {
    const parsed = parseHexInput(raw, hsv.a);
    if (!parsed) {
      hexInvalid = true;
      if (!fromPaste) return false;
      return false;
    }
    hexInvalid = false;
    const nextHsv = toHsv(parsed);
    const keepHue = nextHsv.s === 0 || nextHsv.v === 0 ? hsv.h : nextHsv.h;
    const next = { ...nextHsv, h: keepHue, a: alpha ? nextHsv.a : hsv.a };
    put(next, true);
    hexDraft = alpha ? argb(fromHsv(next)) : rgbHex(fromHsv(next));
    oncommit?.();
    return true;
  }

  function doCopy() {
    copyColorHex(displayHex);
    copied = true;
    clearTimeout(copiedTimer);
    copiedTimer = setTimeout(() => (copied = false), 1200);
  }

  function doPaste() {
    requestColorPaste((text) => {
      if (text) applyHex(text, true);
    });
  }

  function onHexKeyDown(event) {
    event.stopPropagation();
    if (event.key === 'Enter') {
      event.preventDefault();
      if (applyHex(hexDraft)) event.currentTarget.blur();
    } else if (event.key === 'Escape') {
      event.preventDefault();
      hexDraft = displayHex;
      hexInvalid = false;
      event.currentTarget.blur();
    }
  }

  function onPickerKeyDown(event) {
    if (!(event.ctrlKey || event.metaKey)) return;
    if (event.target?.tagName === 'INPUT') return;
    const key = event.key?.toLowerCase();
    if (key === 'c') {
      event.preventDefault();
      event.stopPropagation();
      doCopy();
    } else if (key === 'v') {
      event.preventDefault();
      event.stopPropagation();
      doPaste();
    }
  }

  onDestroy(() => clearTimeout(copiedTimer));
</script>

<!-- svelte-ignore a11y_no_static_element_interactions -->
<div class="picker" onkeydown={onPickerKeyDown}>
  <div class="top">
    <!-- svelte-ignore a11y_no_static_element_interactions -->
    <div class="field" style:background-color={hueCss(hsv.h)} onmousedown={(event) => drag(event, field)}>
      <span class="white"></span>
      <span class="black"></span>
      <span class="pin" style:left="{hsv.s * 100}%" style:top="{(1 - hsv.v) * 100}%" style:background={css({ ...rgba, a: 1 })}></span>
    </div>
    <div class="side">
      <div class="sample">
        <span class="was" style:background={css(parse(color))}></span>
        <span class="now" style:background={css(rgba)}></span>
      </div>
      <div class="hex">{rgbHex(rgba)}</div>
      {#if alpha}<div class="strength">{Math.round(hsv.a * 100)}%</div>{/if}
    </div>
  </div>

  <!-- svelte-ignore a11y_no_static_element_interactions -->
  <div class="band" onmousedown={(event) => drag(event, band)}>
    <span class="pin" style:left="{hsv.h * 100}%" style:background={hueCss(hsv.h)}></span>
  </div>

  <div class="rows">
    {#each rows as row, i (row.id)}
      <!-- svelte-ignore a11y_no_static_element_interactions -->
      <div class="row" class:selected={at === i} onmouseenter={() => (at = i)} onmousedowncapture={hold}>
        <span class="name">{row.label}</span>
        <span class="figure">{row.value}{row.id === 'h' ? '°' : '%'}</span>
        <div class="groove">
          <Slider bind:this={grooves[i]} value={row.value} min={0} max={row.max} step={1} selected={at === i} label={row.label} onchange={(value) => setRow(row.id, value, !held)} />
        </div>
      </div>
    {/each}
  </div>

  <div class="hexbar">
    <span class="hex-label">HEX</span>
    <span class="hex-swatch" style:background={css(rgba)}></span>
    <input
      type="text"
      class="hex-input"
      class:invalid={hexInvalid}
      aria-label="Hex color"
      value={hexDraft}
      spellcheck="false"
      autocomplete="off"
      onfocus={(e) => {
        hexFocused = true;
        hexInvalid = false;
        e.currentTarget.select();
      }}
      oninput={(e) => {
        hexDraft = e.currentTarget.value;
        hexInvalid = false;
      }}
      onblur={() => {
        hexFocused = false;
        if (hexDraft.trim() && hexDraft.trim().toUpperCase() !== displayHex.toUpperCase()) {
          if (!applyHex(hexDraft)) hexDraft = displayHex;
        } else {
          hexDraft = displayHex;
        }
      }}
      onkeydown={onHexKeyDown}
    />
    <button type="button" class="hex-btn" class:copied tabindex="-1" onclick={doCopy}>{copied ? 'Copied' : 'Copy'}</button>
    <button type="button" class="hex-btn" tabindex="-1" onclick={doPaste}>Paste</button>
  </div>
</div>

<style>
  .picker {
    display: flex;
    flex-direction: column;
    gap: var(--ls-s4);
  }

  .top {
    display: flex;
    gap: var(--ls-s4);
  }

  /* Saturation across, brightness down: two washes over the hue. */
  .field {
    position: relative;
    flex: 1;
    height: calc(var(--u) * 196);
    border: 1px solid var(--ls-metal);
    border-radius: var(--ls-radius);
    cursor: crosshair;
  }

  .white,
  .black {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  .white {
    background: linear-gradient(90deg, #ffffff, rgba(255, 255, 255, 0));
  }

  .black {
    background: linear-gradient(0deg, #000000, rgba(0, 0, 0, 0));
  }

  .pin {
    position: absolute;
    width: calc(var(--u) * 18);
    height: calc(var(--u) * 18);
    margin: calc(var(--u) * -9) 0 0 calc(var(--u) * -9);
    border: 2px solid #ffffff;
    border-radius: 50%;
    box-sizing: border-box;
    box-shadow: 0 0 0 1px rgba(0, 0, 0, .8), 0 calc(var(--u) * 2) calc(var(--u) * 8) rgba(0, 0, 0, .7);
    pointer-events: none;
  }

  .side {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: var(--ls-s2);
    width: calc(var(--u) * 86);
  }

  /* What it was, over what it is now, on a checker so the strength reads. */
  .sample {
    display: flex;
    flex-direction: column;
    width: 100%;
    height: calc(var(--u) * 120);
    border: 1px solid var(--ls-metal);
    border-radius: var(--ls-radius);
    overflow: hidden;
    background: conic-gradient(#3a3d42 25%, #22252a 0 50%, #3a3d42 0 75%, #22252a 0) 0 0 / calc(var(--u) * 14) calc(var(--u) * 14);
  }

  .was,
  .now {
    flex: 1;
  }

  .hex {
    font-size: var(--ls-text-small);
    letter-spacing: .06em;
    color: var(--ls-ink-2);
    font-variant-numeric: tabular-nums;
  }

  .strength {
    font-size: var(--ls-text-caption);
    color: var(--ls-mute);
  }

  .band {
    position: relative;
    height: calc(var(--u) * 22);
    border: 1px solid var(--ls-metal);
    border-radius: var(--ls-radius);
    background: linear-gradient(90deg, #ff0000, #ffff00 16.66%, #00ff00 33.33%, #00ffff 50%, #0000ff 66.66%, #ff00ff 83.33%, #ff0000);
    cursor: pointer;
  }

  .band .pin {
    top: 50%;
  }

  .rows {
    display: flex;
    flex-direction: column;
  }

  .row {
    display: grid;
    grid-template-columns: 1fr auto;
    align-items: center;
    padding: calc(var(--u) * 6) calc(var(--u) * 12);
    border-radius: var(--ls-radius);
    transition: background-color var(--ls-t1) ease;
  }

  .row.selected {
    background: var(--ls-wash-soft);
  }

  .name {
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .selected .name {
    color: var(--ls-ink);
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

  .row .groove :global(.slider) {
    width: 100%;
  }

  .hexbar {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 8);
    padding: calc(var(--u) * 8) calc(var(--u) * 10);
    border: 1px solid rgba(var(--ls-gold-rgb), .26);
    border-radius: var(--ls-radius);
    background: rgba(0, 0, 0, .28);
  }

  .hex-label {
    flex: none;
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    color: var(--ls-mute);
  }

  .hex-swatch {
    flex: none;
    width: calc(var(--u) * 22);
    height: calc(var(--u) * 22);
    border: 1px solid var(--ls-metal);
    border-radius: calc(var(--u) * 3);
    background: conic-gradient(#3a3d42 25%, #22252a 0 50%, #3a3d42 0 75%, #22252a 0) 0 0 / calc(var(--u) * 10) calc(var(--u) * 10);
  }

  .hex-input {
    flex: 1;
    min-width: 0;
    height: calc(var(--u) * 28);
    padding: 0 calc(var(--u) * 8);
    border: 1px solid rgba(255, 255, 255, .14);
    border-radius: calc(var(--u) * 3);
    background: rgba(8, 10, 14, .78);
    color: var(--ls-ink);
    font-family: var(--ls-font-mono);
    font-size: var(--ls-text-small);
    letter-spacing: .04em;
    outline: none;
  }

  .hex-input:focus {
    border-color: rgba(var(--ls-ice-rgb), .65);
  }

  .hex-input.invalid {
    border-color: var(--ls-loss);
  }

  .hex-btn {
    flex: none;
    height: calc(var(--u) * 28);
    padding: 0 calc(var(--u) * 10);
    border: 1px solid rgba(var(--ls-gold-rgb), .35);
    border-radius: calc(var(--u) * 3);
    background: rgba(255, 255, 255, .06);
    color: var(--ls-ink-2);
    font-family: var(--ls-font);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: .04em;
    cursor: pointer;
    transition: background-color var(--ls-t1) ease, color var(--ls-t1) ease, border-color var(--ls-t1) ease;
  }

  .hex-btn:hover {
    background: rgba(var(--ls-ice-rgb), .14);
    border-color: rgba(var(--ls-ice-rgb), .45);
    color: var(--ls-ink);
  }

  .hex-btn.copied {
    border-color: rgba(var(--ls-stone-emerald-rgb), .6);
    color: var(--ls-gain);
  }
</style>
