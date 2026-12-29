<svelte:options
  customElement={{
    tag: 'ls-empty',
    shadow: 'none',
    props: {
      icon: { type: 'String' },
      art: { type: 'String' },
      heading: { type: 'String' },
      note: { type: 'String' },
    },
    extend: holder,
  }}
/>

<script>
  // Lodestar's Empty as <ls-empty>: what a list or a panel shows when it has nothing. Its title is the heading
  // attribute, as title on any element is the browser's own tooltip. What the page writes inside it (a button,
  // when there is something to do about it) stands under the words; el.body takes it later.
  import Empty from '@lodestar/ui/Empty.svelte';
  import { holder, placeContent, takeContent } from './content.js';

  // No defaults here: the inner Empty's own apply when a prop is not given, so they cannot drift apart.
  let { icon, art, heading, note } = $props();
  const host = $host();
  takeContent(host);
  let body = $state();

  // Empty leaves room under its words only for something there, so its content box is drawn only while it holds
  // something. The box el.body is is watched: the page adding to it draws the box, and emptying it takes the box
  // away. Each time the box is drawn the content moves into it first, and only then is it watched.
  let filled = $state(false);
  $effect(() => {
    placeContent(host, body);
    const box = host.body;
    filled = box.hasChildNodes();
    const watch = new MutationObserver(() => (filled = box.hasChildNodes()));
    watch.observe(box, { childList: true });
    return () => watch.disconnect();
  });
</script>

{#snippet more()}<div class="ls-content" data-part="content" bind:this={body}></div>{/snippet}

<Empty {icon} {art} title={heading} {note} children={filled ? more : undefined} />
