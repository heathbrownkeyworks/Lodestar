<script>
  // A word or two that marks a row or a heading: New, Stolen, Equipped. A small plaque, rimmed and tinted in
  // its tone.
  //   tone   'plain' (gold), 'ice', 'warm', 'loss' or 'gain'
  //   icon   a line icon before the word
  //   art    or a painted one (Art.svelte)
  import Icon from './Icon.svelte';
  import Art from './Art.svelte';

  let { label = '', icon = '', art = '', tone = 'plain' } = $props();
</script>

<span class="tag {tone}">
  {#if art}<span class="art"><Art name={art} size={22} /></span>{:else if icon}<Icon name={icon} size={14} />{/if}
  <span class="label">{label}</span>
</span>

<style>
  .tag {
    --tone: var(--ls-gold-rgb);
    display: inline-flex;
    align-items: center;
    flex: none;
    height: calc(var(--u) * 24);
    padding: 0 calc(var(--u) * 9);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 3);
    box-sizing: border-box;
    font-size: calc(var(--u) * 12.5);
    font-weight: 600;
    letter-spacing: .1em;
    line-height: 1;
    text-transform: uppercase;
    white-space: nowrap;
    color: rgb(var(--tone));
    /* Light from above, the tone's tint, a dark face, and a rim that fades as it falls. */
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .13), rgba(255, 255, 255, 0) 55%) padding-box,
      linear-gradient(180deg, rgba(var(--tone), .3), rgba(var(--tone), .1)) padding-box,
      linear-gradient(#11141a, #11141a) padding-box,
      linear-gradient(180deg, rgb(var(--tone)), rgba(var(--tone), .35)) border-box;
    box-shadow: 0 0 calc(var(--u) * 10) calc(var(--u) * -3) rgba(var(--tone), .7);
    text-shadow: 0 1px 1px rgba(var(--ls-shadow-rgb), .7);
  }

  .plain {
    color: var(--ls-gold-ink);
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

  .tag :global(.icon) {
    margin-right: calc(var(--u) * 5);
  }

  .art {
    margin: 0 calc(var(--u) * 6) 0 calc(var(--u) * -4);
  }
</style>
