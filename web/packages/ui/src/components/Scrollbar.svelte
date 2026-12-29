<script>
  // The bar beside a list or a long text that the page scrolls itself: the host draws none.
  //   top, size   where the window is, and how much of the whole it shows, as parts of 1
  //   onseek      (top): the mouse dragged the thumb, or clicked the track
  import { onMount } from 'svelte';

  let { top = 0, size = 1, onseek } = $props();

  const least = 0.07; // the thumb never gets too short to take hold of
  let track;
  let dragging = $state(false);
  let activeDrop = null;

  onMount(() => () => activeDrop?.());

  const length = $derived(Math.min(1, Math.max(least, size)));
  const travel = $derived(1 - length);
  const at = $derived(size >= 1 ? 0 : Math.min(1, Math.max(0, top / (1 - size))) * travel);

  // The thumb's top, as a part of the track, to the window's top as a part of the whole.
  function seek(thumbAt) {
    const part = travel > 0 ? Math.min(1, Math.max(0, thumbAt / travel)) : 0;
    onseek?.(part * (1 - size));
  }

  function grab(event) {
    if (event.button !== 0) return;
    event.preventDefault();
    event.stopPropagation();
    if (!track) return;
    const height = track.getBoundingClientRect().height;
    if (height <= 0) return;
    activeDrop?.();
    const start = event.clientY;
    const from = at;
    dragging = true;
    const move = (moved) => seek(from + (moved.clientY - start) / height);
    const drop = () => {
      dragging = false;
      activeDrop = null;
      window.removeEventListener('mousemove', move);
      window.removeEventListener('mouseup', drop);
      window.removeEventListener('blur', drop);
    };
    activeDrop = drop;
    window.addEventListener('mousemove', move);
    window.addEventListener('mouseup', drop);
    window.addEventListener('blur', drop);
  }

  // A click on the track brings the middle of the thumb there.
  function jump(event) {
    if (event.button !== 0 || !track) return;
    const box = track.getBoundingClientRect();
    if (box.height <= 0) return;
    seek((event.clientY - box.top) / box.height - length / 2);
  }
</script>

<div class="bar" class:dragging bind:this={track} onmousedown={jump} role="presentation">
  <div class="thumb" style:height="{length * 100}%" style:top="{at * 100}%" onmousedown={grab} role="presentation"></div>
</div>

<style>
  /* The track: a faint line of gold. */
  .bar {
    position: relative;
    flex: none;
    width: calc(var(--u) * 14);
    margin: calc(var(--u) * 6) 0;
    background: linear-gradient(180deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .3) 8%, rgba(var(--ls-gold-rgb), .3) 92%, rgba(var(--ls-gold-rgb), 0)) center top / 1px 100% no-repeat;
    cursor: pointer;
  }

  .thumb {
    position: absolute;
    left: 0;
    right: 0;
  }

  /* The thumb is the whole width for the mouse, and draws a bar of gold 4 units wide in its middle. */
  .thumb::after {
    content: '';
    position: absolute;
    top: 0;
    bottom: 0;
    left: 50%;
    width: calc(var(--u) * 4);
    margin-left: calc(var(--u) * -2);
    border-radius: calc(var(--u) * 2);
    background: linear-gradient(90deg, #f2f6fb, #a4b0bf 55%, #4a5563);
    box-shadow: 0 0 calc(var(--u) * 8) calc(var(--u) * -1) rgba(var(--ls-shadow-rgb), .9);
    opacity: .8;
    transition: opacity var(--ls-t2) ease;
  }

  /* The lodestar's mark at the middle of the thumb. */
  .thumb::before {
    content: '';
    position: absolute;
    top: 50%;
    left: 50%;
    z-index: 1;
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    margin: calc(var(--u) * -4) 0 0 calc(var(--u) * -4);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 8) rgb(var(--ls-stone-turquoise-rgb)), 0 0 calc(var(--u) * 3) rgba(255, 255, 255, .8);
    transform: rotate(45deg);
  }

  .bar:hover .thumb::after,
  .dragging .thumb::after {
    opacity: 1;
  }
</style>
