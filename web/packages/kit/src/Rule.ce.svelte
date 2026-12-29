<svelte:options
  customElement={{
    tag: 'ls-rule',
    shadow: 'none',
    props: {
      mark: { type: 'Boolean' },
      soft: { type: 'Boolean' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Rule as <ls-rule>: a line that fades out at both ends, with the lodestar's diamond at its middle
  // when marked.
  import Rule from '@lodestar/ui/Rule.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Rule's own apply when a prop is not given, so they cannot drift apart.
  let { mark, soft } = $props();
</script>

<Rule {mark} {soft} />
