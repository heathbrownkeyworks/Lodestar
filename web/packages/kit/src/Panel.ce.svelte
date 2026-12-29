<svelte:options
  customElement={{
    tag: 'ls-panel',
    shadow: 'none',
    props: {
      heading: { type: 'String' },
      kicker: { type: 'String' },
      art: { type: 'String' },
      tone: { type: 'String' },
      // On unless "false" (flag.js).
      lift: { type: 'String' },
      flush: { type: 'Boolean' },
    },
    extend: holder,
  }}
/>

<script>
  // Lodestar's Panel as <ls-panel>. What the page writes inside it is drawn in its body; el.body takes more later.
  // Its title is the heading attribute, as title on any element is the browser's own tooltip.
  import Panel from '@lodestar/ui/Panel.svelte';
  import { holder, placeContent, takeContent } from './content.js';
  import { flag } from './flag.js';

  // No defaults here: the inner Panel's own apply when a prop is not given, so they cannot drift apart.
  let { heading, kicker, art, tone, lift, flush } = $props();
  const host = $host();
  takeContent(host);
  let body = $state();

  $effect(() => placeContent(host, body));
</script>

<Panel title={heading} {kicker} {art} {tone} lift={flag(lift)} {flush}>
  <div class="ls-content ls-panel-content" data-part="content" bind:this={body}></div>
</Panel>
