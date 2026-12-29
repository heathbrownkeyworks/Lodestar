<script>
  // A line of text the player types: a name asked for, a search. The field the mod configuration menu's text
  // dialog and the crafting menu's naming dialog draw, made one part: a native text field, centred, in heading
  // type over a line of ice that fades at both ends. It takes the keys as it comes and keeps them while it is
  // up (focused again when it loses them); its page lets them go by taking it away. What it costs in the game's
  // browser is in docs/ultralight-risks.md (a native text field given the keys by script).
  //   value      the text (bind it)
  //   label      what it is, for the accessibility tree
  //   most       the longest text it takes, or 0 for no limit
  //   select     the text it starts with is selected, so the first key typed replaces it
  //   readonly   it shows its text and takes none
  //   keepFocus  reclaims focus on blur (true for modal naming/search fields; false when sharing a page)
  //   oninput    the player changed the text
  //   onkey      (event): a key pressed in it, before the field has it
  import { onMount } from 'svelte';

  let { value = $bindable(''), label = '', most = 0, select = false, readonly = false, keepFocus = true, oninput, onkey } = $props();

  let field;
  let gone = false; // taken away: it lets the keys go

  // Gives it the keys, with its text selected when it asks for that.
  export function focus() {
    field?.focus();
    if (select) field?.select();
  }

  function onBlur(event) {
    if (!keepFocus || gone) return;
    const next = event.relatedTarget;
    if (next && next !== field && (next.tagName === 'INPUT' || next.tagName === 'TEXTAREA')) return;
    field?.focus();
  }

  onMount(() => {
    focus();
    return () => {
      gone = true;
      field?.blur();
    };
  });
</script>

<input
  class="entry"
  aria-label={label}
  bind:this={field}
  bind:value
  maxlength={most || undefined}
  spellcheck="false"
  {readonly}
  oninput={() => oninput?.()}
  onkeydown={(event) => onkey?.(event)}
  onblur={onBlur}
/>

<style>
  .entry {
    display: block;
    width: 100%;
    margin: 0;
    padding: calc(var(--u) * 10) 0;
    border: 0;
    outline: 0;
    box-sizing: border-box;
    font: inherit;
    font-size: var(--ls-text-heading);
    letter-spacing: inherit;
    text-align: center;
    color: var(--ls-ink);
    background:
      linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0), rgba(var(--ls-ice-rgb), .9) 20%, rgba(var(--ls-ice-rgb), .9) 80%, rgba(var(--ls-ice-rgb), 0)) left bottom / 100% 1px no-repeat,
      linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .05));
  }

  .entry::selection {
    color: var(--ls-ink);
    background: rgba(var(--ls-ice-rgb), .32);
  }
</style>
