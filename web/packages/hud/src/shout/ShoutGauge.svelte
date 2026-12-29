<script>
  // The shout's cooldown, in the middle of the screen at the height of the player's frame:
  // a small slab of the frame's stone and steel. At its left the seconds until the voice is back, then a bar
  // of what is left of the wait, draining into the dragon, which stands over the slab's right end, larger
  // than it; dim while the voice is gone, it turns gold again from the foot up as it comes back. When the wait is over the dragon flares and the
  // whole fades away.
  //   left     seconds until the shout can be used again; 0 or less: it can (the plugin says so a moment
  //            before it sends nothing)
  //   total    the seconds the wait began with
  //   flash    how many times the player has called on the shout too soon: each new one shakes the slab
  // Every length is at the UI's scale (--u).
  import { untrack } from 'svelte';
  import { artBase } from '@lodestar/ui/paths';

  let { left = 0, total = 0, flash = 0 } = $props();

  // Baseline flash count at mount so remounting after a menu does not replay an older shake/red flash.
  let baseFlash = $state(untrack(() => flash));
  $effect(() => {
    if (flash < baseFlash) baseFlash = flash;
  });
  const flashed = $derived(flash > baseFlash);

  const BAR = 190; // the bar's length, in units at the UI's scale
  const ready = $derived(left <= 0);
  const part = $derived(ready || total <= 0 ? 0 : Math.min(1, Math.max(0, left / total)));
  const seconds = $derived(Math.ceil(Math.max(left, 0)));
  const dragon = `${artBase()}icons/map-dragon-lair.png`;
</script>

