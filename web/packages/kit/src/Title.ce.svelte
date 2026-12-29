<svelte:options
  customElement={{
    tag: 'ls-title',
    shadow: 'none',
    props: {
      name: { type: 'String' },
      art: { type: 'String' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Title as <ls-title>: a whole-screen menu's name. Title's own prop is name, not title, so the kit's
  // heading rule does not come into it.
  import Title from '@lodestar/ui/Title.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Title's own apply when a prop is not given, so they cannot drift apart.
  let { name, art } = $props();
</script>

<Title {name} {art} />
