<script>
  // One of the player's bars as a follower's unit frame draws its bars (FollowerFrame): the Gauge without its
  // caps or shadow, shaded top to bottom as a lit band. children is drawn over the bar (its numbers, in C).
  import Gauge from '@lodestar/ui/Gauge.svelte';

  let { value = 0, max = 100, tone = 'health', thick = 8, label = '', children } = $props();
</script>

<div class="rail">
  <Gauge {value} {max} {tone} {thick} {label} />
  {#if children}<div class="over">{@render children()}</div>{/if}
</div>

<style>
  .rail {
    position: relative;
  }

  .rail :global(.gauge) {
    padding: 0;
  }

  .rail :global(.gauge::before),
  .rail :global(.gauge::after) {
    content: none;
  }

  .rail :global(.groove) {
    box-shadow: none;
    background: rgba(4, 5, 7, .82);
  }

  .rail :global(.fill) {
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .28), rgba(255, 255, 255, .06) 18%, rgba(255, 255, 255, 0) 45%, rgba(0, 0, 0, .28)),
      linear-gradient(90deg, var(--deep), var(--base) 70%, var(--top));
  }

  .over {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    align-items: center;
    justify-content: flex-end;
    pointer-events: none;
  }
</style>
