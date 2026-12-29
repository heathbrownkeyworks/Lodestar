<script>
  // The game is working on it: two arcs of gold that turn round the painted lodestar, which breathes, and a
  // word for what is being waited on.
  import Art from './Art.svelte';

  let { label = '', size = 76 } = $props();
</script>

<div class="waiting" role="status">
  <div class="mark" style:width="calc(var(--u) * {size})" style:height="calc(var(--u) * {size})">
    <svg class="ring" viewBox="0 0 56 56">
      <circle cx="28" cy="28" r="26" class="whole" />
      <path d="M28 2A26 26 0 0 1 54 28" class="arc" />
      <path d="M28 54A26 26 0 0 1 2 28" class="arc far" />
    </svg>
    <span class="star"><Art name="lodestar" size={size * 0.62} glow /></span>
  </div>
  {#if label}<div class="label">{label}</div>{/if}
</div>

<style>
  .waiting {
    display: flex;
    flex-direction: column;
    align-items: center;
  }

  .mark {
    position: relative;
  }

  .ring {
    position: absolute;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
    fill: none;
    animation: ls-turn 1.8s linear infinite;
  }

  .whole {
    stroke: rgba(var(--ls-gold-rgb), .22);
    stroke-width: 1;
  }

  .arc {
    stroke: var(--ls-gold-lit);
    stroke-width: 1.8;
    stroke-linecap: round;
  }

  .arc.far {
    stroke: rgb(var(--ls-stone-turquoise-rgb));
  }

  .star {
    position: absolute;
    top: 19%;
    left: 19%;
    animation: ls-breathe 1.8s ease-in-out infinite;
  }

  .label {
    margin-top: var(--ls-s3);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
  }
</style>
