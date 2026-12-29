<svelte:options
  customElement={{
    tag: 'ls-icon',
    shadow: 'none',
    props: {
      name: { type: 'String' },
      size: { type: 'Number' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Icon as <ls-icon>: one of Lodestar's line icons by name, in the colour of the text around it.
  // size is in screen units.
  import Icon from '@lodestar/ui/Icon.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Icon's own apply when a prop is not given, so they cannot drift apart.
  let { name, size } = $props();
</script>

<Icon {name} {size} />
