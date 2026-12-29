<script>
  // The field of a list's filter (filter.svelte.js), between the list's tabs and its rows: what the player has
  // typed, and how many rows are left of how many. Until something is typed it says what it is and which key
  // starts it; a click starts it too. The pad has no letters, so while the pad is in hand an empty field
  // shows only its line.
  //   filter   the list's Filter
  //   count    how many rows match
  //   total    of how many
  //   label    what the field says while it is empty
  //   inset    where the rows' names start, in screen units: the typed words start there, the glass before
  //            them in the rows' icon column. 96 for Row.svelte with an icon. A list with no icons has the
  //            glass at its left edge, and the words no nearer to it than 38.
  import Icon from './Icon.svelte';
  import KeyCap from './KeyCap.svelte';
  import { filterKeyLabel } from '../filter.svelte.js';

  let { filter, count = 0, total = 0, label = 'Filter', inset = 96 } = $props();

  const set = $derived(filter.text.trim() !== '');
  // Where the glass stands, and the room between it and the words, in screen units. The glass is 18 wide.
  const iconed = $derived(inset >= 63);
  const glass = $derived(iconed ? inset - 45 : 10);
  const gap = $derived(Math.max(iconed ? 27 : 10, inset - glass - 18));
</script>

<!-- svelte-ignore a11y_click_events_have_key_events, a11y_no_noninteractive_element_interactions -->
<div class="filter" class:typing={filter.typing} class:set role="search" aria-label={label} style:padding-left="calc(var(--u) * {glass})" onclick={() => filter.start()}>
  <span class="icon" style:margin-right="calc(var(--u) * {gap})"><Icon name="search" size={18} /></span>
  <span class="text">
    {#if filter.typing || set}
      <span class="typed">{filter.text}</span>{#if filter.typing}<span class="caret"></span>{/if}
    {:else}
      <span class="empty">{label}</span>
    {/if}
  </span>
  {#if set}
    <span class="count">{count} of {total}</span>
    <button
      class="clear"
      type="button"
      title="Clear filter (Esc)"
      aria-label="Clear filter"
      tabindex="-1"
      onclick={(event) => {
        event.stopPropagation();
        filter.clear();
      }}
    >
      <Icon name="close" size={14} />
    </button>
  {:else if !filter.typing}
    <span class="key"><KeyCap label={filterKeyLabel()} /></span>
  {/if}
</div>

<style>
  .filter {
    position: relative;
    display: flex;
    align-items: center;
    flex: none;
    height: calc(var(--u) * 42);
    box-sizing: border-box;
    /* The words stand in the rows' name column, the glass before them: the left padding is inset's. */
    padding: 0 var(--ls-s4) 0 0;
    cursor: text;
    /* A faint line under the field, which fades at both ends, as under a row. */
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .1) 12%, rgba(255, 255, 255, .1) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
    transition: background-color var(--ls-t2) ease;
  }

  /* While the player types: the line is lit gold from the left, and a gold wash rises from it. */
  .typing {
    background:
      linear-gradient(90deg, rgba(var(--ls-gold-rgb), .85), rgba(var(--ls-gold-rgb), .3) 55%, rgba(var(--ls-gold-rgb), 0)) left bottom / 100% 1px no-repeat,
      linear-gradient(0deg, rgba(var(--ls-gold-rgb), .16), rgba(var(--ls-gold-rgb), 0));
  }

  .icon {
    display: flex;
    flex: none;
    color: var(--ls-faint);
    transition: color var(--ls-t2) ease;
  }

  .typing .icon,
  .set .icon {
    color: var(--ls-gold-lit);
  }

  .text {
    display: flex;
    align-items: center;
    flex: 1;
    min-width: 0;
    overflow: hidden;
    font-size: var(--ls-text-body);
    white-space: pre;
  }

  .empty {
    font-size: var(--ls-text-small);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-faint);
  }

  .typed {
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    color: var(--ls-gold-ink);
  }

  /* Where the next letter goes: a steady bar, which costs no frames. */
  .caret {
    flex: none;
    width: 2px;
    height: calc(var(--u) * 22);
    margin-left: 1px;
    background: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-gold-rgb), .7);
  }

  .count {
    flex: none;
    margin-left: var(--ls-s3);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .clear {
    flex: none;
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 24);
    height: calc(var(--u) * 24);
    margin: 0 0 0 var(--ls-s2);
    padding: 0;
    border: 0;
    border-radius: 50%;
    background: transparent;
    color: var(--ls-mute);
    cursor: pointer;
    transition: color var(--ls-t1) ease, background-color var(--ls-t1) ease;
  }

  .clear:hover {
    color: var(--ls-gold-lit);
    background: rgba(var(--ls-gold-rgb), .12);
  }

  .key {
    flex: none;
    margin-left: var(--ls-s3);
    opacity: .8;
  }

  /* The pad has no letters: an empty field is only its line. */
  :global(html[data-ml-input='gamepad']) .filter:not(.typing):not(.set) .icon,
  :global(html[data-ml-input='gamepad']) .filter:not(.typing):not(.set) .text,
  :global(html[data-ml-input='gamepad']) .filter:not(.typing):not(.set) .key {
    visibility: hidden;
  }
</style>
