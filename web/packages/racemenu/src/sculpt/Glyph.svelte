<script>
  // One of the sculpt mode's line drawings (glyphs.js), in the colour of the text round it, as Icon.svelte
  // draws Lodestar's own. size is in screen units (--u).
  let { paths = [], size = 24 } = $props();
  const weight = $derived(Math.min(1.9, 36 / size));
</script>

<svg class="glyph" viewBox="0 0 24 24" stroke-width={weight} style:width="calc(var(--u) * {size})" style:height="calc(var(--u) * {size})" aria-hidden="true">
  {#each paths as path}
    {#if typeof path === 'string'}<path d={path} />{:else}<path d={path.d} class="solid" />{/if}
  {/each}
</svg>

<style>
  .glyph {
    display: block;
    flex: none;
    fill: none;
    stroke: currentColor;
    stroke-linecap: round;
    stroke-linejoin: round;
  }

  .solid {
    fill: currentColor;
    stroke: none;
  }
</style>
