<svelte:options
  customElement={{
    tag: 'ls-chip',
    shadow: 'none',
    props: {
      label: { type: 'String' },
      icon: { type: 'String' },
      tone: { type: 'String' },
      selected: { type: 'Boolean' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Chip as <ls-chip>: one of a set of small things laid side by side, a follower's perks. tone is
  // 'plain', 'ice', 'warm', 'loss' or 'gain', as a tag's.
  import Chip from '@lodestar/ui/Chip.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Chip's own apply when a prop is not given, so they cannot drift apart.
  let { label, icon, tone, selected } = $props();
</script>

<Chip {label} {icon} {tone} {selected} />
