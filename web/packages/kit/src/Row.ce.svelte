<svelte:options
  customElement={{
    tag: 'ls-row',
    shadow: 'none',
    props: {
      label: { type: 'String' },
      sub: { type: 'String' },
      value: { type: 'String' },
      icon: { type: 'String' },
      art: { type: 'String' },
      artSize: { type: 'Number', attribute: 'art-size' },
      mark: { type: 'String' },
      note: { type: 'String' },
      selected: { type: 'Boolean' },
      dim: { type: 'Boolean' },
      read: { type: 'Boolean' },
      equipped: { type: 'Boolean' },
      tone: { type: 'String' },
      badges: { type: 'Array' },
      stats: { type: 'Array' },
      find: { type: 'String' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's list Row as <ls-row>. Badges and stats are lists: JSON in the attribute, or arrays as properties.
  import Row from '@lodestar/ui/Row.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Row's own apply when a prop is not given, so they cannot drift apart.
  let { label, sub, value, icon, art, artSize, mark, note, selected, dim, read, equipped, tone, badges, stats, find } = $props();
</script>

<Row {label} {sub} {value} {icon} {art} {artSize} {mark} {note} {selected} {dim} {read} {equipped} {tone} {badges} {stats} {find} />
