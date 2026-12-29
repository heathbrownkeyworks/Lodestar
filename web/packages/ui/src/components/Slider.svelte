<script>
  // A value along a groove, lit as far as a stone cut like the lodestar's mark. The mouse clicks or drags along it; the keys and the pad are the page's, which
  // calls slider.nudge(-1) or nudge(1) for a step either way.
  //   value            bind it
  //   min, max, step   its range, and the least it moves by
  //   ticks            how many parts to mark the line into, or 0 for none
  //   selected         the keys or the pad are on it
  //   onchange         (value): it changed
  import { onMount } from 'svelte';

  let { value = $bindable(0), min = 0, max = 100, step = 1, ticks = 0, selected = false, disabled = false, onchange, label = '' } = $props();

  let track;
  let dragging = $state(false);
  let activeDrop = null;
  const part = $derived(max > min ? Math.min(1, Math.max(0, (value - min) / (max - min))) : 0);

  onMount(() => () => activeDrop?.());

  function set(next) {
    const s = Number.isFinite(step) && step > 0 ? step : 1;
    const stepped = Math.round((Math.min(max, Math.max(min, next)) - min) / s) * s + min;
    const clean = +Math.min(max, stepped).toFixed(6);
    if (clean === value) return;
    value = clean;
    onchange?.(clean);
  }

  export function nudge(by) {
    const s = Number.isFinite(step) && step > 0 ? step : 1;
    if (!disabled) set(value + by * s);
  }

  function follow(event) {
    if (!track) return;
    const box = track.getBoundingClientRect();
    if (box.width <= 0) return;
    set(min + ((event.clientX - box.left) / box.width) * (max - min));
  }

  function grab(event) {
    if (disabled || event.button !== 0) return;
    event.preventDefault();
    event.stopPropagation();
    activeDrop?.();
    follow(event);
    dragging = true;
    const drop = () => {
      dragging = false;
      activeDrop = null;
      window.removeEventListener('mousemove', follow);
      window.removeEventListener('mouseup', drop);
      window.removeEventListener('blur', drop);
    };
    activeDrop = drop;
    window.addEventListener('mousemove', follow);
    window.addEventListener('mouseup', drop);
    window.addEventListener('blur', drop);
  }
</script>

<div
  class="slider"
  class:selected
  class:disabled
  class:dragging
  role="slider"
  tabindex="-1"
  aria-label={label}
  aria-valuemin={min}
  aria-valuemax={max}
  aria-valuenow={value}
  aria-disabled={disabled}
  onmousedown={grab}
>
  <div class="track" data-part="track" bind:this={track}>
    <div class="fill" data-part="fill" style:width="{part * 100}%"></div>
    {#each { length: ticks > 1 ? ticks - 1 : 0 } as _, at}
      <span class="tick" data-part="tick" style:left="{((at + 1) / ticks) * 100}%"></span>
    {/each}
    <div class="thumb" data-part="thumb" style:left="{part * 100}%"></div>
  </div>
</div>

<style>
  .slider {
    display: flex;
    align-items: center;
    width: calc(var(--u) * 300);
    height: calc(var(--u) * 30);
    padding: 0 calc(var(--u) * 12);
    box-sizing: border-box;
    outline: none;
    cursor: pointer;
  }

  /* The groove: dark, with a line of shadow over it and a line of gold under it. */
  .track {
    position: relative;
    width: 100%;
    height: calc(var(--u) * 6);
    border-radius: calc(var(--u) * 3);
    background: rgba(var(--ls-shadow-rgb), .6);
    box-shadow: 0 1px 0 rgba(var(--ls-gold-rgb), .38), 0 -1px 0 rgba(var(--ls-shadow-rgb), .7);
  }

  .fill {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    border-radius: calc(var(--u) * 3);
    background: linear-gradient(90deg, rgba(var(--ls-stone-turquoise-rgb), .55), rgb(var(--ls-stone-turquoise-rgb)) 70%, #dffaf6);
    box-shadow: 0 0 calc(var(--u) * 12) calc(var(--u) * -1) rgba(var(--ls-stone-turquoise-rgb), .85);
  }

  .tick {
    position: absolute;
    top: calc(var(--u) * 11);
    width: 1px;
    height: calc(var(--u) * 5);
    background: rgba(var(--ls-gold-rgb), .5);
  }

  /* The thumb: a turquoise stone in a gold rim, standing on its point. */
  .thumb {
    position: absolute;
    top: 50%;
    width: calc(var(--u) * 16);
    height: calc(var(--u) * 16);
    margin: calc(var(--u) * -8) 0 0 calc(var(--u) * -8);
    border: calc(var(--u) * 2) solid transparent;
    border-radius: calc(var(--u) * 2);
    box-sizing: border-box;
    background:
      radial-gradient(circle at 24% 24%, rgba(255, 255, 255, .95), rgba(255, 255, 255, 0) 38%) padding-box,
      linear-gradient(135deg, #c9fbf4, rgb(var(--ls-stone-turquoise-rgb)) 45%, rgb(8, 92, 94)) padding-box,
      linear-gradient(135deg, #f2f6fb, #a4b0bf 45%, #4a5563) border-box;
    box-shadow: 0 1px 4px rgba(var(--ls-shadow-rgb), .8), 0 0 calc(var(--u) * 10) calc(var(--u) * -1) rgba(var(--ls-stone-turquoise-rgb), .8);
    transform: rotate(45deg);
    transition: transform var(--ls-t2) var(--ls-ease-spring), box-shadow var(--ls-t2) ease;
  }

  .slider:hover .thumb {
    transform: rotate(45deg) scale(1.15);
  }

  .selected .thumb,
  .dragging .thumb {
    transform: rotate(45deg) scale(1.15);
    box-shadow: var(--ls-ring);
  }

  .dragging .thumb {
    transform: rotate(45deg) scale(.96);
  }

  .disabled {
    opacity: .45;
    cursor: default;
  }

  .disabled .thumb {
    transform: rotate(45deg);
  }
</style>
