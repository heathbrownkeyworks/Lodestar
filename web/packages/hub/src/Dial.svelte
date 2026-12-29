<script>
  // A resistance on the Character Sheet: a ring in its stone's colour that fills toward the cap, with the
  // element's painted icon in the middle and the figure under it. The ring is whole at the cap (85% for the
  // elements, 100% for disease); what is over the cap is said under the figure, and a weakness (below 0) is
  // an empty ring with the figure in red.
  //   value, cap   in percent
  //   label        the resistance's name
  //   art          its painted icon
  //   tone         its stone: ruby, moonstone, amethyst, emerald, sapphire or amber
  import Art from '@lodestar/ui/Art.svelte';
  import { percent, part } from './sheet.js';

  let { value = 0, cap = 100, label = '', art = '', tone = 'sapphire' } = $props();

  const radius = 44;
  const whole = 2 * Math.PI * radius;
  const fill = $derived(part(value, cap));
  const shown = $derived(Math.min(value, cap));
  const over = $derived(value > cap);
  const weak = $derived(value < 0);
  const full = $derived(value >= cap);
</script>

<div class="dial {tone}" class:full class:weak role="meter" aria-label={label} aria-valuemin="0" aria-valuemax={cap} aria-valuenow={shown}>
  <div class="ring">
    <svg viewBox="0 0 100 100" aria-hidden="true">
      <circle class="face" cx="50" cy="50" r="38" />
      <circle class="groove" cx="50" cy="50" r={radius} />
      <g transform="rotate(-90 50 50)">
        <circle class="band" cx="50" cy="50" r={radius} stroke-dasharray={whole} stroke-dashoffset={whole * (1 - fill)} />
        <circle class="arc" cx="50" cy="50" r={radius} stroke-dasharray={whole} stroke-dashoffset={whole * (1 - fill)} />
      </g>
    </svg>
    <span class="art"><Art name={art} size={60} glow={fill > 0} dim={fill === 0} /></span>
  </div>
  <span class="figure">{percent(shown)}</span>
  <span class="label">{label}</span>
  <span class="note">{over ? `${percent(value)} before the cap` : full ? 'At the cap' : ' '}</span>
</div>

<style>
  .dial {
    --tone: var(--ls-stone-sapphire-rgb);
    display: flex;
    flex-direction: column;
    align-items: center;
    min-width: 0;
  }

  .ruby { --tone: var(--ls-stone-ruby-rgb); }
  .moonstone { --tone: var(--ls-stone-moonstone-rgb); }
  .amethyst { --tone: var(--ls-stone-amethyst-rgb); }
  .emerald { --tone: var(--ls-stone-emerald-rgb); }
  .sapphire { --tone: var(--ls-stone-sapphire-rgb); }
  .amber { --tone: var(--ls-stone-amber-rgb); }

  .ring {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 112);
    height: calc(var(--u) * 112);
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
    fill: rgba(var(--ls-shadow-rgb), .5);
    stroke: rgba(255, 255, 255, .12);
    stroke-width: 1;
  }

  .groove {
    fill: none;
    stroke: rgba(255, 255, 255, .07);
    stroke-width: 6;
  }

  /* A soft light round the arc, as a wider band of its tone (no SVG filters in the game's browser). */
  .band {
    fill: none;
    stroke: rgba(var(--tone), .22);
    stroke-width: 11;
  }

  .arc {
    fill: none;
    stroke: rgb(var(--tone));
    stroke-width: 4;
    stroke-linecap: round;
  }

  /* A resistance at its cap: the ring is gold-rimmed, the most it can be. */
  .full .groove {
    stroke: rgba(var(--ls-gold-rgb), .5);
  }

  .art {
    position: relative;
    display: flex;
  }

  .figure {
    margin-top: calc(var(--u) * 8);
    font-size: calc(var(--u) * 24);
    font-weight: 500;
    line-height: 1;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .weak .figure {
    color: var(--ls-loss);
  }

  .label {
    margin-top: calc(var(--u) * 5);
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .note {
    min-height: 1.2em;
    margin-top: calc(var(--u) * 2);
    font-size: var(--ls-text-caption);
    white-space: nowrap;
    color: var(--ls-gold-lit);
  }
</style>
