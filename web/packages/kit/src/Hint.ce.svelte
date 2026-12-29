<svelte:options
  customElement={{
    tag: 'ls-hint',
    shadow: 'none',
    props: {
      action: { type: 'String' },
      label: { type: 'String' },
      keys: { type: 'Object' },
      pad: { type: 'Array' },
      device: { type: 'String' },
      live: { type: 'Boolean' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Hint as <ls-hint>: one key and what it does, as a hint in <ls-hint-bar> is. action is a menu
  // action ('accept'), or several as a property (['up', 'down']), and the keys printed are those bound to it:
  // keys is { action: key codes } over the game's own menu keys, as the bar's is. keys may instead be the keys to
  // print, ['F5'], and pad the pad's controls, ['LT']. live makes it a button that raises 'pick'.
  import Hint from '@lodestar/ui/Hint.svelte';
  import { capsOf } from '@lodestar/ui/HintBar.svelte';
  import { defaultKeys } from '@lodestar/ui';
  import { early } from './early.js';
  import { pressKeys } from './press.js';

  // No defaults here: the inner Hint's own apply when a prop is not given, so they cannot drift apart.
  let { action, label, keys, pad, device, live } = $props();
  const host = $host();

  const printed = $derived(Array.isArray(keys) ? keys : undefined);
  const caps = $derived(capsOf({ action, keys: printed, pad }, { ...defaultKeys, ...(printed ? {} : keys) }));

  $effect(() => pressKeys(host, (event) => event.target.closest?.('button')));

  function picked() {
    host.dispatchEvent(new CustomEvent('pick', { detail: {}, bubbles: true }));
  }
</script>

<Hint {label} keys={caps.keys} pad={caps.pad} {device} onpick={live ? picked : undefined} />
