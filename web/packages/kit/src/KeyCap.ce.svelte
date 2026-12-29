<svelte:options
  customElement={{
    tag: 'ls-key-cap',
    shadow: 'none',
    props: {
      label: { type: 'String' },
      pad: { type: 'Boolean' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's KeyCap as <ls-key-cap>: a key as printed ('E', 'Tab'), or with pad a control of the pad ('A',
  // 'LB', 'dpad').
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import { early } from './early.js';

  // No defaults here: the inner KeyCap's own apply when a prop is not given, so they cannot drift apart.
  let { label, pad } = $props();
</script>

<KeyCap {label} {pad} />
