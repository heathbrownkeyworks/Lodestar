<script>
  // The crosshair: the lodestar's mark at the middle of the screen, between four gold ticks.
  //   on      it is on something that can be used: the ticks expand outward and turn white
  //   sneak   the player is sneaking: an eye is drawn round the mark in place of the ticks
  //   seen    how nearly found the player is, 0 to 1: the eye opens with it, and at 1 the mark turns red
  //   word     a word under the eye: 'Hidden', 'Detected'
  //   opacity  how solid the crosshair is, 0 to 100 (default 70)
  let { on = false, sneak = false, seen = 0, word = '', opacity = 70 } = $props();

  const open = $derived(Math.min(1, Math.max(0, seen)));
  const alpha = $derived(Math.min(100, Math.max(0, Number.isFinite(opacity) ? opacity : 70)) / 100);
</script>

<div class="crosshair" class:on class:found={sneak && open >= 1} style:opacity={alpha}>
  {#if sneak}
    <span class="eye" style:transform="scaleY({0.16 + 0.84 * open})">
      <svg viewBox="0 0 72 36"><path d="M2 18Q36 -8 70 18Q36 44 2 18Z" /></svg>
    </span>
  {:else}
    {#each ['n', 'e', 's', 'w'] as side}<span class="tick {side}"></span>{/each}
  {/if}
  <span class="mark"></span>
  {#if sneak && word}<span class="word">{word}</span>{/if}
</div>

<style>
  .crosshair {
    position: relative;
    width: calc(var(--u) * 72);
    height: calc(var(--u) * 72);
  }

  .mark {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin: calc(var(--u) * -3) 0 0 calc(var(--u) * -3);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-ice-rgb), .9), 0 0 3px 1px rgba(var(--ls-shadow-rgb), .9);
    transform: rotate(45deg);
    transition: background-color var(--ls-t2) ease;
  }

  .found .mark {
    background: rgb(var(--ls-stone-ruby-rgb));
    box-shadow: 0 0 calc(var(--u) * 12) rgba(var(--ls-stone-ruby-rgb), 1), 0 0 2px rgba(var(--ls-shadow-rgb), 1);
  }

  /* Four gold ticks round the mark. Each is turned to its side and then pushed out from the middle. */
  .tick {
    --turn: 0deg;
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 2);
    height: calc(var(--u) * 7);
    margin: calc(var(--u) * -3.5) 0 0 calc(var(--u) * -1);
    background: linear-gradient(180deg, #f2f6fb, #a4b0bf);
    box-shadow: 0 0 3px 1px rgba(var(--ls-shadow-rgb), .85);
    transform: rotate(var(--turn)) translateY(calc(var(--u) * -10));
    transition: transform var(--ls-t2) var(--ls-ease-spring), background-color var(--ls-t2) ease;
  }

  .tick.e { --turn: 90deg; }
  .tick.s { --turn: 180deg; }
  .tick.w { --turn: 270deg; }

  .on .tick {
    background: var(--ls-ink);
    transform: rotate(var(--turn)) translateY(calc(var(--u) * -15));
  }

  /* The eye: nearly shut while the player is hidden, wide when they are found. */
  .eye {
    position: absolute;
    top: 50%;
    left: 0;
    width: 100%;
    height: calc(var(--u) * 36);
    margin-top: calc(var(--u) * -18);
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  .eye svg {
    display: block;
    width: 100%;
    height: 100%;
    overflow: visible;
  }

  .eye path {
    fill: rgba(0, 0, 0, .38);
    stroke: rgb(var(--ls-gold-rgb));
    stroke-width: 2;
    stroke-linejoin: round;
  }

  .found .eye path {
    stroke: rgb(var(--ls-stone-ruby-rgb));
  }

  .word {
    position: absolute;
    top: calc(var(--u) * 66);
    left: calc(var(--u) * -64);
    width: calc(var(--u) * 200);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-align: center;
    text-transform: uppercase;
    color: var(--ls-gold-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .found .word {
    color: var(--ls-loss);
  }
</style>
