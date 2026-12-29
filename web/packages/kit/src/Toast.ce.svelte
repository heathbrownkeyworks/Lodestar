<svelte:options
  customElement={{
    tag: 'ls-toast',
    shadow: 'none',
    props: {
      text: { type: 'String' },
      tone: { type: 'String' },
      // On unless "false" (flag.js). Once it has closed by itself the attribute says "false", so a toast taken off
      // the page and put back stays closed.
      open: { type: 'String', reflect: true },
      duration: { type: 'Number' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Toast as <ls-toast>: a line over the foot of the page that goes again by itself. tone is 'plain',
  // 'gain' or 'loss'; duration is in milliseconds. It is up as it is added to the page; once its time has run out
  // it closes, el.open is false, and a 'close' event is raised. el.open = true shows it again.
  import Toast from '@lodestar/ui/Toast.svelte';
  import { early } from './early.js';
  import { flag } from './flag.js';

  // No defaults here: the inner Toast's own apply when a prop is not given, so they cannot drift apart.
  let { text, tone, open, duration } = $props();
  const host = $host();

  function closed() {
    open = false;
    host.dispatchEvent(new CustomEvent('close', { detail: {}, bubbles: true }));
  }
</script>

<Toast {text} {tone} open={flag(open)} {duration} onclose={closed} />
