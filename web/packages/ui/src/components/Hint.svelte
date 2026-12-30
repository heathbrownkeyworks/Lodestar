<script>
  // One line of the hint bar: what to press, and what it does. It shows the keyboard's keys, or the pad's
  // controls once the pad was the last thing used (<html data-ml-input>, which the host keeps).
  //   label    what it does
  //   keys     the keyboard's keys, as printed: ['W', 'S']
  //   pad      the pad's controls: ['A'], ['LB', 'RB'], ['dpad']
  //   device   'auto', or 'keys' or 'pad' to show one whatever was used last
  //   tone     '' or 'loss' (red label for theft actions)
  //   join     optional separator printed between consecutive keyboard caps (e.g. '+')
  //   onpick   the hint can be clicked
  import KeyCap from './KeyCap.svelte';

  let { label = '', keys = [], pad = [], device = 'auto', tone = '', join = '', onpick } = $props();
</script>

<svelte:element this={onpick ? 'button' : 'span'} class="hint {device}" class:live={!!onpick} class:tone-loss={tone === 'loss'} onclick={onpick} role={onpick ? 'button' : undefined}>
  {#if keys.length}<span class="caps kb">{#each keys as key, i}{#if join && i > 0}<span class="join">{join}</span>{/if}<KeyCap label={key} />{/each}</span>{/if}
  {#if pad.length}<span class="caps gp">{#each pad as control}<KeyCap label={control} pad />{/each}</span>{/if}
  {#if label}<span class="label">{label}</span>{/if}
</svelte:element>

<style>
  .hint {
    position: relative;
    display: inline-flex;
    align-items: center;
    margin: 0;
    padding: calc(var(--u) * 6) calc(var(--u) * 10);
    border: 0;
    font: inherit;
    font-size: var(--ls-text-small);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink-2);
    background: none;
    white-space: nowrap;
    transition: color var(--ls-t2) ease;
  }

  .live {
    cursor: pointer;
  }

  /* A warm light under a hint the pointer is on. */
  .live::after {
    content: '';
    position: absolute;
    top: calc(var(--u) * -4);
    right: 0;
    bottom: calc(var(--u) * -4);
    left: 0;
    background: radial-gradient(ellipse closest-side, rgba(var(--ls-gold-rgb), .26), rgba(var(--ls-gold-rgb), 0));
    opacity: 0;
    pointer-events: none;
    transition: opacity var(--ls-t2) ease;
  }

  .live:hover {
    color: var(--ls-ink);
  }

  .live:hover::after {
    opacity: 1;
  }

  /* Pressed: the key goes down onto its foot. */
  .live:active :global(.cap) {
    transform: translateY(calc(var(--u) * 2));
  }

  .caps {
    position: relative;
    display: flex;
    align-items: center;
  }

  .caps :global(.cap + .cap) {
    margin-left: calc(var(--u) * 5);
  }

  .join {
    margin: 0 calc(var(--u) * 5);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    color: var(--ls-mute);
  }

  .label {
    position: relative;
    margin-left: calc(var(--u) * 10);
  }

  .tone-loss .label {
    color: var(--ls-loss);
  }

  /* One of the two shows. */
  .gp,
  .keys .gp {
    display: none;
  }

  :global(html[data-ml-input='gamepad']) .auto .kb,
  .pad .kb {
    display: none;
  }

  :global(html[data-ml-input='gamepad']) .auto .gp,
  .pad .gp {
    display: flex;
  }
</style>