<div class="shout" class:ready role="timer" aria-label={ready ? 'Shout ready' : `Shout in ${seconds} seconds`}>
  {#key flash}
    <div class="slab" class:shake={flashed}>
      <span class="count">{ready ? '' : seconds}{#if flashed && !ready}<span class="red">{seconds}</span>{/if}</span>
      <div class="groove">
        <div class="fill" style:transform="scaleX({part})"></div>
        <span class="spark" class:gone={part <= 0} style:transform="translateX(calc(var(--u) * {BAR * (1 - part)}))"></span>
      </div>
    </div>
  {/key}
  <div class="dragon">
    <span class="shade"></span>
    <span class="halo"></span>
    <img class="dim" src={dragon} alt="" draggable="false" />
    <!-- The gold, coming back from the foot: a window pushed down by the share of the wait still to go, the
         picture in it pulled up by as much, so the picture stays put while the window opens over it. -->
    <span class="rise" style:transform="translateY({part * 100}%)">
      <span class="hold" style:transform="translateY({-part * 100}%)"><img class="lit" src={dragon} alt="" draggable="false" /></span>
    </span>
  </div>
</div>

<style>
  /* It comes up a little as it fades in. Ready, it holds a moment, then sinks back and fades. */
  /* The dragon stands out past the slab's right end by 30 units: as much room is kept on the left, so that the
     whole is in the middle of the screen. */
  .shout {
    position: relative;
    display: flex;
    align-items: center;
    height: calc(var(--u) * 72);
    padding: 0 calc(var(--u) * 30);
    animation: shout-in var(--ls-t3) var(--ls-ease-out) backwards;
  }

  .shout.ready {
    animation: shout-out .5s var(--ls-ease) 1.1s forwards;
  }

  /* The player frame's stone in its steel edge. Ready, the edge warms to the dragon's gold. */
  .slab {
    display: flex;
    align-items: center;
    height: calc(var(--u) * 40);
    padding-right: calc(var(--u) * 48);
    border: 1px solid transparent;
    background:
      linear-gradient(#14171c, #0b0c0f) padding-box,
      linear-gradient(135deg, #6b7380, #3d434c 45%, #1c1f24) border-box;
    box-shadow: 0 calc(var(--u) * 3) calc(var(--u) * 10) rgba(var(--ls-shadow-rgb), .8);
  }

  .ready .slab {
    background:
      linear-gradient(#14171c, #0b0c0f) padding-box,
      linear-gradient(135deg, #f0d9a2, #c9a15a 45%, #5a4422) border-box;
  }

  /* Called on too soon: a short shake, and the seconds flush red. */
  .shake {
    animation: shout-shake .36s var(--ls-ease-out);
  }

  /* The seconds in red over the white, fading (only opacity and transform move in Ultralight's keyframes). */
  .red {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    color: var(--ls-loss);
    opacity: 0;
    animation: shout-red .8s ease-out;
  }

  /* The seconds left, white and plain, as the frame's numbers. */
  .count {
    position: relative;
    flex: none;
    width: calc(var(--u) * 46);
    font-size: calc(var(--u) * 19);
    font-weight: 600;
    line-height: 1;
    letter-spacing: .02em;
    text-align: center;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  /* The bar, as the player's: a dark groove with a hairline round it. */
  .groove {
    position: relative;
    flex: none;
    width: calc(var(--u) * 190);
    height: calc(var(--u) * 8);
    background: rgba(4, 5, 7, .82);
    outline: 1px solid rgba(0, 0, 0, .7);
  }

  /* What is left of the wait, in the dragon's gold, lit along its top as the player's bars are. It drains
     to the right, into the dragon, smoothly between the plugin's tenths. */
  .fill {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transform-origin: right center;
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .28), rgba(255, 255, 255, .06) 18%, rgba(255, 255, 255, 0) 45%, rgba(0, 0, 0, .28)),
      linear-gradient(90deg, #f0d9a2, #c9a15a 30%, #8f6e35);
    transition: transform .12s linear;
  }

  /* A bright point on the bar's moving end. */
  .spark {
    position: absolute;
    top: 50%;
    left: calc(var(--u) * -6);
    width: calc(var(--u) * 12);
    height: calc(var(--u) * 12);
    margin-top: calc(var(--u) * -6);
    background: radial-gradient(circle closest-side, rgba(255, 244, 214, .95), rgba(240, 217, 162, .45) 45%, rgba(240, 217, 162, 0));
    transition: transform .12s linear, opacity var(--ls-t2) ease;
  }

  .spark.gone {
    opacity: 0;
  }

  /* The dragon, 72 units, over the slab's right end and past its top and foot. */
  .dragon {
    position: absolute;
    top: 0;
    right: 0;
    width: calc(var(--u) * 72);
    height: calc(var(--u) * 72);
  }

  /* A soft dark round behind it, so it reads over snow. */
  .shade {
    position: absolute;
    top: -12%;
    left: -12%;
    width: 124%;
    height: 124%;
    background: radial-gradient(circle closest-side, rgba(var(--ls-shadow-rgb), .75), rgba(var(--ls-shadow-rgb), .45) 55%, rgba(var(--ls-shadow-rgb), 0));
  }

  .dim,
  .lit {
    position: absolute;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
  }

  /* While the voice is gone the dragon is a dull shape, and its gold comes back from the foot up. */
  .dim {
    opacity: .28;
  }

  .rise,
  .hold {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    overflow: hidden;
    transition: transform .12s linear;
  }

  .hold {
    overflow: visible;
  }

  /* Its light behind it, warm, kindled when the voice is back. */
  .halo {
    position: absolute;
    top: -20%;
    left: -20%;
    width: 140%;
    height: 140%;
    background: radial-gradient(circle closest-side, rgba(var(--ls-stone-amber-rgb), .7), rgba(var(--ls-stone-amber-rgb), .2) 55%, rgba(var(--ls-stone-amber-rgb), 0));
    opacity: 0;
  }

  .ready .halo {
    animation: shout-halo 1.2s var(--ls-ease-out) forwards;
  }

  .ready .lit {
    animation: shout-flare .55s var(--ls-ease-spring);
  }

  @keyframes shout-in {
    from {
      opacity: 0;
      transform: translateY(calc(var(--u) * 8));
    }
    to {
      opacity: 1;
      transform: none;
    }
  }

  @keyframes shout-out {
    from {
      opacity: 1;
      transform: none;
    }
    to {
      opacity: 0;
      transform: translateY(calc(var(--u) * 6));
    }
  }

  @keyframes shout-shake {
    0%,
    100% {
      transform: none;
    }
    20% {
      transform: translateX(calc(var(--u) * -5));
    }
    40% {
      transform: translateX(calc(var(--u) * 4));
    }
    60% {
      transform: translateX(calc(var(--u) * -3));
    }
    80% {
      transform: translateX(calc(var(--u) * 2));
    }
  }

  @keyframes shout-red {
    from {
      opacity: 1;
    }
    to {
      opacity: 0;
    }
  }

  @keyframes shout-halo {
    0% {
      opacity: 0;
      transform: scale(.6);
    }
    35% {
      opacity: 1;
      transform: scale(1.1);
    }
    100% {
      opacity: .7;
      transform: none;
    }
  }

  @keyframes shout-flare {
    0% {
      transform: scale(1);
    }
    45% {
      transform: scale(1.16);
    }
    100% {
      transform: scale(1);
    }
  }
</style>
