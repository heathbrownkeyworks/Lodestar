<svelte:options
  customElement={{
    tag: 'ls-scroll-area',
    shadow: 'none',
    props: {
      step: { type: 'Number' },
    },
    extend: holder,
  }}
/>

<script>
  // Lodestar's ScrollArea as <ls-scroll-area>: what the page writes inside it, in a window of the height the page
  // gives it, scrolled by the wheel and its own bar. el.body takes more later. For a page's own keys:
  // scroll(1 | -1) moves it a step and is true when it moved, scrolls() is true while the text is longer than
  // its window, and toTop() goes back to the start.
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import { holder, placeContent, takeContent } from './content.js';

  // No defaults here: the inner ScrollArea's own apply when a prop is not given, so they cannot drift apart.
  let { step } = $props();
  const host = $host();
  takeContent(host);
  let body = $state();
  let inner;

  $effect(() => placeContent(host, body));

  export function scroll(by) {
    return inner?.scroll(by) ?? false;
  }

  export function scrolls() {
    return inner?.scrolls() ?? false;
  }

  export function toTop() {
    inner?.toTop();
  }
</script>

<ScrollArea bind:this={inner} {step}>
  <div class="ls-content" data-part="content" bind:this={body}></div>
</ScrollArea>
