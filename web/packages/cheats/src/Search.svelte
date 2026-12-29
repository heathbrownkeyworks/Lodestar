<script>
  // Item Search's box: a line of text (TextEntry.svelte), the last search in it and selected, so the first key
  // typed replaces it. Enter (the pad's A) searches, which is the page's: it hears accept. F1 pastes the
  // clipboard into it. Typing needs the keyboard: while the pad is in hand the box says so, and A searches for
  // what is already in it.
  // The page keeps it while the menu is up, hidden under the screens after it: a text field taken away while it
  // has the keys leaves them with no one in Chromium (it takes them back as it goes), so it is hidden instead,
  // and given the keys again with focus() when its screen is up again.
  //   text       what is in the box (bind it)
  //   most       the longest text it takes
  //   status     '' , 'searching' while the answer is awaited, or 'none' when nothing was found
  //   searched   the text that found nothing, for 'none'
  //   onpaste    F1 was pressed in the box
  //   onback     Tab was pressed in the box: the field would otherwise hand the keys on
  //   ontype     the player changed the text
  import Panel from '@lodestar/ui/Panel.svelte';
  import TextEntry from '@lodestar/ui/TextEntry.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import { padLabel } from '@lodestar/ui';

  let { text = $bindable(''), most = 0, status = '', searched = '', onpaste, onback, ontype } = $props();

  let field = $state();

  let root = $state();

  export function focus() {
    field?.focus();
  }

  // Hidden, it lets the keys go at once: the browser would take them from a hidden field only on its next
  // frame. It is hidden first, so the field cannot take them back.
  export function release() {
    root?.querySelector('input')?.blur();
  }

  function onKey(event) {
    if (event.code === 'F1') {
      event.preventDefault();
      if (!event.repeat) onpaste?.();
    } else if (event.code === 'Tab') {
      event.preventDefault();
      if (!event.repeat) onback?.();
    }
  }
</script>

<div class="search" bind:this={root}>
<Panel art="search" kicker="Cheat Menu" title="Item Search">
  <div class="lead">Item names and plugin file names</div>
  <div class="field">
    <TextEntry bind:this={field} bind:value={text} label="Search" {most} select oninput={() => ontype?.()} onkey={onKey} />
  </div>
  <div class="status" role="status">
    {#if status === 'searching'}
      <span class="searching">Searching...</span>
    {:else if status === 'none'}
      <span class="none">Nothing found for “{searched}”.</span>
    {/if}
  </div>
  <div class="notes">
    <span class="keys">
      <KeyCap label="Enter" /><span class="word">searches</span><span class="dot"></span><KeyCap label="F1" /><span class="word">pastes the clipboard</span>
    </span>
    <span class="pad">Typing a search needs the keyboard. <KeyCap label={padLabel('accept')} pad /> searches for what is in the box.</span>
  </div>
</Panel>
</div>

<style>
  /* Every length is in the page's --u: what is in a frame, at the UI scale. */
  .lead {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-align: center;
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .field {
    margin-top: var(--ls-s3);
    padding: 0 var(--ls-s5);
  }

  /* One line, kept even when it is empty, so nothing under it moves. */
  .status {
    height: calc(var(--u) * 30);
    margin-top: var(--ls-s3);
    overflow: hidden;
    font-size: var(--ls-text-body);
    line-height: calc(var(--u) * 30);
    text-align: center;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  .searching {
    color: var(--ls-mute);
  }

  .none {
    color: var(--ls-warm);
  }

  .notes {
    display: flex;
    justify-content: center;
    margin-top: var(--ls-s3);
    font-size: var(--ls-text-small);
    color: var(--ls-faint);
  }

  .keys,
  .pad {
    display: flex;
    align-items: center;
  }

  .word {
    margin-left: calc(var(--u) * 8);
  }

  .dot {
    width: calc(var(--u) * 4);
    height: calc(var(--u) * 4);
    margin: 0 calc(var(--u) * 14);
    background: rgba(var(--ls-gold-rgb), .6);
    transform: rotate(45deg);
  }

  .pad :global(.cap) {
    margin: 0 calc(var(--u) * 6);
  }

  /* The pad has no letters: the box says what it can do instead. */
  .pad {
    display: none;
  }

  :global(html[data-ml-input='gamepad']) .keys {
    display: none;
  }

  :global(html[data-ml-input='gamepad']) .pad {
    display: flex;
  }
</style>
