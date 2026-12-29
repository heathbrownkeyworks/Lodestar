<script>
  // The name of the place the player has come to. The plugin sends "<number>|<name>" on 'place', and an empty
  // text when it hides the view. The page shows the name for a moment and sends the number back on 'idle';
  // the number lets the plugin tell a name that ran its time from one replaced by a newer name.
  // Drawn with the shared Banner in its plainest form: the name and the marked rule under it.
  import { onMount } from 'svelte';
  import { bridge, connectCore } from '@lodestar/ui';
  import Banner from '@lodestar/ui/Banner.svelte';

  const HOLD_MS = 4000;
  const LEAVE_MS = 300; // the end of that time, in which the name fades

  let name = $state('');
  let seq = $state('');
  let leaving = $state(false);
  let timers = [];

  bridge.onRaw('place', (raw) => {
    const bar = raw.indexOf('|');
    const nextName = raw.slice(bar + 1);
    const number = raw.slice(0, bar);
    if (nextName && name && number === seq) return;
    timers.forEach(clearTimeout);
    timers = [];
    name = nextName;
    leaving = false;
    if (!name) return;

    seq = number;
    timers.push(
      setTimeout(() => (leaving = true), HOLD_MS - LEAVE_MS),
      setTimeout(() => {
        name = '';
        bridge.send('idle', number);
      }, HOLD_MS),
    );
  });

  onMount(() => connectCore());
</script>

{#if name}
  {#key seq}
    <div class="stage" class:leaving><Banner title={name} /></div>
  {/key}
{/if}

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* Every length is in units of a 1080-line screen: where the name stands and how wide it may run in full
     units (--uf), the name itself at the UI scale (--u). Under the compass and the target bar (which ends near
     160), above where a banner goes. */
  .stage {
    position: fixed;
    top: calc(var(--uf) * 172);
    left: 0;
    display: flex;
    justify-content: center;
    width: 100%;
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    -webkit-font-smoothing: antialiased;
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) backwards;
  }

  .stage.leaving {
    animation: ls-fade-out .3s ease forwards;
  }

  /* A long name wraps inside the banner, and a word longer than the line is broken. */
  .stage :global(.banner) {
    max-width: calc(var(--uf) * 1400);
    overflow-wrap: break-word;
    word-wrap: break-word;
  }

  .stage :global(.banner > div) {
    max-width: 100%;
  }
</style>
