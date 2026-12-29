<script>
  // One of Lodestar's icons (icons.js), in the colour of the text around it. size is in screen units.
  // The line keeps one weight on the screen whatever the size, up to a limit for the smallest. An icon may
  // carry a second form ({ d, alt: true }) that a theme draws in place of the first (shared/themes/): the default
  // theme draws the first (class "main") and hides the second.
  import { icons } from '../icons.js';

  let { name, size = 24 } = $props();
  const paths = $derived(icons[name] ?? []);
  const forms = $derived(paths.some((path) => path.alt));
  const weight = $derived(Math.min(1.9, 36 / size));
</script>

<svg
  class="icon"
  viewBox="0 0 24 24"
  stroke-width={weight}
  style:width="calc(var(--u) * {size})"
  style:height="calc(var(--u) * {size})"
  aria-hidden="true"
>
  {#each paths as path}
    {#if typeof path === 'string'}<path d={path} class:main={forms} />{:else}<path d={path.d} class:solid={path.fill} class:main={forms && !path.alt} class:alt={path.alt} />{/if}
  {/each}
</svg>

<style>
  .icon {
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

  .alt {
    display: none;
  }
</style>
