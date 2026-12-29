<svelte:options
  customElement={{
    tag: 'ls-ring-gauge',
    shadow: 'none',
    props: {
      value: { type: 'Number' },
      max: { type: 'Number' },
      label: { type: 'String' },
      text: { type: 'String' },
      tone: { type: 'String' },
      size: { type: 'Number' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's RingGauge as <ls-ring-gauge>: how much of something there is, as a ring. text is the amount in
  // words at its middle and label what it measures, under it; tone is 'ice', 'health', 'magicka', 'stamina',
  // 'warm' or 'loss', as a meter's; size is the ring's width in screen units.
  import RingGauge from '@lodestar/ui/RingGauge.svelte';
  import { early } from './early.js';

  // No defaults here: the inner RingGauge's own apply when a prop is not given, so they cannot drift apart.
  let { value, max, label, text, tone, size } = $props();
</script>

<RingGauge {value} {max} {label} {text} {tone} {size} />
