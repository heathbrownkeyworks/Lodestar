<svelte:options
  customElement={{
    tag: 'ls-button',
    shadow: 'none',
    props: {
      label: { type: 'String' },
      icon: { type: 'String' },
      art: { type: 'String' },
      kind: { type: 'String' },
      selected: { type: 'Boolean' },
      disabled: { type: 'Boolean' },
      show: { type: 'String' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Button as <ls-button>. Events: 'pick' when it is clicked, or Enter or Space is pressed on it while
  // it has focus, and 'enter' when the pointer comes onto it, for a page that has the mouse choose.
  import Button from '@lodestar/ui/Button.svelte';
  import { early } from './early.js';
  import { pressKeys } from './press.js';

  // No defaults here: the inner Button's own apply when a prop is not given, so they cannot drift apart.
  let { label, icon, art, kind, selected, disabled, show } = $props();
  const host = $host();

  $effect(() => pressKeys(host, (event) => event.target.closest?.('button')));

  function raise(name) {
    host.dispatchEvent(new CustomEvent(name, { detail: {}, bubbles: true }));
  }
</script>

<Button {label} {icon} {art} {kind} {selected} {disabled} {show} onpick={() => raise('pick')} onenter={() => raise('enter')} />
