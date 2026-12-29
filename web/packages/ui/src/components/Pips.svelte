<script>
  // A count out of a few, as marks: followers in the party out of the most there may be, charges left. One small
  // diamond for each of max; the first value of them are lit in the tone, the rest are dull silver.
  //   value, max   how many are lit, of how many
  //   tone         'ice', 'health', 'magicka', 'stamina', 'warm' or 'loss', as Meter's
  //   label        what it counts, for the reader of the page (it is not drawn)
  let { value = 0, max = 5, tone = 'ice', label = '' } = $props();

  const count = $derived(Math.max(0, Math.floor(max) || 0));
  const lit = $derived(Math.min(count, Math.max(0, Math.round(value) || 0)));
</script>

<span class="pips {tone}" role="meter" aria-label={label || undefined} aria-valuemin="0" aria-valuemax={count} aria-valuenow={lit}>
  {#each { length: count } as _, at}<span class="pip" data-part="pip" class:lit={at < lit}></span>{/each}
</span>

<style>
  .pips {
    --tone: var(--ls-ice-rgb);
    display: inline-flex;
    align-items: center;
    height: calc(var(--u) * 16);
  }

  .health {
    --tone: var(--ls-stone-ruby-rgb);
  }

  .magicka {
    --tone: var(--ls-stone-sapphire-rgb);
  }

  .stamina {
    --tone: var(--ls-stone-emerald-rgb);
  }

  .warm {
    --tone: var(--ls-gold-rgb);
  }

  .loss {
    --tone: var(--ls-loss-rgb);
  }

  .pip {
    flex: none;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin: 0 calc(var(--u) * 4);
    background: rgba(var(--ls-gold-rgb), .26);
    transform: rotate(45deg);
    transition: transform var(--ls-t2) var(--ls-ease-spring);
  }

  .pip:first-child {
    margin-left: calc(var(--u) * 2);
  }

  .pip:last-child {
    margin-right: calc(var(--u) * 2);
  }

  /* Lit: the tone, white at its heart, glowing round it. */
  .pip.lit {
    background: linear-gradient(135deg, #ffffff, rgb(var(--tone)) 60%);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--tone), .9);
    transform: rotate(45deg) scale(1.2);
  }
</style>
