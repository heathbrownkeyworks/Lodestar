<script>
  // A bare dual-polarity hairline bar for the player's HUD frame (Frost Aperture and Chalkline):
  // dark well, crisp outer contrast rim, top specular sheen, delayed damage trail, and optional
  // quarter-ticks and low-health edge pulse. Moves strictly by transform and opacity for Ultralight 2.0.
  import { untrack } from 'svelte';

  let {
    value = 0,
    max = 100,
    tone = 'health',
    thick = 6,
    minPx = 3,
    ticks = false,
    midTick = false,
    lowPip = false,
    label = '',
    color = '',
    trailColor = '',
    bgColor = '',
    flashColor = '',
    flash = 0,
    flashLong = false,
  } = $props();

  const part = $derived(max > 0 ? Math.min(1, Math.max(0, value / max)) : 0);
  const low = $derived(lowPip && part > 0 && part <= 0.25);

  // Baseline flash count at mount so remounting after a menu does not replay an older flash.
  let baseFlash = $state(untrack(() => flash));
  $effect(() => {
    if (flash < baseFlash) baseFlash = flash;
  });
  const flashed = $derived(flash > baseFlash);

  // Delayed damage trail: holds briefly on loss before catching up; snaps immediately on gain.
  let trail = $state(untrack(() => part));
  let rising = $state(false);
  $effect(() => {
    const now = part;
    rising = now > untrack(() => trail);
    trail = now;
  });
</script>

<div
  class="hairline {tone}"
  style:height="calc(var(--u) * {thick})"
  style:min-height="{minPx}px"
  style:--fill={color || undefined}
  style:--trail={trailColor || undefined}
  style:background={bgColor || undefined}
  role="meter"
  aria-label={label || undefined}
  aria-valuemin="0"
  aria-valuemax={max}
  aria-valuenow={value}
>
  <div class="sheen" aria-hidden="true"></div>
  <div class="trail" class:rising style:transform="scaleX({trail})"></div>
  <div class="fill" style:transform="scaleX({part})"></div>
  {#if flashed}
    {#key flash}
      <div class="flash-pulse" class:long={flashLong} style:background={flashColor || '#ffffff'} aria-hidden="true"></div>
    {/key}
  {/if}
  {#if low}
    <div class="edge-pip" style:left="{part * 100}%" aria-hidden="true"></div>
  {/if}
  {#if ticks}
    <div class="tick q1" aria-hidden="true"></div>
    <div class="tick q2" aria-hidden="true"></div>
    <div class="tick q3" aria-hidden="true"></div>
  {:else if midTick}
    <div class="tick q2" aria-hidden="true"></div>
  {/if}
</div>

<style>
  .hairline {
    --fill: #cf4a42;
    --trail: rgba(237, 240, 244, .72);
    position: relative;
    width: 100%;
    background: rgba(8, 10, 14, .75);
    box-shadow: 0 0 0 1px rgba(4, 5, 8, .94), 0 calc(var(--u) * 2) calc(var(--u) * 5) rgba(0, 0, 0, .82);
  }

  .magicka {
    --fill: #5b9be8;
    --trail: rgba(220, 235, 255, .72);
  }

  .stamina {
    --fill: #62b56e;
    --trail: rgba(195, 232, 200, .72);
  }

  .special {
    --fill: #e6a23c;
    --trail: rgba(255, 224, 160, .75);
  }

  .flash-pulse {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    pointer-events: none;
    opacity: 0;
    animation: hairline-flash .38s ease-out;
  }

  .flash-pulse.long {
    animation-duration: .85s;
  }

  @keyframes hairline-flash {
    from {
      opacity: .85;
    }
    to {
      opacity: 0;
    }
  }

  .sheen {
    position: absolute;
    top: 0;
    right: 0;
    left: 0;
    height: 1px;
    background: rgba(255, 255, 255, .26);
    pointer-events: none;
  }

  .trail,
  .fill {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transform-origin: left center;
  }

  .trail {
    background: var(--trail);
    transition: transform .5s var(--ls-ease) .4s;
  }

  .trail.rising {
    transition: none;
  }

  .fill {
    background: var(--fill);
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  .tick {
    position: absolute;
    top: 0;
    bottom: 0;
    width: 1px;
    background: rgba(255, 255, 255, .3);
    pointer-events: none;
  }

  .tick.q1 {
    left: 25%;
  }

  .tick.q2 {
    left: 50%;
    background: rgba(255, 255, 255, .38);
  }

  .tick.q3 {
    left: 75%;
  }

  .edge-pip {
    position: absolute;
    top: -1px;
    bottom: -1px;
    width: 2px;
    margin-left: -2px;
    background: #ff7b73;
    pointer-events: none;
  }
</style>
