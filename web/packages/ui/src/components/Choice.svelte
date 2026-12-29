<script>
  // One of a few named values, stepped through with left and right. The marks under it show how many there
  // are and which this is. The keys and the pad are the page's, which calls choice.nudge(-1) or nudge(1).
  //   options    ['Low', 'High'] or [{ value, label }]
  //   value      the chosen option's value (bind it)
  //   selected   the keys or the pad are on it
  //   onchange   (value): it changed
  import Icon from './Icon.svelte';

  let { options = [], value = $bindable(), selected = false, disabled = false, onchange, label = '' } = $props();

  const all = $derived(options.map((option) => (typeof option === 'object' ? option : { value: option, label: String(option) })));
  const at = $derived(Math.max(0, all.findIndex((option) => option.value === value)));

  export function nudge(by) {
    const next = at + by;
    if (disabled || next < 0 || next >= all.length) return;
    value = all[next].value;
    onchange?.(value);
  }
</script>

<div class="choice" class:selected class:disabled role="group" aria-label={label}>
  <button class="step" aria-label="Previous" disabled={disabled || at === 0} onclick={() => nudge(-1)}><Icon name="left" size={18} /></button>
  <div class="middle">
    {#key at}<div class="value">{all[at]?.label ?? ''}</div>{/key}
    <div class="pips">{#each all as _, pip}<span class:lit={pip === at}></span>{/each}</div>
  </div>
  <button class="step" aria-label="Next" disabled={disabled || at === all.length - 1} onclick={() => nudge(1)}><Icon name="right" size={18} /></button>
</div>

<style>
  .choice {
    display: inline-flex;
    align-items: center;
    width: calc(var(--u) * 300);
    box-sizing: border-box;
  }

  /* A step either way: a small tile of dark stone in a gold rim, as a key is. */
  .step {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 30);
    height: calc(var(--u) * 30);
    margin: 0;
    padding: 0;
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 4);
    box-sizing: border-box;
    color: var(--ls-gold-lit);
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .15), rgba(255, 255, 255, 0) 52%) padding-box,
      linear-gradient(180deg, #262b33, #11141a) padding-box,
      var(--ls-gold) border-box;
    cursor: pointer;
    transition: color var(--ls-t2) ease, transform var(--ls-t2) var(--ls-ease-spring);
  }

  .step:hover:enabled,
  .selected .step:enabled {
    color: var(--ls-ink);
  }

  .step:active:enabled {
    transform: scale(.86);
  }

  .step:disabled {
    opacity: .3;
    cursor: default;
  }

  .middle {
    flex: 1;
    min-width: 0;
    text-align: center;
  }

  .value {
    overflow: hidden;
    font-size: var(--ls-text-small);
    font-weight: 500;
    line-height: calc(var(--u) * 24);
    color: var(--ls-ink-2);
    white-space: nowrap;
    text-overflow: ellipsis;
    animation: ls-fade var(--ls-t2) ease both;
  }

  .selected .value {
    color: var(--ls-ink);
  }

  /* One small diamond for each value; the lit one is the lodestar's mark. */
  .pips {
    display: flex;
    align-items: center;
    justify-content: center;
    height: calc(var(--u) * 9);
    margin-top: 1px;
  }

  .pips span {
    width: calc(var(--u) * 5);
    height: calc(var(--u) * 5);
    margin: 0 calc(var(--u) * 4.5);
    background: rgba(var(--ls-gold-rgb), .38);
    transform: rotate(45deg);
    transition: transform var(--ls-t2) var(--ls-ease-spring);
  }

  .pips .lit {
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 9) rgb(var(--ls-stone-turquoise-rgb)), 0 0 calc(var(--u) * 3) rgba(255, 255, 255, .8);
    transform: rotate(45deg) scale(1.35);
  }

  .disabled {
    opacity: .45;
  }
</style>
