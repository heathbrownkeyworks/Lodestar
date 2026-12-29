<svelte:options
  customElement={{
    tag: 'ls-pips',
    shadow: 'none',
    props: {
      value: { type: 'Number' },
      max: { type: 'Number' },
      tone: { type: 'String' },
      label: { type: 'String' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Pips as <ls-pips>: a count out of a few, one diamond for each of max and value of them lit. tone
  // is 'ice', 'health', 'magicka', 'stamina', 'warm' or 'loss', as a meter's.
  import Pips from '@lodestar/ui/Pips.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Pips' own apply when a prop is not given, so they cannot drift apart.
  let { value, max, tone, label } = $props();
</script>

<Pips {value} {max} {tone} {label} />
