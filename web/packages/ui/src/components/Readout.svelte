<script>
  // A small fact on the HUD with no bar to it: the arrows left, a favour owed.
  //   art     a painted icon (Art.svelte)
  //   text    what it is
  //   count   how many, in gold after it
  import Art from './Art.svelte';

  let { art = '', text = '', count = '' } = $props();
</script>

<span class="readout">
  {#if art}<span class="art"><Art name={art} size={32} glow /></span>{/if}
  <span class="text">{text}</span>
  {#if count !== ''}<span class="count">{count}</span>{/if}
</span>

<style>
  .readout {
    display: inline-flex;
    align-items: center;
    font-size: calc(var(--u) * 18);
    font-weight: 500;
    white-space: nowrap;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .art {
    margin-right: calc(var(--u) * 8);
  }

  .count {
    margin-left: calc(var(--u) * 10);
    color: var(--ls-gold-lit);
  }
</style>
