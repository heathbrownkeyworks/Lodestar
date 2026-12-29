<script>
  // How much of something there is, as a ring that fills clockwise from the top: a follower's health, magicka
  // and stamina side by side. A dark dial in a faint groove, the arc in its tone over a softer, wider band of
  // the same, and the lodestar's mark at the arc's end; the amount in words at the middle, and what it
  // measures under the ring.
  //   value, max   how much, of how much
  //   label        what it measures, under the ring
  //   text         the amount in words, at its middle
  //   tone         'ice', 'health', 'magicka', 'stamina', 'warm' or 'loss', as Meter's
  //   size         the ring's width in screen units
  let { value = 0, max = 100, label = '', text = '', tone = 'ice', size = 64 } = $props();

  // Drawn in a box of 100; the arc is a dash of the circle's whole length, pushed back by the part not filled.
  const radius = 42;
  const whole = 2 * Math.PI * radius;
  const part = $derived(max > 0 ? Math.min(1, Math.max(0, value / max)) : 0);
</script>

<div class="ring {tone}" role="meter" aria-label={label || undefined} aria-valuemin="0" aria-valuemax={max} aria-valuenow={value}>
  <div class="dial" style:width="calc(var(--u) * {size})" style:height="calc(var(--u) * {size})">
    <svg viewBox="0 0 100 100" aria-hidden="true">
      <circle class="face" data-part="face" cx="50" cy="50" r="36" />
      <circle class="groove" data-part="track" cx="50" cy="50" r={radius} />
      <g transform="rotate(-90 50 50)">
        <circle class="band" data-part="band" cx="50" cy="50" r={radius} stroke-dasharray={whole} stroke-dashoffset={whole * (1 - part)} />
        <circle class="arc" data-part="arc" cx="50" cy="50" r={radius} stroke-dasharray={whole} stroke-dashoffset={whole * (1 - part)} />
      </g>
      {#if part > 0}
        <g transform="rotate({part * 360 - 90} 50 50)">
          <rect class="tip" data-part="tip" x={50 + radius - 4} y="46" width="8" height="8" transform="rotate(45 {50 + radius} 50)" />
        </g>
      {/if}
    </svg>
    {#if text}<span class="text" data-part="text" style:font-size="calc(var(--u) * {size * 0.27})">{text}</span>{/if}
  </div>
  {#if label}<span class="label" data-part="label">{label}</span>{/if}
</div>

<style>
  .ring {
    --tone: var(--ls-ice-rgb);
    display: inline-flex;
    flex-direction: column;
    align-items: center;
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

  .dial {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
  }

  svg {
    position: absolute;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
    overflow: visible;
  }

  .face {
    fill: rgba(var(--ls-shadow-rgb), .45);
    stroke: rgba(255, 255, 255, .14);
    stroke-width: 1;
  }

  .groove {
    fill: none;
    stroke: rgba(255, 255, 255, .08);
    stroke-width: 7;
  }

  /* A soft light round the arc, drawn as a wider band of its tone rather than an SVG filter, which is not among
     what Ultralight is known to draw (docs/ultralight-risks.md). */
  .band {
    fill: none;
    stroke: rgba(var(--tone), .22);
    stroke-width: 13;
  }

  .arc {
    fill: none;
    stroke: rgb(var(--tone));
    stroke-width: 5;
  }

  .tip {
    fill: #ffffff;
    stroke: rgb(var(--tone));
    stroke-width: 1.5;
  }

  .text {
    position: relative;
    font-weight: 500;
    line-height: 1;
    color: var(--ls-ink);
    text-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .8);
  }

  .label {
    margin-top: var(--ls-s2);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
  }
</style>
