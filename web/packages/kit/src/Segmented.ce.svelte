<svelte:options
  customElement={{
    tag: 'ls-segmented',
    shadow: 'none',
    props: {
      options: { type: 'Array' },
      value: { type: 'String', reflect: true },
      selected: { type: 'Boolean' },
      disabled: { type: 'Boolean' },
      label: { type: 'String' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Segmented as <ls-segmented>: one of a few values, all in sight. options are labels or
  // { value, label }, JSON in the attribute; a value set by the attribute is text, so options whose values are
  // numbers take it as a property. A 'change' event out with { value }, and nudge(-1 | 1) for a page's own keys.
  import Segmented from '@lodestar/ui/Segmented.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Segmented's own apply when a prop is not given, so they cannot drift apart.
  let { options, value, selected, disabled, label } = $props();
  const host = $host();
  let inner;

  export function nudge(by) {
    inner?.nudge(by);
  }

  // The whole control is one stop for Tab: its group takes focus and its parts, which the mouse still clicks, do
  // not. A disabled one takes none. While focused, Left and Right step it and stay out of the page; Up and Down
  // are the page's.
  $effect(() => {
    host.querySelector('[role=radiogroup]')?.setAttribute('tabindex', disabled ? '-1' : '0');
    options;
    for (const part of host.querySelectorAll('[role=radiogroup] > button')) part.tabIndex = -1;
  });

  $effect(() => {
    const down = (event) => {
      if (disabled || (event.key !== 'ArrowLeft' && event.key !== 'ArrowRight')) return;
      event.preventDefault();
      event.stopPropagation();
      inner?.nudge(event.key === 'ArrowLeft' ? -1 : 1);
    };
    host.addEventListener('keydown', down);
    return () => host.removeEventListener('keydown', down);
  });

  function changed(next) {
    value = next;
    host.dispatchEvent(new CustomEvent('change', { detail: { value: next }, bubbles: true }));
  }
</script>

<Segmented bind:this={inner} {options} {value} {selected} {disabled} {label} onchange={changed} />
