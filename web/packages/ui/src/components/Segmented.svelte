<script>
  // One of a few values, all of them in sight at once: a follower's order, a distance. A dark groove in a
  // silver rim, cut into one part for each; the chosen part stands lit, with a lit line under its word. The
  // keys and the pad are the page's, which calls segmented.nudge(-1) or nudge(1).
  //   options    ['Close', 'Far'] or [{ value, label }]
  //   value      the chosen option's value (bind it)
  //   selected   the keys or the pad are on it
  //   onchange   (value): it changed
  let { options = [], value = $bindable(), selected = false, disabled = false, onchange, label = '' } = $props();

  const all = $derived(options.map((option) => (typeof option === 'object' ? option : { value: option, label: String(option) })));
  const at = $derived(all.findIndex((option) => option.value === value));

  function choose(index) {
    if (disabled || index < 0 || index >= all.length || index === at) return;
    value = all[index].value;
    onchange?.(value);
  }

  // From nothing chosen, a step either way goes to the first.
  export function nudge(by) {
    choose(at < 0 ? 0 : at + by);
  }
</script>

<div class="segmented" data-part="frame" class:selected class:disabled role="radiogroup" aria-label={label} aria-disabled={disabled}>
  {#each all as option, index}
    <button class="part" data-part="segment" class:on={index === at} role="radio" aria-checked={index === at} {disabled} onclick={() => choose(index)}>
      <span class="word" data-part="word">{option.label}</span>
    </button>
  {/each}
</div>

<style>
  .segmented {
    display: inline-flex;
    align-items: stretch;
    height: var(--ls-control-height);
    padding: calc(var(--u) * 3);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 4);
    box-sizing: border-box;
    /* Light from above, a dark face, and a silver rim that fades as it falls. */
    background:
      var(--ls-toplight) padding-box,
      linear-gradient(#11141a, #11141a) padding-box,
      linear-gradient(180deg, rgba(var(--ls-gold-rgb), .55), rgba(var(--ls-gold-rgb), .18)) border-box;
    transition: box-shadow var(--ls-t2) ease;
  }

  .selected {
    box-shadow: var(--ls-ring);
  }

  .part {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    min-width: calc(var(--u) * 96);
    margin: 0;
    padding: 0 calc(var(--u) * 18);
    border: 0;
    border-radius: calc(var(--u) * 2);
    font: inherit;
    font-size: var(--ls-text-small);
    font-weight: 500;
    letter-spacing: var(--ls-track);
    color: var(--ls-mute);
    background: none;
    cursor: pointer;
    white-space: nowrap;
    transition: color var(--ls-t2) ease;
  }

  /* A hairline between one part and the next. */
  .part + .part::after {
    content: '';
    position: absolute;
    top: 22%;
    bottom: 22%;
    left: 0;
    width: 1px;
    background: var(--ls-hairline);
  }

  /* The chosen part's light: a wash rising from its foot, and a lit line under its word. Both fade in. */
  .part::before {
    content: '';
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    border-radius: inherit;
    background:
      var(--ls-gradient-flat) center bottom / 56% 2px no-repeat,
      radial-gradient(ellipse 80% 100% at 50% 100%, rgba(var(--ls-ice-rgb), .22), rgba(var(--ls-ice-rgb), 0)),
      linear-gradient(0deg, rgba(255, 255, 255, .1), rgba(255, 255, 255, .03));
    opacity: 0;
    transition: opacity var(--ls-t3) ease;
  }

  .part:hover:enabled {
    color: var(--ls-ink-2);
  }

  .part.on {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-ice-rgb), .55);
  }

  .part.on::before {
    opacity: 1;
  }

  /* The hairlines either side of the chosen part give way to its light. */
  .part.on + .part::after,
  .part + .part.on::after {
    opacity: 0;
  }

  .word {
    position: relative;
  }

  .part:active:enabled .word {
    transform: translateY(1px);
  }

  .disabled {
    opacity: .45;
  }

  .part:disabled {
    cursor: default;
  }
</style>
