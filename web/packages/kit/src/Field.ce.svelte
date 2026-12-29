<svelte:options
  customElement={{
    tag: 'ls-field',
    shadow: 'none',
    props: {
      label: { type: 'String' },
      note: { type: 'String' },
      art: { type: 'String' },
      selected: { type: 'Boolean' },
      disabled: { type: 'Boolean' },
    },
    extend: holder,
  }}
/>

<script>
  // Lodestar's Field as <ls-field>: a setting's name at the left, and at the right whatever the page writes inside
  // it, its control. An 'enter' event on every move of the pointer over it, for a page that has the mouse choose.
  import Field from '@lodestar/ui/Field.svelte';
  import { holder, placeContent, takeContent } from './content.js';

  // No defaults here: the inner Field's own apply when a prop is not given, so they cannot drift apart.
  let { label, note, art, selected, disabled } = $props();
  const host = $host();
  takeContent(host);
  let body = $state();

  $effect(() => placeContent(host, body));

  function entered() {
    host.dispatchEvent(new CustomEvent('enter', { detail: {}, bubbles: true }));
  }
</script>

<Field {label} {note} {art} {selected} {disabled} onenter={entered}>
  <div class="ls-content" data-part="content" bind:this={body}></div>
</Field>
