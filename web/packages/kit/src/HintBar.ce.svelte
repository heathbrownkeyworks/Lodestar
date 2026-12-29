<svelte:options
  customElement={{
    tag: 'ls-hint-bar',
    shadow: 'none',
    props: {
      hints: { type: 'Array' },
      keys: { type: 'Object' },
      device: { type: 'String' },
      stats: { type: 'Array' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's HintBar as <ls-hint-bar>: what each key does here, at the foot of a page. hints are as HintBar's:
  // [{ action, label }], action a menu action ('accept', 'cancel', 'up'...) or several, and a hint may give its
  // own keys: ['F5'] or pad: ['LT']. A hint with live: true can be clicked, and raises 'pick' { index, hint }
  // (the page's own entry). keys are the keyboard keys bound to each action, { accept: ['KeyE'] }, over the
  // game's own menu keys, which stand for any action the page leaves out: a page has no menu shell to send the
  // player's. stats are [{ art, text }] at the left end.
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import { defaultKeys } from '@lodestar/ui';
  import { early } from './early.js';
  import { pressKeys } from './press.js';

  // No defaults here: the inner HintBar's own apply when a prop is not given, so they cannot drift apart. keys
  // has the game's, which HintBar does not (its page's menu shell gives them).
  let { hints, keys, device, stats } = $props();
  const host = $host();

  const bound = $derived({ ...defaultKeys, ...keys });
  const lines = $derived(hints?.map((hint, index) => (hint.live ? { ...hint, onpick: () => picked(index) } : hint)));

  $effect(() => pressKeys(host, (event) => event.target.closest?.('button')));

  function picked(index) {
    host.dispatchEvent(new CustomEvent('pick', { detail: { index, hint: hints[index] }, bubbles: true }));
  }
</script>

<HintBar hints={lines} {bound} {device} {stats} />
