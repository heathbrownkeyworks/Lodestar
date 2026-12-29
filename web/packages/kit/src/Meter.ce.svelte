<svelte:options
  customElement={{
    tag: 'ls-meter',
    shadow: 'none',
    props: {
      value: { type: 'Number' },
      max: { type: 'Number' },
      tone: { type: 'String' },
      label: { type: 'String' },
      text: { type: 'String' },
      art: { type: 'String' },
      centered: { type: 'Boolean' },
      was: { type: 'Number' },
      end: { type: 'Boolean' },
      slim: { type: 'Boolean' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Meter as <ls-meter>: how much of something there is, of how much. tone is 'ice', 'health',
  // 'magicka', 'stamina', 'warm' or 'loss'; was, the value a moment ago, leaves the part just lost paler behind.
  import Meter from '@lodestar/ui/Meter.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Meter's own apply when a prop is not given, so they cannot drift apart.
  let { value, max, tone, label, text, art, centered, was, end, slim } = $props();
</script>

<Meter {value} {max} {tone} {label} {text} {art} {centered} {was} {end} {slim} />
