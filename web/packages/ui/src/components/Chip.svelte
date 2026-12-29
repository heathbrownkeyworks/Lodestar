<script>
  // One of a set of small things laid side by side: a follower's perks, the traits of a thing. A rounded
  // stone, rimmed and tinted in its tone, in the words' own case (a Tag is a mark in capitals; a chip is a name).
  //   label      its words
  //   icon       a line icon before them
  //   tone       'plain' (silver), 'ice', 'warm', 'loss' or 'gain', as Tag's
  //   selected   the keys or the pad are on it
  import Icon from './Icon.svelte';

  let { label = '', icon = '', tone = 'plain', selected = false } = $props();
</script>

<span class="chip {tone}" data-part="frame" class:selected>
  {#if icon}<Icon name={icon} size={15} />{/if}
  <span class="label" data-part="label">{label}</span>
</span>

<style>
  .chip {
    --tone: var(--ls-gold-rgb);
    display: inline-flex;
    align-items: center;
    flex: none;
    height: calc(var(--u) * 30);
    padding: 0 calc(var(--u) * 13);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 15);
    box-sizing: border-box;
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track);
    line-height: 1;
    white-space: nowrap;
    color: var(--ls-ink-2);
    /* Light from above, a faint wash of the tone, a dark face, and a rim of the tone that fades as it falls. */
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .1), rgba(255, 255, 255, 0) 55%) padding-box,
      linear-gradient(180deg, rgba(var(--tone), .16), rgba(var(--tone), .05)) padding-box,
      linear-gradient(#11141a, #11141a) padding-box,
      linear-gradient(180deg, rgba(var(--tone), .7), rgba(var(--tone), .2)) border-box;
    transition: color var(--ls-t2) ease, box-shadow var(--ls-t2) ease;
  }

  .ice {
    --tone: var(--ls-ice-rgb);
  }

  .warm {
    --tone: var(--ls-stone-amber-rgb);
  }

  .loss {
    --tone: var(--ls-loss-rgb);
  }

  .gain {
    --tone: 127, 220, 192;
  }

  .chip :global(.icon) {
    margin-right: calc(var(--u) * 6);
    color: rgb(var(--tone));
  }

  .selected {
    color: var(--ls-ink);
    box-shadow: var(--ls-ring);
  }
</style>
