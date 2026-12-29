<svelte:options
  customElement={{
    tag: 'ls-toggle',
    shadow: 'none',
    props: {
      checked: { type: 'Boolean', reflect: true },
      selected: { type: 'Boolean' },
      disabled: { type: 'Boolean' },
      label: { type: 'String' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Toggle as <ls-toggle>: attributes or properties in, a 'change' event out with { checked }, and
  // flip() for a page's own keys.
  import Toggle from '@lodestar/ui/Toggle.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Toggle's own apply when a prop is not given, so they cannot drift apart.
  let { checked, selected, disabled, label } = $props();
  const host = $host();
  let inner;

  export function flip() {
    inner?.flip();
  }

  // A page that moves real focus (Tab, Magelight's pad) lands on the button, which handles its own keys: the key
  // flips it and is kept from the page. Some browsers also click a button on the key-up of Space, so that is
  // stopped too, or one press would flip twice.
  $effect(() => {
    const down = (event) => {
      if ((event.key !== 'Enter' && event.key !== ' ') || !event.target.closest?.('[role=switch]')) return;
      event.preventDefault();
      event.stopPropagation();
      if (!event.repeat) inner?.flip();
    };
    const up = (event) => {
      if (event.key === ' ' && event.target.closest?.('[role=switch]')) event.preventDefault();
    };
    host.addEventListener('keydown', down);
    host.addEventListener('keyup', up);
    return () => {
      host.removeEventListener('keydown', down);
      host.removeEventListener('keyup', up);
    };
  });

  function changed(value) {
    checked = value;
    host.dispatchEvent(new CustomEvent('change', { detail: { checked: value }, bubbles: true }));
  }
</script>

<Toggle bind:this={inner} {checked} {selected} {disabled} {label} onchange={changed} />
