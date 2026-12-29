<script>
  // A flat bar for the HUD: the player's attributes, the target's health, a nameplate's. A dark groove with a
  // fill in its colour, shaded within that colour, and a pale trail where what was just lost runs down after
  // the fill. Tan caps at the ends of the groove. (The menus keep Meter.)
  //   value, max   how much, of how much
  //   tone         'health', 'magicka', 'stamina', 'friend' (green), 'passive' (gray), 'calm' (gold) or 'ice'
  //   thick        its thickness in units at the UI's scale (default 8)
  //   centered     it grows out from its middle
  //   label        what it measures, for the reader of the page (it is not drawn)
  import { untrack } from 'svelte';

  let {
    value = 0,
    max = 100,
    tone = 'health',
    thick = 8,
    centered = false,
    label = '',
    color = '',
    trailColor = '',
    bgColor = '',
    flashColor = '',
    flash = 0,
    flashLong = false,
  } = $props();
  const part = $derived(max > 0 ? Math.min(1, Math.max(0, value / max)) : 0);

  // Baseline flash count at mount so remounting after a menu does not replay an older flash.
  let baseFlash = $state(untrack(() => flash));
  $effect(() => {
    if (flash < baseFlash) baseFlash = flash;
  });
  const flashed = $derived(flash > baseFlash);

  // The trail: where the fill was before a loss. It stays a moment, then runs down to the fill (its CSS
  // transition waits). A gain moves it with the fill at once.
  let trail = $state(untrack(() => part));
  let rising = $state(false);
  $effect(() => {
    const now = part;
    rising = now > untrack(() => trail);
    trail = now;
  });
</script>

<div
  class="gauge {tone}"
  class:centered
  style:--thick="calc(var(--u) * {thick})"
  style:--top={color || undefined}
  style:--base={color || undefined}
  style:--deep={color || undefined}
  role="meter"
  aria-label={label || undefined}
  aria-valuemin="0"
  aria-valuemax={max}
  aria-valuenow={value}
>
  <div class="groove" style:background={bgColor || undefined}>
    <div class="trail" class:rising style:background={trailColor || undefined} style:transform="scaleX({trail})"></div>
    <div class="fill" style:transform="scaleX({part})"></div>
    {#if flashed}
      {#key flash}
        <div class="flash-pulse" class:long={flashLong} style:background={flashColor || '#ffffff'} aria-hidden="true"></div>
      {/key}
    {/if}
  </div>
</div>

<style>
  .gauge {
    --top: #ef7a6c;
    --base: #c23a30;
    --deep: #8e231c;
    position: relative;
    width: 100%;
    padding: 0 calc(var(--u) * 3);
    box-sizing: border-box;
  }

  .magicka {
    --top: #8ab8f5;
    --base: #3f74d0;
    --deep: #284f9a;
  }

  .stamina {
    --top: #9ad98f;
    --base: #43a050;
    --deep: #2b7138;
  }

  .friend {
    --top: #8fdcb0;
    --base: #3aa56e;
    --deep: #24744b;
  }

  .passive {
    --top: #c2c6cc;
    --base: #8a9099;
    --deep: #5c6169;
  }

  .calm {
    --top: #f0d9a2;
    --base: #c9a15a;
    --deep: #8f6e35;
  }

  .ice {
    --top: #e3f2fd;
    --base: #8cc1ea;
    --deep: #5b8fbf;
  }

  .special {
    --top: #ffd275;
    --base: #e69d2e;
    --deep: #9e6212;
  }

  .flash-pulse {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    pointer-events: none;
    opacity: 0;
    animation: gauge-flash .38s ease-out;
  }

  .flash-pulse.long {
    animation-duration: .85s;
  }

  @keyframes gauge-flash {
    from {
      opacity: .85;
    }
    to {
      opacity: 0;
    }
  }

  /* The groove: a dark strip with a hairline above, and a small tan cap standing at each end. */
  .groove {
    position: relative;
    height: var(--thick);
    overflow: hidden;
    background: rgba(8, 8, 10, .62);
    box-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .7), 0 0 0 1px rgba(255, 255, 255, .06);
  }

  .gauge::before,
  .gauge::after {
    content: '';
    position: absolute;
    top: -1px;
    bottom: -1px;
    left: 0;
    width: calc(var(--u) * 2);
    background: linear-gradient(180deg, #efe2c4, #b39c74);
    box-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .7);
  }

  .gauge::after {
    right: 0;
    left: auto;
  }

  /* The fill: its colour lighter along the top, deeper along the foot, and a little brighter towards its
     leading edge. */
  .fill,
  .trail {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transform-origin: left center;
  }

  .fill {
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .22), rgba(255, 255, 255, 0) 45%, rgba(0, 0, 0, .16)),
      linear-gradient(90deg, var(--deep), var(--base) 55%, var(--top));
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  /* What was just lost: pale and warm, as the screen's tan caps. It waits, then runs down after the fill. */
  .trail {
    background: linear-gradient(180deg, #f3e6c8, #cdb88e);
    transition: transform .5s var(--ls-ease) .45s;
  }

  .trail.rising {
    transition: none;
  }

  .centered .fill,
  .centered .trail {
    transform-origin: center center;
  }

  .centered .fill {
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .22), rgba(255, 255, 255, 0) 45%, rgba(0, 0, 0, .16)),
      linear-gradient(90deg, var(--top), var(--base) 30%, var(--base) 70%, var(--top));
  }
</style>
