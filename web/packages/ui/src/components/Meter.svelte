<script>
  // How much of something there is: an attribute, a skill's progress, a weight carried. A groove in a gold
  // rim with a gold stud at each end, filled with light in the colour of what it measures.
  //   value, max   how much, of how much
  //   tone         'ice', 'health', 'magicka', 'stamina', 'warm' or 'loss'
  //   label, text  what it measures, and the amount in words, above the bar
  //   art          a painted icon (Art.svelte) at its left
  //   centered     the bar grows out from its middle, as the game's own attribute bars do
  //   was          the value a moment ago, when it was more: the part just lost stays paler behind the
  //                fill, and then runs down after it
  //   end          it fills from the right: the bar at the right of the HUD
  //   slim         a thin bar with no notches: a weapon's charge under an attribute
  import Art from './Art.svelte';

  let { value = 0, max = 100, tone = 'ice', label = '', text = '', art = '', centered = false, was = null, end = false, slim = false } = $props();
  const part = $derived(max > 0 ? Math.min(1, Math.max(0, value / max)) : 0);
  const before = $derived(was !== null && max > 0 ? Math.min(1, Math.max(0, was / max)) : 0);
</script>

<div class="meter {tone}" class:centered class:end class:slim role="meter" aria-label={label} aria-valuemin="0" aria-valuemax={max} aria-valuenow={value}>
  {#if art}<span class="art"><Art name={art} size={44} glow /></span>{/if}
  <div class="body">
    {#if label || text}
      <div class="head">
        <span class="label">{label}</span>
        <span class="text">{text}</span>
      </div>
    {/if}
    <div class="bar">
      <div class="track" data-part="track">
        {#if was !== null}<div class="lost" style:transform="scaleX({before})"></div>{/if}
        <div class="fill" data-part="fill" style:transform="scaleX({part})"></div>
        <div class="notches"></div>
      </div>
      <span class="stud"></span>
      <span class="stud far"></span>
    </div>
  </div>
</div>

<style>
  .meter {
    --tone: var(--ls-ice-rgb);
    display: flex;
    align-items: center;
    width: 100%;
  }

  .health {
    --tone: var(--ls-stone-ruby-rgb);
  }

  .magicka {
    --tone: var(--ls-stone-sapphire-rgb);
  }

  .stamina {
    --tone: var(--ls-stone-emerald-rgb);
  }

  .warm {
    --tone: var(--ls-gold-rgb);
  }

  .loss {
    --tone: var(--ls-loss-rgb);
  }

  .art {
    flex: none;
    margin-right: calc(var(--u) * 14);
  }

  .body {
    flex: 1;
    min-width: 0;
  }

  .head {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 6);
  }

  .label {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
  }

  .text {
    font-size: var(--ls-text-small);
    font-weight: 500;
    color: var(--ls-ink);
  }

  .bar {
    position: relative;
    margin: 0 calc(var(--u) * 5);
  }

  /* The groove: dark, in a gold rim that is lit from below, with the measure's colour glowing round it. */
  .track {
    position: relative;
    height: calc(var(--u) * 12);
    overflow: hidden;
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 6);
    box-sizing: border-box;
    background:
      linear-gradient(180deg, rgba(var(--ls-shadow-rgb), .8), rgba(24, 21, 17, .92)) padding-box,
      linear-gradient(180deg, #4a5563, #a4b0bf 60%, #f2f6fb) border-box;
    box-shadow: 0 0 calc(var(--u) * 16) calc(var(--u) * -3) rgba(var(--tone), .75);
  }

  /* The fill: its colour, lit along the top and shaded along the foot, with a bright leading edge. */
  .fill {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      linear-gradient(90deg, rgba(255, 255, 255, 0) calc(100% - 6px), rgba(255, 255, 255, .8)),
      linear-gradient(180deg, rgba(255, 255, 255, .6), rgba(255, 255, 255, .1) 42%, rgba(0, 0, 0, .34)),
      rgb(var(--tone));
    transform-origin: left center;
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  /* What was just lost: the same colour washed pale. It waits a moment, then follows the fill down. */
  .lost {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background: linear-gradient(rgba(255, 255, 255, .62), rgba(255, 255, 255, .62)), rgb(var(--tone));
    transform-origin: left center;
    transition: transform var(--ls-t4) ease .35s;
  }

  .centered .lost {
    transform-origin: center center;
  }

  .ice .fill {
    background:
      linear-gradient(90deg, rgba(255, 255, 255, 0) calc(100% - 6px), rgba(255, 255, 255, .8)),
      linear-gradient(180deg, rgba(255, 255, 255, .6), rgba(255, 255, 255, .1) 42%, rgba(0, 0, 0, .34)),
      linear-gradient(90deg, #6fa8d6, #a9d4f5 60%, #ffffff);
  }

  .centered .fill {
    background:
      linear-gradient(90deg, rgba(255, 255, 255, .8), rgba(255, 255, 255, 0) 6px, rgba(255, 255, 255, 0) calc(100% - 6px), rgba(255, 255, 255, .8)),
      linear-gradient(180deg, rgba(255, 255, 255, .6), rgba(255, 255, 255, .1) 42%, rgba(0, 0, 0, .34)),
      rgb(var(--tone));
    transform-origin: center center;
  }

  /* From the right: the groove is turned over, and its fill and bright edge with it. */
  .end .track {
    transform: scaleX(-1);
  }

  .slim .track {
    height: calc(var(--u) * 7);
  }

  .slim .notches {
    display: none;
  }

  .slim .stud {
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin-top: calc(var(--u) * -3);
    left: calc(var(--u) * -3);
  }

  .slim .stud.far {
    left: auto;
    right: calc(var(--u) * -3);
  }

  /* A notch at each quarter, cut across the groove. */
  .notches {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background: linear-gradient(90deg, rgba(0, 0, 0, 0) calc(100% - 1px), rgba(0, 0, 0, .5) calc(100% - 1px)) left top / 25% 100%;
  }

  /* A gold stud at each end of the groove. */
  .stud {
    position: absolute;
    top: 50%;
    left: calc(var(--u) * -5);
    width: calc(var(--u) * 10);
    height: calc(var(--u) * 10);
    margin-top: calc(var(--u) * -5);
    background: linear-gradient(135deg, #f2f6fb, #a4b0bf 45%, #4a5563);
    box-shadow: 0 1px 3px rgba(var(--ls-shadow-rgb), .85);
    transform: rotate(45deg);
  }

  .stud.far {
    left: auto;
    right: calc(var(--u) * -5);
  }
</style>
