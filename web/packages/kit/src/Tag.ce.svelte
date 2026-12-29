<svelte:options
  customElement={{
    tag: 'ls-tag',
    shadow: 'none',
    props: {
      label: { type: 'String' },
      icon: { type: 'String' },
      art: { type: 'String' },
      tone: { type: 'String' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Tag as <ls-tag>: a word or two that marks a row or a heading. tone is 'plain', 'ice', 'warm',
  // 'loss' or 'gain'.
  import Tag from '@lodestar/ui/Tag.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Tag's own apply when a prop is not given, so they cannot drift apart.
  let { label, icon, art, tone } = $props();
</script>

<Tag {label} {icon} {art} {tone} />
