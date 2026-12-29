<svelte:options
  customElement={{
    tag: 'ls-slider',
    shadow: 'none',
    props: {
      value: { type: 'Number', reflect: true },
      min: { type: 'Number' },
      max: { type: 'Number' },
      step: { type: 'Number' },
      ticks: { type: 'Number' },
      selected: { type: 'Boolean' },
      disabled: { type: 'Boolean' },
      label: { type: 'String' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's Slider as <ls-slider>: attributes or properties in, a 'change' event out with { value }, and
  // nudge(-1 | 1) for a page's own keys.
  import Slider from '@lodestar/ui/Slider.svelte';
  import { early } from './early.js';

  // No defaults here: the inner Slider's own apply when a prop is not given, so they cannot drift apart.
  let { value, min, max, step, ticks, selected, disabled, label } = $props();
  const host = $host();
  let inner;

  export function nudge(by) {
    inner?.nudge(by);
  }

  // The slider's root takes focus (the inner component leaves it out of the tab order, for Lodestar's own pages)
  // and handles Left and Right itself; Up and Down stay with the page. A disabled one takes no focus and leaves
  // every key to the page.
  $effect(() => {
    host.querySelector('[role=slider]')?.setAttribute('tabindex', disabled ? '-1' : '0');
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

<Slider bind:this={inner} {value} {min} {max} {step} {ticks} {selected} {disabled} {label} onchange={changed} />
