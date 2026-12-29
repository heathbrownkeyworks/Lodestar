<svelte:options
  customElement={{
    tag: 'ls-text-entry',
    shadow: 'none',
    props: {
      value: { type: 'String', reflect: true },
      label: { type: 'String' },
      most: { type: 'Number' },
      select: { type: 'Boolean' },
      readonly: { type: 'Boolean' },
      keepFocus: { type: 'Boolean', attribute: 'keep-focus' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's TextEntry as <ls-text-entry>: a line the player types, a name asked for. It takes focus on mount,
  // and lets Tab/ArrowUp/ArrowDown/clicks move focus away by default (set keep-focus to reclaim focus on blur).
  // An 'input' event with { value } as the text changes; el.value is the text, and
  // the value attribute follows it, so a field taken off the page and put back keeps what was typed.
  import TextEntry from '@lodestar/ui/TextEntry.svelte';
  import { early } from './early.js';

  // No defaults here, so the inner TextEntry's own apply, except value (bound both ways; '' is TextEntry's own)
  // and keepFocus (false by default for kit pages that host multiple focusable controls).
  let { value = $bindable(''), label, most, select, readonly, keepFocus = false } = $props();
  const host = $host();

  // The field's own 'input' and 'select' (its text selected) are events of the same names as the kit's, with no
  // detail, so they stop at the field itself: a listener on this element, or on the page, hears only the kit's.
  // The field's binding of its value listens on the field too, and so has it first. Its keys are its own as
  // well, but for those a page uses around a field: Enter and Escape to finish, Tab, and Up and Down.
  const pages = new Set(['Enter', 'Escape', 'Tab', 'ArrowUp', 'ArrowDown']);
  $effect(() => {
    const field = host.querySelector('input');
    const typed = (event) => {
      event.stopPropagation();
      host.dispatchEvent(new CustomEvent('input', { detail: { value: field.value }, bubbles: true }));
    };
    const selected = (event) => event.stopPropagation();
    const down = (event) => {
      if (!pages.has(event.key)) event.stopPropagation();
    };
    field.addEventListener('input', typed);
    field.addEventListener('select', selected);
    host.addEventListener('keydown', down);
    return () => {
      field.removeEventListener('input', typed);
      field.removeEventListener('select', selected);
      host.removeEventListener('keydown', down);
    };
  });
</script>

<TextEntry bind:value {label} {most} {select} {readonly} {keepFocus} />
