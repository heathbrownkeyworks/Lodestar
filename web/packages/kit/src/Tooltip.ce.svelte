<svelte:options
  customElement={{
    tag: 'ls-tooltip',
    shadow: 'none',
    props: {
      text: { type: 'String' },
      heading: { type: 'String' },
      art: { type: 'String' },
      place: { type: 'String' },
      show: { type: 'Boolean' },
    },
    extend: holder,
  }}
/>

<script>
  // Lodestar's Tooltip as <ls-tooltip>: what the page writes inside it is what the tip is about. The pointer on it
  // brings the tip up; show brings it up for the page's keys or pad. The tip's title is the heading attribute, as
  // title on any element is the browser's own tooltip.
  import Tooltip from '@lodestar/ui/Tooltip.svelte';
  import { holder, placeContent, takeContent } from './content.js';

  // No defaults here: the inner Tooltip's own apply when a prop is not given, so they cannot drift apart.
  let { text, heading, art, place, show } = $props();
  const host = $host();
  takeContent(host);
  let body = $state();

  $effect(() => placeContent(host, body));
</script>

<Tooltip {text} title={heading} {art} {place} {show}>
  <div class="ls-content" data-part="content" bind:this={body}></div>
</Tooltip>
