<script>
  // The compass along the top of the HUD, with the shout's recovery under it. The plugin sends the whole of
  // it on 'compass' as JSON whenever it has changed, at most once a frame, and an empty text when it hides
  // the view (docs/contracts/compass.md). The page sends nothing.
  //
  // The view is not the whole screen: it is 840 by 168 units of a 1080-line screen, at the top of the screen
  // and in its middle (src/surfaces/compass/Compass.cpp), so a full unit (--uf) is a 168th of the view's
  // height, and --u, for what is drawn on the strip, is that at the UI's scale.
  import { onMount } from 'svelte';
  import { bridge, connectCore, sendLayout } from '@lodestar/ui';
  import Compass from '@lodestar/ui/Compass.svelte';
  import { distanceText, drawnMarks } from './marks.js';

  // { heading, strip, shout, flash, marks: [{ bearing, alpha, kind, type, unknown }], focus, clock, still }, or null
  // while the view is hidden. focus: { mark, name, feet, rise }, the marker the player faces.
  // clock: { gameTime, date, season, realTime, night }, the Split Wings header above the strip. Not made reactive
  // in depth: a new one comes whole, up to every frame. rawMarks and rawFocus stay separate so heading-only
  // frames from the plugin do not re-sort or re-allocate the markers.
  let reading = $state.raw(null);
  let rawMarks = $state.raw([]);
  let rawFocus = $state.raw(null);

  // The number of the flash that was already over when the compass came up. Only a later one blinks, so that
  // one is handed on as 0, which never does.
  let seen = 0;

  function sameFocus(a, b) {
    if (a === b) return true;
    if (!a || !b) return false;
    return a.mark === b.mark && a.id === b.id && a.name === b.name && a.feet === b.feet && a.rise === b.rise && a.distance === b.distance;
  }

  bridge.onRaw('compass', (raw) => {
    const next = raw ? JSON.parse(raw) : null;
    if (!next) {
      if (rawMarks.length) rawMarks = [];
      if (rawFocus !== null) rawFocus = null;
      reading = null;
      return;
    }
    if (!reading) seen = next.flash;
    if (next.flash === seen) next.flash = 0;
    if (next.marks !== undefined) rawMarks = next.marks;
    const nextFocus = next.focus ?? null;
    if (!sameFocus(rawFocus, nextFocus)) rawFocus = nextFocus;
    reading = next;
  });

  const units = $derived(reading?.units === 'meters' ? 'meters' : 'feet');
  const alpha = $derived(Math.min(100, Math.max(0, Number.isFinite(reading?.opacity) ? reading.opacity : 100)) / 100);
  const marks = $derived(drawnMarks(rawMarks, rawFocus));

  // What the label under the faced marker says, as the Compass component takes it.
  const label = $derived.by(() => {
    const focus = rawFocus;
    if (!focus) return null;
    const climb = typeof focus.rise === 'number' && focus.rise !== 0 ? { rise: focus.rise > 0 ? 'up' : 'down', climb: distanceText(focus.rise, units) } : {};
    return { name: focus.name ?? '', far: distanceText(focus.feet, units), ...climb };
  });

  // The room the Split Wings header, the strip and the shout's line under it take: 760 full units in the
  // middle of the screen, 14 down, 76 tall (32 header + 44 strip) at the UI's scale. The view is only the
  // middle of the screen, so the screen's own width is read from window.screen; where that says nothing, the
  // screen is taken to be 16:9.
  const layout = ({ scale }) => {
    const wide = window.screen?.width > 0 && window.screen?.height > 0 ? (1080 * window.screen.width) / window.screen.height : 1920;
    return [{ name: 'Compass', x: (wide - 760) / 2, y: 14, w: 760, h: 76 * scale }];
  };

  onMount(() => {
    connectCore();
    sendLayout(layout);
  });
</script>

{#if reading}
  <!-- still: the player has stood still for a few seconds (core/Stillness.h). The compass drifts up and fades
       away, and comes back down into place at the first step or turn. -->
  <div class="north" class:dated={!!(reading.strip && reading.clock)} class:resting={!!reading.still} style:--compass-opacity={alpha}>
    <Compass
      heading={reading.heading}
      {marks}
      {label}
      {units}
      shout={reading.shout}
      strip={reading.strip}
      clock={reading.clock ?? null}
      flash={reading.flash}
    />
  </div>
{/if}

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* The view is 168 full units tall. Set where the shared tokens set theirs, so a token made of units (the
     shadow under a letter) is measured the same way. */
  :global(html:root) {
    --uf: calc(100vh / 168);
    --u: calc(var(--uf) * var(--ls-scale, .8));
  }

  /* 18 full units down without the clock header (raised position), 14 down when the Split Wings
     clock and date sit above the strip. 760 wide, in the middle. */
  .north {
    position: fixed;
    top: calc(var(--uf) * 18);
    left: 50%;
    margin-left: calc(var(--uf) * -380);
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
    -webkit-font-smoothing: antialiased;
    opacity: var(--compass-opacity, 1);
    /* Back at once and settling: the first step or turn brings it down into place. */
    transition:
      opacity var(--ls-t3) var(--ls-ease-out),
      transform var(--ls-t4) var(--ls-ease-out);
  }

  .north.dated {
    top: calc(var(--uf) * 14);
  }

  /* The player stands still: a slow fade as it lifts a little, for a clear screen. */
  .north.resting {
    opacity: 0;
    transform: translateY(calc(var(--uf) * -10));
    transition:
      opacity 1.6s var(--ls-ease),
      transform 1.6s var(--ls-ease);
  }
</style>
